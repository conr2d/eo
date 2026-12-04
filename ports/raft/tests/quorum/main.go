// The test of etcd raft's quorum package: quorum/datadriven_test.go, run on the files of
// quorum/testdata, with alternativeMajorityCommittedIndex from quorum/quick_test.go. The test is in
// package quorum and this program is not, so mapAckIndexer is declared here, the names of the
// package are qualified, and require and t.Fatalf become panics.
package main

import (
	"fmt"
	"math"
	"os"
	"strings"

	"github.com/conr2d/raft/tests/datadriven"
	"go.etcd.io/raft/v3/quorum"
)

type mapAckIndexer map[uint64]quorum.Index

func (m mapAckIndexer) AckedIndex(id uint64) (quorum.Index, bool) {
	idx, ok := m[id]
	return idx, ok
}

// alternativeMajorityCommittedIndex is a smoke test of CommittedIndex, from quick_test.go.
func alternativeMajorityCommittedIndex(c quorum.MajorityConfig, l quorum.AckedIndexer) quorum.Index {
	if len(c) == 0 {
		return math.MaxUint64
	}

	idToIdx := map[uint64]quorum.Index{}
	for id := range c {
		if idx, ok := l.AckedIndex(id); ok {
			idToIdx[id] = idx
		}
	}

	// Build a map from index to voters who have acked that or any higher index.
	idxToVotes := map[quorum.Index]int{}
	for _, idx := range idToIdx {
		idxToVotes[idx] = 0
	}

	for _, idx := range idToIdx {
		for idy := range idxToVotes {
			if idy > idx {
				continue
			}
			idxToVotes[idy]++
		}
	}

	// Find the maximum index that has achieved quorum.
	q := len(c)/2 + 1
	var maxQuorumIdx quorum.Index
	for idx, n := range idxToVotes {
		if n >= q && idx > maxQuorumIdx {
			maxQuorumIdx = idx
		}
	}

	return maxQuorumIdx
}

func makeLookuper(idxs []quorum.Index, ids, idsj []uint64) mapAckIndexer {
	l := mapAckIndexer{}
	var p int // next to consume from idxs
	for _, id := range append(append([]uint64(nil), ids...), idsj...) {
		if _, ok := l[id]; ok {
			continue
		}
		if p < len(idxs) {
			// NB: this creates zero entries for placeholders that we remove later.
			// The upshot of doing it that way is to avoid having to specify place-
			// holders multiple times when omitting voters present in both halves of
			// a joint config.
			l[id] = idxs[p]
			p++
		}
	}

	for id := range l {
		// Zero entries are created by _ placeholders; we don't want
		// them in the lookuper because "no entry" is different from
		// "zero entry". Note that we prevent tests from specifying
		// zero commit indexes, so that there's no confusion between
		// the two concepts.
		if l[id] == 0 {
			delete(l, id)
		}
	}
	return l
}

func overlay(c quorum.MajorityConfig, l quorum.AckedIndexer, id uint64, idx quorum.Index) quorum.AckedIndexer {
	ll := mapAckIndexer{}
	for iid := range c {
		if iid == id {
			ll[iid] = idx
		} else if idx, ok := l.AckedIndex(iid); ok {
			ll[iid] = idx
		}
	}
	return ll
}

