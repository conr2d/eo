// The chaos test: raft nodes in Go and in C++ in one cluster, run concurrently in real time. Where
// the cluster test replays one schedule and compares every answer, this test lets elections time out
// on raft's own randomized timeouts and runs each node on its own goroutine, with a ticker that ticks
// every node, a network that delays, reorders, loses, and partitions messages at random, and a
// generator of proposals, leadership transfers, configuration changes, and log compaction. The
// interleaving differs from run to run, so the test cannot compare answers; it checks properties:
//
//   - Election safety: at most one node becomes leader in a term.
//   - State machine safety: no two nodes apply different entries at the same index, and a node that
//     restores a snapshot at an index restores the state that the nodes reached there.
//   - Liveness: once the network heals, the cluster elects a leader that commits a new proposal, and
//     every node applies the same log, as one state, under that leader.
//
// This program is the test's harness, so it is not translated.
package main

import (
	"bufio"
	"encoding/hex"
	"flag"
	"fmt"
	"io"
	"math/rand/v2"
	"os"
	"os/exec"
	"regexp"
	"strconv"
	"strings"
	"sync"
	"syscall"
	"time"
)

// proc is one node's process.
type proc struct {
	cmd *exec.Cmd
	in  io.WriteCloser
	out *bufio.Reader
}

