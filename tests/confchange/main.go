// The test of etcd raft's confchange package:
//
//   - confchange/datadriven_test.go, run on the files of confchange/testdata. The test is in
//     package confchange and this program is not, so the names of the package are qualified. The
//     body of its RunTest closure is the function runCmd, which takes the Changer by pointer, and
//     d.ScanArgs(t, ...) panics instead of calling t.Fatalf;
//   - confchange/quick_test.go and confchange/restore_test.go, whose testing/quick inputs come
//     from a seeded generator instead of math/rand, with the same distributions. Each case prints
//     whether the two runs agree, and the first cases print in full and the rest as a hash.
package main

import (
	"errors"
	"fmt"
	"os"
	"slices"
	"strconv"
	"strings"

	"github.com/conr2d/raft/tests/datadriven"
	"go.etcd.io/raft/v3/confchange"
	"go.etcd.io/raft/v3/quorum"
	pb "go.etcd.io/raft/v3/raftpb"
	"go.etcd.io/raft/v3/tracker"
)

// runCmd runs a directive of a test file on c, as the RunTest closure of TestConfChangeDataDriven.
func runCmd(c *confchange.Changer, d *datadriven.TestData) string {
	defer func() {
		c.LastIndex++
	}()
	var ccs []*pb.ConfChangeSingle
	toks := strings.Split(strings.TrimSpace(d.Input), " ")
	if toks[0] == "" {
		toks = nil
	}
	for _, tok := range toks {
		if len(tok) < 2 {
			return fmt.Sprintf("unknown token %s", tok)
		}
		cc := &pb.ConfChangeSingle{}
		switch tok[0] {
		case 'v':
			cc.Type = pb.ConfChangeAddNode.Enum()
		case 'l':
			cc.Type = pb.ConfChangeAddLearnerNode.Enum()
		case 'r':
			cc.Type = pb.ConfChangeRemoveNode.Enum()
		case 'u':
			cc.Type = pb.ConfChangeUpdateNode.Enum()
		default:
			return fmt.Sprintf("unknown input: %s", tok)
		}
		id, err := strconv.ParseUint(tok[1:], 10, 64)
		if err != nil {
			return err.Error()
		}
		cc.NodeId = new(id)
		ccs = append(ccs, cc)
	}

	var cfg tracker.Config
	var trk tracker.ProgressMap
	var err error
	switch d.Cmd {
	case "simple":
		cfg, trk, err = c.Simple(ccs...)
	case "enter-joint":
		var autoLeave bool
		if len(d.CmdArgs) > 0 {
			d.ScanArgs("autoleave", &autoLeave)
		}
		cfg, trk, err = c.EnterJoint(autoLeave, ccs...)
	case "leave-joint":
		if len(ccs) > 0 {
			err = errors.New("this command takes no input")
		} else {
			cfg, trk, err = c.LeaveJoint()
		}
	default:
		return "unknown command"
	}
	if err != nil {
		return err.Error() + "\n"
	}
	c.Tracker.Config = cfg
	c.Tracker.Progress = trk
	return fmt.Sprintf("%s\n%s", c.Tracker.Config, c.Tracker.Progress)
}

func testDataDriven() int {
	mismatches := 0
	for _, name := range []string{
		"joint_autoleave.txt",
		"joint_idempotency.txt",
		"joint_learners_next.txt",
		"joint_safety.txt",
		"simple_idempotency.txt",
		"simple_promote_demote.txt",
		"simple_safety.txt",
		"update.txt",
		"zero.txt",
	} {
		tr := tracker.MakeProgressTracker(10, 0)
		c := &confchange.Changer{
			Tracker:   tr,
			LastIndex: 0, // incremented in this test with each cmd
		}
		mismatches += datadriven.RunFile("../../upstream/raft/confchange/testdata/"+name, name,
			func(d *datadriven.TestData) string {
				return runCmd(c, d)
			})
	}
	return mismatches
}

// rng is a linear congruential generator, so that Go and C++ see the same inputs.
type rng struct {
	state uint64
}

func (r *rng) next() uint64 {
	r.state = r.state*6364136223846793005 + 1442695040888963407
	return r.state >> 11
}

func (r *rng) intn(n int) int {
	return int(r.next() % uint64(n))
}

// perm returns a permutation of [0, n), as rand.Perm does.
func (r *rng) perm(n int) []int {
	m := make([]int, n)
	for i := 0; i < n; i++ {
		j := r.intn(i + 1)
		m[i] = m[j]
		m[j] = i
	}
	return m
}

