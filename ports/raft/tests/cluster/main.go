// The cluster test: raft nodes in Go and in C++ in one cluster. It runs node/main.go and its
// translation as processes, one for each node, and drives them through a schedule that a seeded
// generator draws: ticks, proposals, elections, leadership transfers, configuration changes, log
// compaction, and the delivery, reordering, and loss of messages, then a phase that delivers every
// message until the cluster settles. Each schedule runs once for each assignment of languages to
// nodes, such as "ggg" for three Go nodes and "gcg" for a C++ node 2, and every node must answer
// every command the same in each. A node decides its answers from its commands alone, so a
// difference is a difference in behavior between the two implementations.
//
// Each run must also be safe and live: no two nodes apply different entries at the same index, and
// after the final phase every node has applied the same log, as one state, under one leader.
//
// This program is the test's harness, so it is not translated.
package main

import (
	"bufio"
	"flag"
	"fmt"
	"io"
	"math/rand/v2"
	"os"
	"os/exec"
	"regexp"
	"strconv"
	"strings"
	"syscall"
	"time"
)

// proc is one node's process.
type proc struct {
	cmd *exec.Cmd
	in  io.WriteCloser
	out *bufio.Reader
}

func start(path string, id, size int) (*proc, error) {
	cmd := exec.Command(path, strconv.Itoa(id), strconv.Itoa(size))
	in, err := cmd.StdinPipe()
	if err != nil {
		return nil, err
	}
	out, err := cmd.StdoutPipe()
	if err != nil {
		return nil, err
	}
	cmd.Stderr = os.Stderr
	// Kill the node when the coordinator dies, so that a node stuck in a loop does not outlive a run that
	// a timeout has killed.
	cmd.SysProcAttr = &syscall.SysProcAttr{Pdeathsig: syscall.SIGKILL}
	if err := cmd.Start(); err != nil {
		return nil, err
	}
	return &proc{cmd: cmd, in: in, out: bufio.NewReaderSize(out, 1<<20)}, nil
}

// do sends a command and returns the lines of the answer, without the closing ".".
func (p *proc) do(command string) ([]string, error) {
	if _, err := io.WriteString(p.in, command+"\n"); err != nil {
		return nil, err
	}
	var lines []string
	for {
		line, err := p.out.ReadString('\n')
		if err != nil {
			return lines, fmt.Errorf("%q: %v", command, err)
		}
		line = strings.TrimSuffix(line, "\n")
		if line == "." {
			return lines, nil
		}
		lines = append(lines, line)
	}
}

// stop closes the node's input, and kills the node if it has not exited 10 seconds later.
func (p *proc) stop() {
	p.in.Close()
	done := make(chan struct{})
	go func() {
		p.cmd.Wait()
		close(done)
	}()
	select {
	case <-done:
	case <-time.After(10 * time.Second):
		p.cmd.Process.Kill()
		<-done
	}
}

type message struct {
	from, to int
	typ      string
	hex      string
}

// run is one run of a schedule on one assignment of languages.
type run struct {
	procs   []*proc
	rng     *rand.Rand
	pending []message
	log     strings.Builder
	// The entries applied at each index, by any node, for the safety check.
	applied map[uint64]string
	failure string
}

func (r *run) fail(format string, args ...any) {
	if r.failure == "" {
		r.failure = fmt.Sprintf(format, args...)
	}
}

// do sends a command to node id and records it and the answer. The messages that the node sends
// join the pending ones, and the entries that it applies are checked against those that the others
// applied.
func (r *run) do(id int, command string) []string {
	lines, err := r.procs[id-1].do(command)
	fmt.Fprintf(&r.log, "> %d %s\n", id, command)
	for _, line := range lines {
		r.log.WriteString(line)
		r.log.WriteByte('\n')
		f := strings.Fields(line)
		switch {
		case len(f) == 4 && f[0] == "send":
			to, _ := strconv.Atoi(f[1])
			r.pending = append(r.pending, message{id, to, f[2], f[3]})
		case len(f) >= 4 && f[0] == "apply":
			index, _ := strconv.ParseUint(f[1], 10, 64)
			entry := f[2] + " " + f[3]
			if prev, ok := r.applied[index]; ok && prev != entry {
				r.fail("node %d applied %s at index %d, where another applied %s", id, entry, index, prev)
			}
			r.applied[index] = entry
		}
	}
	if err != nil {
		r.fail("node %d: %v", id, err)
	}
	return lines
}

