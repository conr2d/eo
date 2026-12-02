// The test of etcd raft's tracker package:
//
//   - the tests of tracker/progress_test.go, with assert as printed results;
//   - the tests of tracker/inflights_test.go. They are in package tracker and build an Inflights
//     from its unexported fields, which this program cannot, so it builds them with NewInflights
//     and Add, and prints the unexported fields with %+v where the tests compare them;
//   - the ProgressTracker on fixed configurations: its String, ConfState, IsSingleton, Committed,
//     QuorumActive, VoterNodes, LearnerNodes, Visit, votes, and Clone;
//   - a random test of Progress, which applies a seeded sequence of every method, including the
//     ones that panic, and prints the Progress and its Inflights after each step;
//   - a random test of ProgressTracker, on seeded configurations, progress maps, and votes.
//
// The first records of a random test print in full and the rest as a hash.
package main

import (
	"fmt"
	"os"
	"strings"

	"go.etcd.io/raft/v3/quorum"
	"go.etcd.io/raft/v3/tracker"
)

var out strings.Builder

func emit(s string) {
	out.WriteString(s)
	out.WriteByte('\n')
}

func flush() {
	fmt.Print(out.String())
	out.Reset()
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

// fnv is FNV-1a over the text of a record.
func fnv(h uint64, s string) uint64 {
	for i := 0; i < len(s); i++ {
		h ^= uint64(s[i])
		h *= 1099511628211
	}
	return h
}

// attempt calls f and records the value of a panic.
func attempt(name string, f func()) {
	defer func() {
		if r := recover(); r != nil {
			emit(name + " panic: " + fmt.Sprint(r))
		}
	}()
	f()
}

// dump prints a Progress with its unexported fields, and its Inflights.
func dump(pr *tracker.Progress) string {
	c := *pr
	c.Inflights = nil
	if pr.Inflights == nil {
		return fmt.Sprintf("%+v", c)
	}
	return fmt.Sprintf("%+v %+v", c, *pr.Inflights)
}

func testProgress() {
	emit("== TestProgressString")
	ins := tracker.NewInflights(1, 0)
	ins.Add(123, 1)
	pr := &tracker.Progress{
		Match:            1,
		Next:             2,
		State:            tracker.StateSnapshot,
		PendingSnapshot:  123,
		RecentActive:     false,
		MsgAppFlowPaused: true,
		Inflights:        ins,
		IsLearner:        true,
	}
	emit(pr.String())

	emit("== TestProgressIsPaused")
	type pausedCase struct {
		state  tracker.StateType
		paused bool
		w      bool
	}
	pausedCases := []pausedCase{
		{tracker.StateProbe, false, false},
		{tracker.StateProbe, true, true},
		{tracker.StateReplicate, false, false},
		{tracker.StateReplicate, true, true},
		{tracker.StateSnapshot, false, true},
		{tracker.StateSnapshot, true, true},
	}
	for i, tt := range pausedCases {
		p := &tracker.Progress{
			State:            tt.state,
			MsgAppFlowPaused: tt.paused,
			Inflights:        tracker.NewInflights(256, 0),
		}
		emit(fmt.Sprint(i, tt.w, p.IsPaused()))
	}

	emit("== TestProgressResume")
	p := &tracker.Progress{
		Next:             2,
		MsgAppFlowPaused: true,
	}
	p.MaybeDecrTo(1, 1)
	emit(fmt.Sprint(p.MsgAppFlowPaused))
	p.MsgAppFlowPaused = true
	p.MaybeUpdate(2)
	emit(fmt.Sprint(p.MsgAppFlowPaused))

	emit("== TestProgressBecomeProbe")
	match := uint64(1)
	type probeCase struct {
		p     *tracker.Progress
		wnext uint64
	}
	probeCases := []probeCase{
		{
			&tracker.Progress{Match: match, Next: 5, State: tracker.StateReplicate, Inflights: tracker.NewInflights(256, 0)},
			2,
		},
		{
			// snapshot finish
			&tracker.Progress{Match: match, Next: 5, State: tracker.StateSnapshot, PendingSnapshot: 10, Inflights: tracker.NewInflights(256, 0)},
			11,
		},
		{
			// snapshot failure
			&tracker.Progress{Match: match, Next: 5, State: tracker.StateSnapshot, PendingSnapshot: 0, Inflights: tracker.NewInflights(256, 0)},
			2,
		},
	}
	for i, tt := range probeCases {
		tt.p.BecomeProbe()
		emit(fmt.Sprint(i, tt.p.State, tt.p.Match, tt.wnext, tt.p.Next))
	}

	emit("== TestProgressBecomeReplicate")
	p = &tracker.Progress{Match: 1, Next: 5, State: tracker.StateProbe, Inflights: tracker.NewInflights(256, 0)}
	p.BecomeReplicate()
	emit(fmt.Sprint(p.State, p.Match, p.Next))

	emit("== TestProgressBecomeSnapshot")
	p = &tracker.Progress{Match: 1, Next: 5, State: tracker.StateProbe, Inflights: tracker.NewInflights(256, 0)}
	p.BecomeSnapshot(10)
	emit(fmt.Sprint(p.State, p.Match, p.PendingSnapshot))

	emit("== TestProgressUpdate")
	prevM := uint64(3)
	prevN := uint64(5)
	type updateCase struct {
		update uint64
		wm     uint64
		wn     uint64
		wok    bool
	}
	updateCases := []updateCase{
		{prevM - 1, prevM, prevN, false},        // do not decrease match, next
		{prevM, prevM, prevN, false},            // do not decrease next
		{prevM + 1, prevM + 1, prevN, true},     // increase match, do not decrease next
		{prevM + 2, prevM + 2, prevN + 1, true}, // increase match, next
	}
	for i, tt := range updateCases {
		p := &tracker.Progress{
			Match: prevM,
			Next:  prevN,
		}
		ok := p.MaybeUpdate(tt.update)
		emit(fmt.Sprint(i, tt.wok, ok, tt.wm, p.Match, tt.wn, p.Next))
	}

	emit("== TestProgressMaybeDecr")
	type decrCase struct {
		state    tracker.StateType
		m        uint64
		n        uint64
		rejected uint64
		last     uint64
		w        bool
		wn       uint64
	}
	decrCases := []decrCase{
		{tracker.StateReplicate, 5, 10, 5, 5, false, 10},
		{tracker.StateReplicate, 5, 10, 4, 4, false, 10},
		{tracker.StateReplicate, 5, 10, 9, 9, true, 6},
		{tracker.StateProbe, 0, 0, 0, 0, false, 0},
		{tracker.StateProbe, 0, 10, 5, 5, false, 10},
		{tracker.StateProbe, 0, 10, 9, 9, true, 9},
		{tracker.StateProbe, 0, 2, 1, 1, true, 1},
		{tracker.StateProbe, 0, 1, 0, 0, true, 1},
		{tracker.StateProbe, 0, 10, 9, 2, true, 3},
		{tracker.StateProbe, 0, 10, 9, 0, true, 1},
	}
	for i, tt := range decrCases {
		p := &tracker.Progress{
			Match: tt.m,
			Next:  tt.n,
			State: tt.state,
		}
		ok := p.MaybeDecrTo(tt.rejected, tt.last)
		emit(fmt.Sprint(i, tt.w, ok, tt.m, p.Match, tt.wn, p.Next))
	}

	emit("== Progress.String")
	for _, ps := range []uint64{0, 1, 2} {
		p := &tracker.Progress{Next: 1, PendingSnapshot: ps, Inflights: tracker.NewInflights(1, 0)}
		emit(p.String())
	}
}

func testInflights() {
	emit("== TestInflightsAdd")
	in := tracker.NewInflights(10, 0)
	for i := 0; i < 5; i++ {
		in.Add(uint64(i), uint64(100+i))
	}
	emit(fmt.Sprintf("%+v", *in))
	for i := 5; i < 10; i++ {
		in.Add(uint64(i), uint64(100+i))
	}
	emit(fmt.Sprintf("%+v", *in))

	// The rotating case: start at 5, as the test sets it.
	in2 := tracker.NewInflights(10, 0)
	for i := 0; i < 6; i++ {
		in2.Add(uint64(i), 1)
	}
	in2.FreeLE(4)
	in2.FreeLE(5)
	emit(fmt.Sprintf("%+v", *in2))
	for i := 0; i < 5; i++ {
		in2.Add(uint64(i), uint64(100+i))
	}
	emit(fmt.Sprintf("%+v", *in2))
	in3 := tracker.NewInflights(10, 0)
	for i := 0; i < 6; i++ {
		in3.Add(uint64(i), 1)
	}
	in3.FreeLE(4)
	for i := 1; i < 10; i++ {
		in3.Add(uint64(10+i), uint64(100+i))
	}
	emit(fmt.Sprintf("%+v %v", *in3, in3.Full()))

	emit("== TestInflightFreeTo")
	in = tracker.NewInflights(10, 0)
	for i := 0; i < 10; i++ {
		in.Add(uint64(i), uint64(100+i))
	}
	in.FreeLE(0)
	emit(fmt.Sprintf("%+v", *in))
	in.FreeLE(4)
	emit(fmt.Sprintf("%+v", *in))
	in.FreeLE(8)
	emit(fmt.Sprintf("%+v", *in))
	// rotating case
	for i := 10; i < 15; i++ {
		in.Add(uint64(i), uint64(100+i))
	}
	in.FreeLE(12)
	emit(fmt.Sprintf("%+v", *in))
	in.FreeLE(14)
	emit(fmt.Sprintf("%+v", *in))
	in.FreeLE(3)
	emit(fmt.Sprintf("%+v", *in))

	emit("== TestInflightsFull")
	type fullCase struct {
		name     string
		size     int
		maxBytes uint64
		fullAt   int
		freeLE   uint64
		againAt  int
	}
	fullCases := []fullCase{
		{name: "always-full", size: 0, fullAt: 0},
		{name: "single-entry", size: 1, fullAt: 1, freeLE: 1, againAt: 2},
		{name: "single-entry-overflow", size: 1, maxBytes: 10, fullAt: 1, freeLE: 1, againAt: 2},
		{name: "multi-entry", size: 15, fullAt: 15, freeLE: 6, againAt: 22},
		{name: "slight-overflow", size: 8, maxBytes: 400, fullAt: 4, freeLE: 2, againAt: 7},
		{name: "exact-max-bytes", size: 8, maxBytes: 406, fullAt: 4, freeLE: 3, againAt: 8},
		{name: "larger-overflow", size: 15, maxBytes: 408, fullAt: 5, freeLE: 1, againAt: 6},
	}
	for _, tc := range fullCases {
		in := tracker.NewInflights(tc.size, tc.maxBytes)
		addUntilFull := func(begin, end int) {
			for i := begin; i < end; i++ {
				if in.Full() {
					emit(fmt.Sprintf("%s: full at %d, want %d", tc.name, i, end))
				}
				in.Add(uint64(i), uint64(100+i))
			}
			emit(fmt.Sprint(tc.name, " full at ", end, ": ", in.Full()))
		}
		addUntilFull(0, tc.fullAt)
		in.FreeLE(tc.freeLE)
		addUntilFull(tc.fullAt, tc.againAt)
		attempt(tc.name, func() { in.Add(100, 1024) })
		emit(fmt.Sprintf("%+v", *in))
	}

	emit("== TestInflightsReset")
	pr := &tracker.Progress{Inflights: tracker.NewInflights(10, 1000)}
	index := uint64(0)
	for epoch := 0; epoch < 100; epoch++ {
		// ResetState resets the Inflights, as the test's in.reset() does.
		pr.ResetState(tracker.StateReplicate)
		for i := 0; i < 5; i++ {
			if pr.Inflights.Full() {
				emit(fmt.Sprint("full at ", epoch, i))
			}
			index++
			pr.Inflights.Add(index, 16)
		}
		pr.Inflights.FreeLE(index - 2)
		if pr.Inflights.Full() || pr.Inflights.Count() != 2 {
			emit(fmt.Sprint("epoch ", epoch, ": ", dump(pr)))
		}
	}
	emit(dump(pr))
	pr.Inflights.FreeLE(index)
	emit(fmt.Sprint(pr.Inflights.Count()))

	emit("== Inflights.Clone")
	in = tracker.NewInflights(4, 0)
	in.Add(1, 10)
	in.Add(2, 20)
	c := in.Clone()
	c.Add(3, 30)
	c.FreeLE(1)
	in.Add(7, 70)
	emit(fmt.Sprintf("%+v", *in))
	emit(fmt.Sprintf("%+v", *c))
	empty := tracker.NewInflights(3, 0).Clone()
	emit(fmt.Sprintf("%+v %v", *empty, empty.Full()))

	// A clone that adds without growing its buffer writes into a buffer of its own.
	in = tracker.NewInflights(4, 0)
	for i := 1; i <= 4; i++ {
		in.Add(uint64(i), uint64(10*i))
	}
	in.FreeLE(2)
	c = in.Clone()
	c.Add(5, 50)
	emit(fmt.Sprintf("%+v", *in))
	emit(fmt.Sprintf("%+v", *c))
}

func set(ids ...uint64) map[uint64]struct{} {
	m := map[uint64]struct{}{}
	for _, id := range ids {
		m[id] = struct{}{}
	}
	return m
}

func describe(p *tracker.ProgressTracker) {
	emit(p.String())
	emit(p.Config.String())
	emit(p.Progress.String())
	cs := p.ConfState()
	emit(fmt.Sprint("ConfState ", cs.Voters, cs.Voters == nil, cs.VotersOutgoing, cs.VotersOutgoing == nil, cs.Learners,
		cs.Learners == nil, cs.LearnersNext, cs.LearnersNext == nil, *cs.AutoLeave))
	emit(fmt.Sprint("IsSingleton ", p.IsSingleton(), " Committed ", p.Committed(), " QuorumActive ", p.QuorumActive()))
	voters := p.VoterNodes()
	learners := p.LearnerNodes()
	emit(fmt.Sprint("VoterNodes ", voters, voters == nil, " LearnerNodes ", learners, learners == nil))
	var visited []string
	p.Visit(func(id uint64, pr *tracker.Progress) {
		visited = append(visited, fmt.Sprintf("%d:%d", id, pr.Match))
	})
	emit(fmt.Sprint("Visit ", visited))
	granted, rejected, result := p.TallyVotes()
	emit(fmt.Sprint("TallyVotes ", granted, rejected, result))
}

func testProgressTracker() {
	emit("== ProgressTracker")
	p := tracker.MakeProgressTracker(3, 100)
	describe(&p)
	emit(fmt.Sprint(p.MaxInflight, p.MaxInflightBytes, p.Votes == nil, p.Learners == nil, p.Voters[1] == nil))

	p.Voters[0][1] = struct{}{}
	p.Progress[1] = &tracker.Progress{Match: 4, Next: 5, RecentActive: true, Inflights: tracker.NewInflights(3, 0)}
	describe(&p)

	for id := uint64(2); id <= 5; id++ {
		p.Voters[0][id] = struct{}{}
		p.Progress[id] = &tracker.Progress{Match: id * 3, Next: id*3 + 1, RecentActive: id%2 == 0, Inflights: tracker.NewInflights(3, 0)}
	}
	p.Voters[1] = quorum.MajorityConfig(set(1, 2, 6))
	p.Progress[6] = &tracker.Progress{Match: 2, Next: 3, RecentActive: true, Inflights: tracker.NewInflights(3, 0)}
	p.Learners = set(7)
	p.LearnersNext = set(8, 9)
	p.Progress[7] = &tracker.Progress{Match: 100, Next: 101, RecentActive: true, Inflights: tracker.NewInflights(3, 0), IsLearner: true}
	p.AutoLeave = true
	p.RecordVote(1, true)
	p.RecordVote(2, false)
	p.RecordVote(2, true)
	p.RecordVote(7, true)
	p.RecordVote(42, false)
	describe(&p)

	p.ResetVotes()
	for id := uint64(1); id <= 6; id++ {
		p.RecordVote(id, id != 3)
	}
	describe(&p)

	clone := p.Clone()
	clone.Voters[0][10] = struct{}{}
	clone.Learners[11] = struct{}{}
	delete(clone.Voters[1], 6)
	emit(clone.String())
	emit(p.String())
	p.Learners = map[uint64]struct{}{}
	p.LearnersNext = nil
	p.Voters[1] = nil
	clone = p.Clone()
	emit(fmt.Sprint(clone.String(), " ", clone.Learners == nil, clone.LearnersNext == nil, clone.Voters[1] == nil))
	describe(&p)

	// More than seven progresses, which Visit sorts in a slice it allocates.
	for id := uint64(10); id < 20; id++ {
		p.Progress[id] = &tracker.Progress{Match: id, Next: id + 1, Inflights: tracker.NewInflights(3, 0)}
	}
	describe(&p)

	// A nil Votes map, a missing Inflights, and a nil Progress in the map.
	var z tracker.ProgressTracker
	emit(fmt.Sprint(z.IsSingleton(), z.Committed(), z.VoterNodes(), z.LearnerNodes() == nil))
	g, r, res := z.TallyVotes()
	emit(fmt.Sprint(g, r, res))
	attempt("RecordVote on nil Votes", func() { z.RecordVote(1, true) })
	attempt("ConfState", func() { emit(fmt.Sprint(*z.ConfState().AutoLeave)) })
	p.Progress[30] = nil
	attempt("Visit with a nil Progress", func() {
		p.Visit(func(id uint64, pr *tracker.Progress) {
			if pr == nil {
				emit(fmt.Sprint("nil progress ", id))
			}
		})
	})
	attempt("Committed with a nil Progress", func() { p.Voters[0][30] = struct{}{}; emit(fmt.Sprint(p.Committed())) })
	attempt("ProgressMap.String with a nil Progress", func() { emit(p.Progress.String()) })
	attempt("Progress.String with nil Inflights", func() { emit((&tracker.Progress{}).String()) })
	attempt("ResetState with nil Inflights", func() { (&tracker.Progress{}).ResetState(tracker.StateProbe) })
	attempt("SentEntries in StateSnapshot", func() {
		(&tracker.Progress{State: tracker.StateSnapshot}).SentEntries(1, 1)
	})
	attempt("SentEntries in StateType(7)", func() {
		(&tracker.Progress{State: tracker.StateType(7)}).SentEntries(0, 0)
	})
	attempt("IsPaused in StateType(3)", func() { (&tracker.Progress{State: tracker.StateType(3)}).IsPaused() })
	attempt("StateType(3).String", func() { emit(tracker.StateType(3).String()) })
	emit(fmt.Sprint(tracker.StateProbe, tracker.StateReplicate, tracker.StateSnapshot))
	emit(fmt.Sprintf("%v %d %T", tracker.StateReplicate, tracker.StateSnapshot, tracker.StateProbe))
}

// randomProgress applies n seeded steps to a Progress and prints it after each of the first full.
func randomProgress(seed uint64, n int, full int) {
	emit(fmt.Sprint("== random Progress ", seed))
	r := &rng{state: seed}
	h := uint64(14695981039346656037)
	pr := &tracker.Progress{
		Match:     uint64(r.intn(4)),
		Inflights: tracker.NewInflights(1+r.intn(6), uint64(r.intn(3)*50)),
	}
	pr.Next = pr.Match + 1
	small := func() uint64 {
		if r.intn(8) == 0 {
			return uint64(r.intn(1 << 20))
		}
		return pr.Match + uint64(r.intn(12)) - 3
	}
	for i := 0; i < n; i++ {
		before := out.Len()
		op := r.intn(16)
		var rec string
		switch op {
		case 0:
			pr.BecomeProbe()
			rec = "BecomeProbe"
		case 1:
			pr.BecomeReplicate()
			rec = "BecomeReplicate"
		case 2:
			s := small()
			pr.BecomeSnapshot(s)
			rec = fmt.Sprint("BecomeSnapshot ", s)
		case 3, 4, 5:
			entries := r.intn(4)
			bytes := uint64(r.intn(60))
			rec = fmt.Sprint("SentEntries ", entries, " ", bytes)
			attempt(rec, func() { pr.SentEntries(entries, bytes) })
		case 6:
			idx := small()
			rec = fmt.Sprint("CanBumpCommit ", idx, " ", pr.CanBumpCommit(idx))
		case 7:
			c := small()
			pr.SentCommit(c)
			rec = fmt.Sprint("SentCommit ", c)
		case 8, 9:
			m := small()
			rec = fmt.Sprint("MaybeUpdate ", m, " ", pr.MaybeUpdate(m))
		case 10, 11:
			rejected := pr.Next - 1
			if r.intn(3) == 0 {
				rejected = small()
			}
			hint := small()
			rec = fmt.Sprint("MaybeDecrTo ", rejected, " ", hint, " ", pr.MaybeDecrTo(rejected, hint))
		case 12:
			to := small()
			pr.Inflights.FreeLE(to)
			rec = fmt.Sprint("FreeLE ", to)
		case 13:
			c := pr.Inflights.Clone()
			c.FreeLE(pr.Next)
			pr.Inflights = c
			rec = fmt.Sprint("Clone ", c.Count())
		case 14:
			pr.RecentActive = !pr.RecentActive
			pr.IsLearner = r.intn(2) == 0
			rec = "flags"
		default:
			pr.MsgAppFlowPaused = !pr.MsgAppFlowPaused
			rec = "flip"
		}
		rec = fmt.Sprint(i, " ", rec, " | ", pr.String(), " | ", pr.IsPaused(), " ", pr.Inflights.Full(), " ",
			pr.Inflights.Count(), " | ", dump(pr))
		if i < full {
			emit(rec)
		} else {
			// A record of a step past full is only hashed, with any panic it emitted.
			h = fnv(h, out.String()[before:])
			h = fnv(h, rec)
			s := out.String()[:before]
			out.Reset()
			out.WriteString(s)
		}
	}
	emit(fmt.Sprintf("hash %016x", h))
}

// randomTracker builds n seeded ProgressTrackers and prints the results of each of the first full.
func randomTracker(seed uint64, n int, full int) {
	emit(fmt.Sprint("== random ProgressTracker ", seed))
	r := &rng{state: seed}
	h := uint64(14695981039346656037)
	subset := func(nilOK bool) map[uint64]struct{} {
		if nilOK && r.intn(4) == 0 {
			return nil
		}
		m := map[uint64]struct{}{}
		k := r.intn(6)
		for j := 0; j < k; j++ {
			m[uint64(1+r.intn(12))] = struct{}{}
		}
		return m
	}
	for i := 0; i < n; i++ {
		before := out.Len()
		p := tracker.MakeProgressTracker(1+r.intn(5), uint64(r.intn(1000)))
		p.Voters[0] = quorum.MajorityConfig(subset(false))
		p.Voters[1] = quorum.MajorityConfig(subset(true))
		p.Learners = subset(true)
		p.LearnersNext = subset(true)
		p.AutoLeave = r.intn(2) == 0
		k := r.intn(14)
		for j := 0; j < k; j++ {
			id := uint64(1 + r.intn(14))
			pr := &tracker.Progress{
				Match:        uint64(r.intn(20)),
				RecentActive: r.intn(3) != 0,
				Inflights:    tracker.NewInflights(2, 0),
				IsLearner:    r.intn(5) == 0,
			}
			pr.Next = pr.Match + 1 + uint64(r.intn(3))
			p.Progress[id] = pr
		}
		k = r.intn(10)
		for j := 0; j < k; j++ {
			p.RecordVote(uint64(1+r.intn(14)), r.intn(2) == 0)
		}
		if r.intn(6) == 0 {
			p.ResetVotes()
		}
		describe(&p)
		if i >= full {
			h = fnv(h, out.String()[before:])
			s := out.String()[:before]
			out.Reset()
			out.WriteString(s)
		}
	}
	emit(fmt.Sprintf("hash %016x", h))
}

func main() {
	testProgress()
	testInflights()
	flush()
	testProgressTracker()
	flush()
	randomProgress(1, 20000, 400)
	randomProgress(2, 20000, 0)
	randomProgress(3, 20000, 0)
	flush()
	randomTracker(1, 3000, 150)
	randomTracker(2, 3000, 0)
	flush()
	os.Exit(0)
}