// fnv is FNV-1a over the text of a record.
func fnv(h uint64, s string) uint64 {
	for i := 0; i < len(s); i++ {
		h ^= uint64(s[i])
		h *= 1099511628211
	}
	return h
}

func genCC(num func() int, id func() uint64, typ func() pb.ConfChangeType) []*pb.ConfChangeSingle {
	var ccs []*pb.ConfChangeSingle
	n := num()
	for i := 0; i < n; i++ {
		ccs = append(ccs, &pb.ConfChangeSingle{Type: typ().Enum(), NodeId: new(id())})
	}
	return ccs
}

// genConfChanges is confChanges.Generate.
func genConfChanges(r *rng) []*pb.ConfChangeSingle {
	num := func() int {
		return 1 + r.intn(9)
	}
	id := func() uint64 {
		// Note that num() >= 1, so we're never returning 1 from this method,
		// meaning that we'll never touch NodeId one, which is special to avoid
		// voterless configs altogether in this test.
		return 1 + uint64(num())
	}
	typ := func() pb.ConfChangeType {
		return pb.ConfChangeType(r.intn(len(pb.ConfChangeType_name)))
	}
	return genCC(num, id, typ)
}

// genInitialChanges is initialChanges.Generate.
func genInitialChanges(r *rng) []*pb.ConfChangeSingle {
	num := func() int {
		return 1 + r.intn(5)
	}
	id := func() uint64 { return uint64(num()) }
	typ := func() pb.ConfChangeType {
		return pb.ConfChangeAddNode
	}
	// NodeId one is special - it's in the initial config and will be a voter
	// always (this is to avoid uninteresting edge cases where the simple conf
	// changes can't easily make progress).
	ccs := append([]*pb.ConfChangeSingle{{Type: pb.ConfChangeAddNode.Enum(), NodeId: new(uint64(1))}}, genCC(num, id, typ)...)
	return ccs
}

// state prints a Changer's config and progress map, as the test's assert.Equal compares them.
func state(c *confchange.Changer) string {
	return fmt.Sprintf("%s\n%s", c.Tracker.Config, c.Tracker.Progress)
}

// show prints a config and a progress map.
func show(cfg tracker.Config, trk tracker.ProgressMap) string {
	return fmt.Sprintf("%s\n%s", cfg, trk)
}

func runWithSimple(c *confchange.Changer, ccs []*pb.ConfChangeSingle) error {
	for _, cc := range ccs {
		cfg, trk, err := c.Simple(cc)
		if err != nil {
			return err
		}
		c.Tracker.Config = cfg
		c.Tracker.Progress = trk
	}
	return nil
}

func runWithJoint(c *confchange.Changer, ccs []*pb.ConfChangeSingle) error {
	cfg, trk, err := c.EnterJoint(false /* autoLeave */, ccs...)
	if err != nil {
		return err
	}
	// Also do this with autoLeave on, just to check that we'd get the same
	// result.
	cfg2a, trk2a, err := c.EnterJoint(true /* autoLeave */, ccs...)
	if err != nil {
		return err
	}
	cfg2a.AutoLeave = false
	if show(cfg, trk) != show(cfg2a, trk2a) {
		return fmt.Errorf("autoLeave differs: %s %s, %s %s", cfg, trk, cfg2a, trk2a)
	}
	c.Tracker.Config = cfg
	c.Tracker.Progress = trk
	cfg2b, trk2b, err := c.LeaveJoint()
	if err != nil {
		return err
	}
	// Reset back to the main branch with autoLeave=false.
	c.Tracker.Config = cfg
	c.Tracker.Progress = trk
	cfg, trk, err = c.LeaveJoint()
	if err != nil {
		return err
	}
	if show(cfg, trk) != show(cfg2b, trk2b) {
		return fmt.Errorf("LeaveJoint differs: %s %s, %s %s", cfg, trk, cfg2b, trk2b)
	}
	c.Tracker.Config = cfg
	c.Tracker.Progress = trk
	return nil
}

func wrapper(invoke func(*confchange.Changer, []*pb.ConfChangeSingle) error, setup, ccs []*pb.ConfChangeSingle) (*confchange.Changer, error) {
	tr := tracker.MakeProgressTracker(10, 0)
	c := &confchange.Changer{
		Tracker:   tr,
		LastIndex: 10,
	}
	if err := runWithSimple(c, setup); err != nil {
		return nil, err
	}
	err := invoke(c, ccs)
	return c, err
}