// deliver delivers the pending message i and lets its recipient handle what it causes.
func (r *run) deliver(i int) {
	m := r.pending[i]
	r.pending = append(r.pending[:i], r.pending[i+1:]...)
	if m.to < 1 || m.to > len(r.procs) {
		r.fail("message to unknown node %d", m.to)
		return
	}
	r.do(m.to, "step "+m.hex)
	r.do(m.to, "ready")
	// The sender learns that its snapshot arrived, as a transport would tell it.
	if m.typ == "MsgSnap" {
		r.do(m.from, fmt.Sprintf("snapshot %d true", m.to))
		r.do(m.from, "ready")
	}
}

// drop loses the pending message i. The sender of a snapshot learns that it was lost.
func (r *run) drop(i int) {
	m := r.pending[i]
	r.pending = append(r.pending[:i], r.pending[i+1:]...)
	fmt.Fprintf(&r.log, "> drop %d->%d %s\n", m.from, m.to, m.typ)
	if m.typ == "MsgSnap" {
		r.do(m.from, fmt.Sprintf("snapshot %d false", m.to))
		r.do(m.from, "ready")
	}
}

// pick returns a pending message, mostly the oldest, so that most messages arrive in order.
func (r *run) pick() int {
	if r.rng.IntN(4) > 0 {
		return 0
	}
	return r.rng.IntN(len(r.pending))
}

var confTypes = []string{"ConfChangeAddNode", "ConfChangeAddLearnerNode"}

func (r *run) step(proposal *int) {
	n := len(r.procs)
	id := 1 + r.rng.IntN(n)
	switch x := r.rng.IntN(100); {
	case x < 40:
		if len(r.pending) > 0 {
			r.deliver(r.pick())
		}
	case x < 44:
		if len(r.pending) > 0 {
			r.drop(r.pick())
		}
	case x < 46:
		// Duplicate a message.
		if len(r.pending) > 0 {
			r.pending = append(r.pending, r.pending[r.rng.IntN(len(r.pending))])
		}
	case x < 66:
		r.do(id, "tick")
		r.do(id, "ready")
	case x < 84:
		*proposal++
		r.do(id, fmt.Sprintf("propose p%d", *proposal))
		r.do(id, "ready")
	case x < 87:
		r.do(id, "campaign")
		r.do(id, "ready")
	case x < 89:
		r.do(id, fmt.Sprintf("transfer %d", 1+r.rng.IntN(n)))
		r.do(id, "ready")
	case x < 92:
		r.do(id, "compact")
	case x < 94:
		// Node 1 stays a voter, so that a change never removes every voter, which raft leaves to the
		// application to prevent.
		r.do(id, fmt.Sprintf("conf %s %d", confTypes[r.rng.IntN(len(confTypes))], 2+r.rng.IntN(n-1)))
		r.do(id, "ready")
	case x < 95:
		r.do(id, fmt.Sprintf("unreachable %d", 1+r.rng.IntN(n)))
		r.do(id, "ready")
	default:
		r.do(id, "ready")
	}
}

var brackets = regexp.MustCompile(`\[[^\]]*\]`)

type status struct {
	raftState string
	fields    map[string]string
}

func (s status) int(key string) int {
	v, _ := strconv.Atoi(s.fields[key])
	return v
}

func (r *run) status(id int) status {
	lines := r.do(id, "state")
	st := status{fields: map[string]string{}}
	for _, line := range lines {
		if strings.HasPrefix(line, "state ") {
			st.raftState = strings.Fields(line)[2]
			// A list, such as voters=[1 2], is one field.
			line = brackets.ReplaceAllStringFunc(line, func(l string) string { return strings.ReplaceAll(l, " ", ",") })
			for _, f := range strings.Fields(line) {
				if k, v, ok := strings.Cut(f, "="); ok {
					st.fields[k] = v
				}
			}
		}
	}
	return st
}