func start(path string, id, size, electionTick int) (*proc, error) {
	cmd := exec.Command(path, strconv.Itoa(id), strconv.Itoa(size), strconv.Itoa(electionTick))
	in, err := cmd.StdinPipe()
	if err != nil {
		return nil, err
	}
	out, err := cmd.StdoutPipe()
	if err != nil {
		return nil, err
	}
	cmd.Stderr = os.Stderr
	// Kill the node when the test dies, so that a node stuck in a loop does not outlive it.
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

// item is a command for a node. A node answers a command that changes it with a Ready too, and
// sends the lines of its answer to reply, if any.
type item struct {
	command string
	reply   chan []string
	// then runs once the node has handled the command.
	then func()
}

// node runs one process on its own goroutine, which handles the node's queue of commands in order.
type node struct {
	id    int
	p     *proc
	mu    sync.Mutex
	queue []item
	wake  chan struct{}
}

func (n *node) enqueue(it item) {
	n.mu.Lock()
	n.queue = append(n.queue, it)
	n.mu.Unlock()
	select {
	case n.wake <- struct{}{}:
	default:
	}
}

func (n *node) run(c *cluster, stop <-chan struct{}, done *sync.WaitGroup) {
	defer done.Done()
	for {
		n.mu.Lock()
		var it item
		ok := len(n.queue) > 0
		if ok {
			it = n.queue[0]
			n.queue = n.queue[1:]
		}
		n.mu.Unlock()
		if !ok {
			select {
			case <-stop:
				return
			case <-n.wake:
			}
			continue
		}
		lines := c.do(n, it.command)
		if verb := strings.Fields(it.command)[0]; verb != "state" && verb != "compact" {
			lines = append(lines, c.do(n, "ready")...)
		}
		if it.reply != nil {
			it.reply <- lines
		}
		if it.then != nil {
			it.then()
		}
	}
}

// cluster is the nodes, the network between them, and what the checks have seen.
type cluster struct {
	nodes []*node

	mu sync.Mutex
	// The fault generator and the network draw from rng.
	rng *rand.Rand
	// cut holds the links, from and to, that lose every message.
	cut      map[[2]int]bool
	dropRate float64
	maxDelay time.Duration
	// The entry applied at each index, and the hash of the state after it, by any node.
	applied map[uint64]string
	hashes  map[uint64]string
	// The node that became leader in each term.
	leaders map[uint64]int
	failure string
	// The latest events, for the report of a failure.
	events []string
	// Counts, for the report.
	sent, dropped, proposals int
}

var becameLeader = regexp.MustCompile(`^INFO (\w+) became leader at term (\d+)$`)

func (c *cluster) failLocked(format string, args ...any) {
	if c.failure == "" {
		c.failure = fmt.Sprintf(format, args...)
	}
}

func (c *cluster) eventLocked(format string, args ...any) {
	const keep = 4000
	if len(c.events) >= 2*keep {
		c.events = append(c.events[:0], c.events[keep:]...)
	}
	c.events = append(c.events, fmt.Sprintf(format, args...))
}

func (c *cluster) failed() bool {
	c.mu.Lock()
	defer c.mu.Unlock()
	return c.failure != ""
}

// do sends a command to a node, from the node's goroutine, and checks what the node answers.
func (c *cluster) do(n *node, command string) []string {
	lines, err := n.p.do(command)
	c.mu.Lock()
	defer c.mu.Unlock()
	if strings.HasPrefix(command, "step ") {
		c.eventLocked("> %d step", n.id)
	} else {
		c.eventLocked("> %d %s", n.id, command)
	}
	for _, line := range lines {
		f := strings.Fields(line)
		if len(f) == 4 && f[0] == "send" {
			c.eventLocked("%d: send %s %s", n.id, f[1], f[2])
		} else {
			c.eventLocked("%d: %s", n.id, line)
		}
		switch {
		case len(f) == 4 && f[0] == "send":
			to, _ := strconv.Atoi(f[1])
			c.sendLocked(n.id, to, f[2], f[3])
		case len(f) == 5 && f[0] == "apply":
			index, _ := strconv.ParseUint(f[1], 10, 64)
			entry := f[2] + " " + f[3]
			if prev, ok := c.applied[index]; ok && prev != entry {
				c.failLocked("node %d applied %s at index %d, where another applied %s", n.id, entry, index, prev)
			}
			c.applied[index] = entry
			if prev, ok := c.hashes[index]; ok && prev != f[4] {
				c.failLocked("node %d reached state %s at index %d, where another reached %s", n.id, f[4], index, prev)
			}
			c.hashes[index] = f[4]
		case len(f) == 3 && f[0] == "restore":
			index, _ := strconv.ParseUint(f[1], 10, 64)
			if prev, ok := c.hashes[index]; ok && prev != f[2] {
				c.failLocked("node %d restored state %s at index %d, where the nodes reached %s", n.id, f[2], index, prev)
			}
		case len(f) >= 1 && (f[0] == "PANIC" || f[0] == "FATAL"):
			c.failLocked("node %d: %s", n.id, line)
		default:
			if m := becameLeader.FindStringSubmatch(line); m != nil {
				term, _ := strconv.ParseUint(m[2], 10, 64)
				if prev, ok := c.leaders[term]; ok && prev != n.id {
					c.failLocked("nodes %d and %d both became leader at term %d", prev, n.id, term)
				}
				c.leaders[term] = n.id
			}
		}
	}
	if err != nil {
		c.failLocked("node %d: %v", n.id, err)
	}
	return lines
}

// sendLocked puts a message on the network, which loses it on a cut link or at the drop rate, and
// otherwise delivers it after a random delay. The sender of a snapshot learns whether it arrived, and
// the sender of a message on a cut link may learn that the recipient is unreachable, as a transport
// would tell them.
func (c *cluster) sendLocked(from, to int, typ, msg string) {
	if to < 1 || to > len(c.nodes) {
		c.failLocked("node %d sent a message to unknown node %d", from, to)
		return
	}
	c.sent++
	sender := c.nodes[from-1]
	if cut := c.cut[[2]int{from, to}]; cut || c.rng.Float64() < c.dropRate {
		c.dropped++
		if typ == "MsgSnap" {
			sender.enqueue(item{command: fmt.Sprintf("snapshot %d false", to)})
		} else if cut && c.rng.IntN(2) == 0 {
			sender.enqueue(item{command: fmt.Sprintf("unreachable %d", to)})
		}
		return
	}
	delay := time.Duration(c.rng.Int64N(int64(c.maxDelay) + 1))
	recipient := c.nodes[to-1]
	it := item{command: "step " + msg}
	if typ == "MsgSnap" {
		it.then = func() { sender.enqueue(item{command: fmt.Sprintf("snapshot %d true", to)}) }
	}
	time.AfterFunc(delay, func() { recipient.enqueue(it) })
}

// partition cuts the links between the nodes of a random group and the rest, in both directions.
func (c *cluster) partitionLocked() {
	n := len(c.nodes)
	in := make([]bool, n+1)
	var group []int
	for len(group) == 0 || len(group) == n {
		group = group[:0]
		for id := 1; id <= n; id++ {
			in[id] = c.rng.IntN(2) == 0
			if in[id] {
				group = append(group, id)
			}
		}
	}
	c.cut = map[[2]int]bool{}
	for a := 1; a <= n; a++ {
		for b := 1; b <= n; b++ {
			if in[a] != in[b] {
				c.cut[[2]int{a, b}] = true
			}
		}
	}
	c.eventLocked("partition %v", group)
}

var confTypes = []string{"ConfChangeAddNode", "ConfChangeAddLearnerNode"}

// chaos draws a fault or a command every few milliseconds until stop, and closes done when it
// returns.
func (c *cluster) chaos(interval time.Duration, stop <-chan struct{}, done chan<- struct{}) {
	defer close(done)
	n := len(c.nodes)
	for {
		c.mu.Lock()
		wait := time.Duration(c.rng.Int64N(2*int64(interval) + 1))
		c.mu.Unlock()
		select {
		case <-stop:
			return
		case <-time.After(wait):
		}
		c.mu.Lock()
		id := 1 + c.rng.IntN(n)
		var command string
		switch x := c.rng.IntN(100); {
		case x < 50:
			c.proposals++
			command = fmt.Sprintf("propose c%d", c.proposals)
		case x < 56:
			c.partitionLocked()
		case x < 66:
			c.cut = map[[2]int]bool{}
			c.eventLocked("heal")
		case x < 72:
			c.dropRate = []float64{0, 0, 0.05, 0.2}[c.rng.IntN(4)]
			c.maxDelay = []time.Duration{time.Millisecond, 5 * time.Millisecond, 20 * time.Millisecond}[c.rng.IntN(3)]
			c.eventLocked("network drop=%v delay<=%v", c.dropRate, c.maxDelay)
		case x < 78:
			command = "compact"
		case x < 82:
			command = fmt.Sprintf("transfer %d", 1+c.rng.IntN(n))
		case x < 85:
			// Node 1 stays a voter, so that a change never removes every voter, which raft leaves to the
			// application to prevent.
			command = fmt.Sprintf("conf %s %d", confTypes[c.rng.IntN(len(confTypes))], 2+c.rng.IntN(n-1))
		case x < 87:
			command = "campaign"
		}
		c.mu.Unlock()
		if command != "" {
			c.nodes[id-1].enqueue(item{command: command})
		}
	}
}

// ticker ticks every node every interval. A node misses a tick now and then, as a slow clock would.
func (c *cluster) ticker(interval time.Duration, stop <-chan struct{}) {
	t := time.NewTicker(interval)
	defer t.Stop()
	for {
		select {
		case <-stop:
			return
		case <-t.C:
		}
		for _, n := range c.nodes {
			c.mu.Lock()
			skip := c.rng.IntN(20) == 0
			c.mu.Unlock()
			if !skip {
				n.enqueue(item{command: "tick"})
			}
		}
	}
}

var brackets = regexp.MustCompile(`\[[^\]]*\]`)

// state asks every node for its state, and returns the fields of each, such as "term", and its
// raft state under "raft".
func (c *cluster) state() []map[string]string {
	replies := make([]chan []string, len(c.nodes))
	for i, n := range c.nodes {
		replies[i] = make(chan []string, 1)
		n.enqueue(item{command: "state", reply: replies[i]})
	}
	sts := make([]map[string]string, len(c.nodes))
	for i := range c.nodes {
		st := map[string]string{}
		for _, line := range <-replies[i] {
			if strings.HasPrefix(line, "state ") {
				st["raft"] = strings.Fields(line)[2]
				// A list, such as voters=[1 2], is one field.
				line = brackets.ReplaceAllStringFunc(line, func(l string) string { return strings.ReplaceAll(l, " ", ",") })
				for _, f := range strings.Fields(line) {
					if k, v, ok := strings.Cut(f, "="); ok {
						st[k] = v
					}
				}
			}
		}
		sts[i] = st
	}
	return sts
}

// settle heals the network and waits until a leader that no node has passed commits a new proposal,
// and every node has applied the same log, as one state, under that leader.
func (c *cluster) settle(timeout time.Duration) {
	c.mu.Lock()
	c.cut = map[[2]int]bool{}
	c.dropRate = 0
	c.maxDelay = time.Millisecond
	c.eventLocked("settle")
	marker := hex.EncodeToString([]byte("final"))
	c.mu.Unlock()
	deadline := time.Now().Add(timeout)
	var lastProposal time.Time
	for time.Now().Before(deadline) && !c.failed() {
		time.Sleep(100 * time.Millisecond)
		sts := c.state()
		maxTerm := 0
		for _, st := range sts {
			term, _ := strconv.Atoi(st["term"])
			maxTerm = max(maxTerm, term)
		}
		lead := 0
		for i, st := range sts {
			if term, _ := strconv.Atoi(st["term"]); st["raft"] == "StateLeader" && term == maxTerm {
				lead = i + 1
			}
		}
		if lead == 0 {
			continue
		}
		c.mu.Lock()
		committed := false
		applied, _ := strconv.ParseUint(sts[0]["applied"], 10, 64)
		for index, entry := range c.applied {
			if index <= applied && strings.HasSuffix(entry, " "+marker) {
				committed = true
			}
		}
		c.mu.Unlock()
		done := committed
		for _, st := range sts {
			done = done && st["lead"] == strconv.Itoa(lead) && st["applied"] == sts[0]["applied"] &&
				st["commit"] == sts[0]["commit"] && st["hash"] == sts[0]["hash"] && st["voters"] == sts[0]["voters"]
		}
		if done {
			return
		}
		if !committed && time.Since(lastProposal) > time.Second {
			lastProposal = time.Now()
			c.nodes[lead-1].enqueue(item{command: "propose final"})
		}
	}
	c.mu.Lock()
	c.failLocked("the cluster did not settle in %v", timeout)
	c.mu.Unlock()
}

type options struct {
	duration, tick, chaos, settle time.Duration
	electionTick                  int
}

// execute runs the nodes of assignment, such as "gcg", through the chaos phase and the settling
// phase, with the faults that seed draws.
func execute(goNode, cppNode, assignment string, seed uint64, o options) (*cluster, error) {
	c := &cluster{
		rng:      rand.New(rand.NewPCG(seed, 0)),
		cut:      map[[2]int]bool{},
		maxDelay: 5 * time.Millisecond,
		applied:  map[uint64]string{},
		hashes:   map[uint64]string{},
		leaders:  map[uint64]int{},
	}
	for i, l := range assignment {
		path := goNode
		if l == 'c' {
			path = cppNode
		}
		p, err := start(path, i+1, len(assignment), o.electionTick)
		if err != nil {
			return nil, err
		}
		c.nodes = append(c.nodes, &node{id: i + 1, p: p, wake: make(chan struct{}, 1)})
	}
	stopNodes := make(chan struct{})
	var nodes sync.WaitGroup
	for _, n := range c.nodes {
		nodes.Add(1)
		go n.run(c, stopNodes, &nodes)
	}
	stopTicker, stopChaos, chaosDone := make(chan struct{}), make(chan struct{}), make(chan struct{})
	go c.ticker(o.tick, stopTicker)
	go c.chaos(o.chaos, stopChaos, chaosDone)
	deadline := time.Now().Add(o.duration)
	for time.Now().Before(deadline) && !c.failed() {
		time.Sleep(50 * time.Millisecond)
	}
	// A fault that the chaos loop draws after settle heals the network would stay, so settle waits
	// for the loop to return.
	close(stopChaos)
	<-chaosDone
	if !c.failed() {
		c.settle(o.settle)
	}
	close(stopTicker)
	close(stopNodes)
	nodes.Wait()
	for _, n := range c.nodes {
		n.p.stop()
	}
	return c, nil
}

func main() {
	goNode := flag.String("go", "", "the Go node program")
	cppNode := flag.String("cpp", "", "the C++ node program")
	runs := flag.Int("runs", 1, "the runs of each assignment")
	seed := flag.Uint64("seed", 0, "the seed of the first run's faults, or 0 for one from the clock")
	assignments := flag.String("assignments", "ggg,ccc,gcg,cgc", "the assignments of languages to nodes")
	var o options
	flag.DurationVar(&o.duration, "duration", 10*time.Second, "the length of each run's chaos phase")
	flag.DurationVar(&o.tick, "tick", 5*time.Millisecond, "the interval between ticks")
	flag.DurationVar(&o.chaos, "chaos", 5*time.Millisecond, "the mean interval between faults and commands")
	flag.DurationVar(&o.settle, "settle", 60*time.Second, "how long the cluster may take to settle")
	flag.IntVar(&o.electionTick, "election-tick", 10, "the election timeout, in ticks")
	keep := flag.String("keep", "", "a directory to write the latest events of a failed run to")
	flag.Parse()

	if *seed == 0 {
		*seed = uint64(time.Now().UnixNano())
	}
	failed := false
	for i := 0; i < *runs; i++ {
		for _, a := range strings.Split(*assignments, ",") {
			s := *seed + uint64(i)
			c, err := execute(*goNode, *cppNode, a, s, o)
			if err != nil {
				fmt.Fprintln(os.Stderr, err)
				os.Exit(2)
			}
			if c.failure != "" {
				failed = true
				fmt.Printf("seed %d %s: %s\n", s, a, c.failure)
				events := c.events[max(0, len(c.events)-200):]
				if *keep != "" {
					name := fmt.Sprintf("%s/chaos-%d-%s.log", *keep, s, a)
					os.WriteFile(name, []byte(strings.Join(c.events, "\n")+"\n"), 0o644)
				}
				for _, e := range events {
					fmt.Println("  " + e)
				}
				continue
			}
			fmt.Printf("seed %d %s: %d proposals, %d entries applied, %d leaders, %d of %d messages lost\n",
				s, a, c.proposals, len(c.applied), len(c.leaders), c.dropped, c.sent)
		}
	}
	if failed {
		os.Exit(1)
	}
	fmt.Println("ok")
}