// testQuick is TestConfChangeQuick: simple and joint config changes arrive at the same result.
func testQuick(seed uint64, n int, full int) {
	fmt.Println("== TestConfChangeQuick", seed)
	r := &rng{state: seed}
	h := uint64(14695981039346656037)
	for i := 0; i < n; i++ {
		setup := genInitialChanges(r)
		ccs := genConfChanges(r)
		c1, err1 := wrapper(runWithSimple, setup, ccs)
		c2, err2 := wrapper(runWithJoint, setup, ccs)
		var rec string
		if err1 != nil || err2 != nil {
			rec = fmt.Sprintf("%d errors: %v %v", i, err1, err2)
		} else {
			s1 := state(c1)
			s2 := state(c2)
			rec = fmt.Sprintf("%d equal=%v\ninitial setup: %s\nchanges: %s\n%s", i, s1 == s2,
				confchange.Describe(setup...), confchange.Describe(ccs...), s1)
			if s1 != s2 {
				rec += "joint:\n" + s2
			}
		}
		if i < full {
			fmt.Println(rec)
		} else {
			h = fnv(h, rec)
		}
	}
	fmt.Printf("hash %016x\n", h)
}

// genConfState is rndConfChange.Generate.
func genConfState(r *rng) *pb.ConfState {
	conv := func(sl []int) []uint64 {
		// We want IDs but the incoming slice is zero-indexed, so add one to
		// each.
		out := make([]uint64, len(sl))
		for i := range sl {
			out[i] = uint64(sl[i] + 1)
		}
		return out
	}

	cs := &pb.ConfState{}
	// NB: never generate the empty ConfState, that one should be unit tested.
	nVoters := 1 + r.intn(5)

	nLearners := r.intn(5)
	// The number of voters that are in the outgoing config but not in the
	// incoming one. (We'll additionally retain a random number of the
	// incoming voters below).
	nRemovedVoters := r.intn(3)

	// Voters, learners, and removed voters must not overlap. A "removed voter"
	// is one that we have in the outgoing config but not the incoming one.
	ids := conv(r.perm(2 * (nVoters + nLearners + nRemovedVoters)))

	cs.Voters = ids[:nVoters]
	ids = ids[nVoters:]

	if nLearners > 0 {
		cs.Learners = ids[:nLearners]
		ids = ids[nLearners:]
	}

	// Roll the dice on how many of the incoming voters we decide were also
	// previously voters.
	//
	// NB: this code avoids creating non-nil empty slices (here and below).
	nOutgoingRetainedVoters := r.intn(nVoters + 1)
	if nOutgoingRetainedVoters > 0 || nRemovedVoters > 0 {
		cs.VotersOutgoing = append([]uint64(nil), cs.Voters[:nOutgoingRetainedVoters]...)
		cs.VotersOutgoing = append(cs.VotersOutgoing, ids[:nRemovedVoters]...)
	}
	// Only outgoing voters that are not also incoming voters can be in
	// LearnersNext (they represent demotions).
	if nRemovedVoters > 0 {
		if nLearnersNext := r.intn(nRemovedVoters + 1); nLearnersNext > 0 {
			cs.LearnersNext = ids[:nLearnersNext]
		}
	}

	cs.AutoLeave = new(len(cs.VotersOutgoing) > 0 && r.intn(2) == 1)
	return cs
}

func printConfState(cs *pb.ConfState) string {
	return fmt.Sprintf("voters=%v learners=%v outgoing=%v learners_next=%v autoleave=%v nil=%v,%v,%v,%v,%v",
		cs.Voters, cs.Learners, cs.VotersOutgoing, cs.LearnersNext, cs.GetAutoLeave(),
		cs.Voters == nil, cs.Learners == nil, cs.VotersOutgoing == nil, cs.LearnersNext == nil, cs.AutoLeave == nil)
}

// restore is the function f of TestRestore. It returns the record of a case.
func restore(cs *pb.ConfState) string {
	chg := confchange.Changer{
		Tracker:   tracker.MakeProgressTracker(20, 0),
		LastIndex: 10,
	}
	in := printConfState(cs)
	cfg, trk, err := confchange.Restore(chg, cs)
	if err != nil {
		return fmt.Sprintf("%s\nerror: %v", in, err)
	}
	chg.Tracker.Config = cfg
	chg.Tracker.Progress = trk

	for _, sl := range [][]uint64{
		cs.Voters,
		cs.Learners,
		cs.VotersOutgoing,
		cs.LearnersNext,
	} {
		slices.Sort(sl)
	}

	cs2 := chg.Tracker.ConfState()
	// NB: cs.Equivalent does the same "sorting" dance internally, but let's
	// test it a bit here instead of relying on it.
	return fmt.Sprintf("%s\n%s\n%s\n%sequal=%v equivalent=%v,%v", in, printConfState(cs2), chg.Tracker.Config,
		chg.Tracker.Progress, printConfState(cs) == printConfState(cs2), cs.Equivalent(cs2), cs2.Equivalent(cs))
}