// settle delivers every message, in order, and ticks every node, until the cluster has a leader and
// every node has applied what the leader has committed. When no node knows of a leader, a voter
// campaigns, each voter in turn, since one whose log is behind cannot win.
func (r *run) settle() {
	n := len(r.procs)
	for round := 0; round < 200 && r.failure == ""; round++ {
		for steps := 0; len(r.pending) > 0 && steps < 100000; steps++ {
			r.deliver(0)
		}
		// The leader is one whose term no node has passed. The voters are those of the node that has
		// applied the most.
		sts := make([]status, n+1)
		maxTerm, latest := 0, 1
		for id := 1; id <= n; id++ {
			sts[id] = r.status(id)
			maxTerm = max(maxTerm, sts[id].int("term"))
			if sts[id].int("applied") > sts[latest].int("applied") {
				latest = id
			}
		}
		lead := ""
		for id := 1; id <= n; id++ {
			if sts[id].raftState == "StateLeader" && sts[id].int("term") == maxTerm {
				lead = strconv.Itoa(id)
			}
		}
		done := lead != ""
		for id := 1; id <= n && done; id++ {
			st := sts[id].fields
			done = st["lead"] == lead && st["applied"] == sts[1].fields["applied"] &&
				st["commit"] == sts[1].fields["commit"] && st["hash"] == sts[1].fields["hash"] &&
				st["voters"] == sts[1].fields["voters"]
		}
		if done {
			return
		}
		if lead == "" {
			voters := strings.FieldsFunc(strings.Trim(sts[latest].fields["voters"], "[]"), func(c rune) bool { return c == ',' })
			if len(voters) > 0 {
				id, _ := strconv.Atoi(voters[round%len(voters)])
				r.do(id, "campaign")
				r.do(id, "ready")
			}
		}
		for id := 1; id <= n; id++ {
			r.do(id, "tick")
			r.do(id, "ready")
		}
	}
	r.fail("the cluster did not settle")
}

// execute runs the schedule of seed on the nodes of assignment, such as "gcg", and returns its record.
func execute(goNode, cppNode, assignment string, seed uint64, steps int) (*run, int, error) {
	r := &run{rng: rand.New(rand.NewPCG(seed, 0)), applied: map[uint64]string{}}
	for i, c := range assignment {
		path := goNode
		if c == 'c' {
			path = cppNode
		}
		p, err := start(path, i+1, len(assignment))
		if err != nil {
			return nil, 0, err
		}
		r.procs = append(r.procs, p)
	}
	defer func() {
		for _, p := range r.procs {
			p.stop()
		}
	}()
	proposals := 0
	for i := 0; i < steps && r.failure == ""; i++ {
		r.step(&proposals)
	}
	if r.failure == "" {
		r.settle()
	}
	return r, proposals, nil
}

// firstDifference returns the line number and the lines where a and b differ.
func firstDifference(a, b string) (int, string, string) {
	al, bl := strings.Split(a, "\n"), strings.Split(b, "\n")
	for i := 0; i < len(al) || i < len(bl); i++ {
		var x, y string
		if i < len(al) {
			x = al[i]
		}
		if i < len(bl) {
			y = bl[i]
		}
		if x != y {
			return i + 1, x, y
		}
	}
	return 0, "", ""
}

func main() {
	goNode := flag.String("go", "", "the Go node program")
	cppNode := flag.String("cpp", "", "the C++ node program")
	seeds := flag.Int("seeds", 10, "the number of schedules, with seeds 1 to seeds")
	steps := flag.Int("steps", 2000, "the steps of each schedule")
	assignments := flag.String("assignments", "ggg,ccc,gcg,cgc", "the assignments of languages to nodes")
	keep := flag.String("keep", "", "a directory to write the record of each run to")
	flag.Parse()

	as := strings.Split(*assignments, ",")
	failed := false
	for seed := 1; seed <= *seeds; seed++ {
		var first *run
		for _, a := range as {
			r, proposals, err := execute(*goNode, *cppNode, a, uint64(seed), *steps)
			if err != nil {
				fmt.Fprintln(os.Stderr, err)
				os.Exit(2)
			}
			if *keep != "" {
				os.WriteFile(fmt.Sprintf("%s/seed%d-%s.log", *keep, seed, a), []byte(r.log.String()), 0o644)
			}
			if r.failure != "" {
				fmt.Printf("seed %d %s: %s\n", seed, a, r.failure)
				failed = true
			}
			if first == nil {
				first = r
				fmt.Printf("seed %d: %d proposals, %d entries applied, %d lines\n", seed, proposals,
					len(r.applied), strings.Count(r.log.String(), "\n"))
				continue
			}
			if line, x, y := firstDifference(first.log.String(), r.log.String()); line != 0 {
				fmt.Printf("seed %d %s: differs from %s at line %d\n  %s: %s\n  %s: %s\n", seed, a, as[0], line,
					as[0], x, a, y)
				failed = true
			}
		}
	}
	if failed {
		os.Exit(1)
	}
	fmt.Println("ok")
}