func run(d *datadriven.TestData) string {
	// Example input:
	//
	// committed cfg=(1,2,3) cfgj=(1,2,3) idx=(100,101,99)
	//
	// "committed" is the operation, a majority config and a joint config are
	// given, and the indexes acked by voters 1, 2 and 3 are 100, 101 and 99.
	var joint bool
	var ids, idsj []uint64
	var idxs []quorum.Index
	var votes []quorum.Index

	for _, arg := range d.CmdArgs {
		for i := range arg.Vals {
			switch arg.Key {
			case "cfg":
				var n uint64
				arg.Scan(i, &n)
				ids = append(ids, n)
			case "cfgj":
				joint = true
				if arg.Vals[i] == "zero" {
					if len(arg.Vals) != 1 {
						panic("cannot mix 'zero' into configuration")
					}
				} else {
					var n uint64
					arg.Scan(i, &n)
					idsj = append(idsj, n)
				}
			case "idx":
				var n uint64
				// Register placeholders as zeroes.
				if arg.Vals[i] != "_" {
					arg.Scan(i, &n)
					if n == 0 {
						// This is a restriction caused by the above
						// special-casing for _.
						panic("cannot use 0 as idx")
					}
				}
				idxs = append(idxs, quorum.Index(n))
			case "votes":
				var s string
				arg.Scan(i, &s)
				switch s {
				case "y":
					votes = append(votes, 2)
				case "n":
					votes = append(votes, 1)
				case "_":
					votes = append(votes, 0)
				default:
					panic(fmt.Sprintf("unknown vote: %s", s))
				}
			default:
				panic(fmt.Sprintf("unknown arg %s", arg.Key))
			}
		}
	}

	// Build the two majority configs.
	c := quorum.MajorityConfig{}
	for _, id := range ids {
		c[id] = struct{}{}
	}
	cj := quorum.MajorityConfig{}
	for _, id := range idsj {
		cj[id] = struct{}{}
	}

	// Verify that the inputs make sense.
	{
		input := idxs
		if d.Cmd == "vote" {
			input = votes
		}
		if voters := quorum.JointConfig([2]quorum.MajorityConfig{c, cj}).IDs(); len(voters) != len(input) {
			return fmt.Sprintf("error: mismatched input (explicit or _) for voters %v: %v",
				voters, input)
		}
	}

	var buf strings.Builder
	switch d.Cmd {
	case "committed":
		l := makeLookuper(idxs, ids, idsj)

		// Branch based on whether this is a majority or joint quorum
		// test case.
		if !joint {
			idx := c.CommittedIndex(l)
			fmt.Fprint(&buf, c.Describe(l))
			// These alternative computations should return the same
			// result. If not, print to the output.
			if aIdx := alternativeMajorityCommittedIndex(c, l); aIdx != idx {
				fmt.Fprintf(&buf, "%s <-- via alternative computation\n", aIdx)
			}
			// Joining a majority with the empty majority should give same result.
			if aIdx := quorum.JointConfig([2]quorum.MajorityConfig{c, {}}).CommittedIndex(l); aIdx != idx {
				fmt.Fprintf(&buf, "%s <-- via zero-joint quorum\n", aIdx)
			}
			// Joining a majority with itself should give same result.
			if aIdx := quorum.JointConfig([2]quorum.MajorityConfig{c, c}).CommittedIndex(l); aIdx != idx {
				fmt.Fprintf(&buf, "%s <-- via self-joint quorum\n", aIdx)
			}
			for id := range c {
				iidx, _ := l.AckedIndex(id)
				if idx > iidx && iidx > 0 {
					// If the committed index was definitely above the currently
					// inspected idx, the result shouldn't change if we lower it
					// further.
					lo := overlay(c, l, id, iidx-1)
					if aIdx := c.CommittedIndex(lo); aIdx != idx {
						fmt.Fprintf(&buf, "%s <-- overlaying %d->%d", aIdx, id, iidx)
					}
					lo = overlay(c, l, id, 0)
					if aIdx := c.CommittedIndex(lo); aIdx != idx {
						fmt.Fprintf(&buf, "%s <-- overlaying %d->0", aIdx, id)
					}
				}
			}
			fmt.Fprintf(&buf, "%s\n", idx)
		} else {
			cc := quorum.JointConfig([2]quorum.MajorityConfig{c, cj})
			fmt.Fprint(&buf, cc.Describe(l))
			idx := cc.CommittedIndex(l)
			// Interchanging the majorities shouldn't make a difference. If it does, print.
			if aIdx := quorum.JointConfig([2]quorum.MajorityConfig{cj, c}).CommittedIndex(l); aIdx != idx {
				fmt.Fprintf(&buf, "%s <-- via symmetry\n", aIdx)
			}
			fmt.Fprintf(&buf, "%s\n", idx)
		}
	case "vote":
		ll := makeLookuper(votes, ids, idsj)
		l := map[uint64]bool{}
		for id, v := range ll {
			l[id] = v != 1 // NB: 1 == false, 2 == true
		}

		if !joint {
			// Test a majority quorum.
			r := c.VoteResult(l)
			fmt.Fprintf(&buf, "%v\n", r)
		} else {
			// Run a joint quorum test case.
			r := quorum.JointConfig([2]quorum.MajorityConfig{c, cj}).VoteResult(l)
			// Interchanging the majorities shouldn't make a difference. If it does, print.
			if ar := quorum.JointConfig([2]quorum.MajorityConfig{cj, c}).VoteResult(l); ar != r {
				fmt.Fprintf(&buf, "%v <-- via symmetry\n", ar)
			}
			fmt.Fprintf(&buf, "%v\n", r)
		}
	default:
		panic(fmt.Sprintf("unknown command: %s", d.Cmd))
	}
	return buf.String()
}

func main() {
	mismatches := 0
	for _, name := range []string{"joint_commit.txt", "joint_vote.txt", "majority_commit.txt", "majority_vote.txt"} {
		mismatches += datadriven.RunFile("../../upstream/raft/quorum/testdata/"+name, name, run)
	}
	fmt.Println("mismatches:", mismatches)
	if mismatches != 0 {
		os.Exit(1)
	}
}