func ids(sl ...uint64) []uint64 {
	return sl
}

// testRestore is TestRestore.
func testRestore(seed uint64, n int, full int) {
	fmt.Println("== TestRestore", seed)
	if seed == 1 {
		// Unit tests.
		for _, cs := range []*pb.ConfState{
			{},
			{Voters: ids(1, 2, 3)},
			{Voters: ids(1, 2, 3), Learners: ids(4, 5, 6)},
			{Voters: ids(1, 2, 3), Learners: ids(5), VotersOutgoing: ids(1, 2, 4, 6), LearnersNext: ids(4)},
			// A learner without voters fails, and so does Restore.
			{Learners: ids(1)},
		} {
			pb.EnsureConfState(cs)
			fmt.Println(restore(cs))
		}
	}
	r := &rng{state: seed}
	h := uint64(14695981039346656037)
	for i := 0; i < n; i++ {
		rec := fmt.Sprint(i, " ", restore(genConfState(r)))
		if i < full {
			fmt.Println(rec)
		} else {
			h = fnv(h, rec)
		}
	}
	fmt.Printf("hash %016x\n", h)
}

// set returns a set of IDs.
func set(ids ...uint64) map[uint64]struct{} {
	m := map[uint64]struct{}{}
	for _, id := range ids {
		m[id] = struct{}{}
	}
	return m
}

// progress returns a progress map with the given voters and learners.
func progress(voters, learners []uint64) tracker.ProgressMap {
	m := tracker.ProgressMap{}
	for _, id := range voters {
		m[id] = &tracker.Progress{}
	}
	for _, id := range learners {
		m[id] = &tracker.Progress{IsLearner: true}
	}
	return m
}

// checkTracker prints the error of a change on a Changer whose tracker has the given config and
// progress, which is the error of checkInvariants on them.
func checkTracker(i int, cfg tracker.Config, trk tracker.ProgressMap) {
	c := &confchange.Changer{Tracker: tracker.MakeProgressTracker(10, 0), LastIndex: 10}
	c.Tracker.Config = cfg
	c.Tracker.Progress = trk
	_, _, err := c.Simple()
	fmt.Println(i, err)
}

// testInvariants checks that a Changer rejects a tracker whose config and progress disagree.
func testInvariants() {
	fmt.Println("== checkInvariants")
	checkTracker(0, tracker.Config{Voters: quorum.JointConfig{set(1)}}, progress(nil, nil))
	checkTracker(1, tracker.Config{Voters: quorum.JointConfig{set(1), set(2)}, Learners: set(2)}, progress([]uint64{1}, []uint64{2}))
	checkTracker(2, tracker.Config{Voters: quorum.JointConfig{set(1, 2)}, Learners: set(2)}, progress([]uint64{1}, []uint64{2}))
	checkTracker(3, tracker.Config{Voters: quorum.JointConfig{set(1)}, Learners: set(2)}, progress([]uint64{1, 2}, nil))
	checkTracker(4, tracker.Config{Voters: quorum.JointConfig{set(1), set(1)}, LearnersNext: set(2)}, progress([]uint64{1, 2}, nil))
	checkTracker(5, tracker.Config{Voters: quorum.JointConfig{set(1), set(1, 2)}, LearnersNext: set(2)}, progress([]uint64{1}, []uint64{2}))
	checkTracker(6, tracker.Config{Voters: quorum.JointConfig{set(1), set()}}, progress([]uint64{1}, nil))
	checkTracker(7, tracker.Config{Voters: quorum.JointConfig{set(1)}, LearnersNext: set()}, progress([]uint64{1}, nil))
	checkTracker(8, tracker.Config{Voters: quorum.JointConfig{set(1)}, AutoLeave: true}, progress([]uint64{1}, nil))
	checkTracker(9, tracker.Config{Voters: quorum.JointConfig{set(1)}, Learners: set(2)}, progress([]uint64{1}, []uint64{2}))
}

func main() {
	mismatches := testDataDriven()
	fmt.Println("mismatches:", mismatches)
	testQuick(1, 1000, 5)
	testQuick(2, 3000, 0)
	testRestore(1, 1000, 20)
	testRestore(2, 3000, 0)
	testInvariants()
	if mismatches != 0 {
		os.Exit(1)
	}
}
