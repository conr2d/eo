// The test of etcd raft's raft package by interaction_test.go, run on the files of testdata with
// rafttest's InteractionEnv. The files interaction_env*.go are rafttest's, in package main, with
// these changes:
//
//   - the handlers take no *testing.T, so arg.Scan, d.ScanArgs, firstAsInt, firstAsNodeIdx, and
//     nodeIdxs take none either, and t.Fatal, t.Fatalf, require.Len, and require.NotZero panic;
//   - datadriven is this repository's port of github.com/cockroachdb/datadriven.
//
// raft.SetRandomizedElectionTimeout is in raft_test.go, which a program cannot import, so
// setRandomizedElectionTimeout writes the field it writes through reflect and unsafe. The C++
// translation writes the field directly, since a C++ struct's fields are public.
package main

import (
	"fmt"
	"os"
	"reflect"
	"unsafe"

	"github.com/conr2d/raft/tests/datadriven"
	"go.etcd.io/raft/v3"
)

func setRandomizedElectionTimeout(rn *raft.RawNode, v int) {
	r := reflect.ValueOf(rn).Elem().FieldByName("raft").Elem()
	f := r.FieldByName("randomizedElectionTimeout")
	*(*int)(unsafe.Pointer(f.UnsafeAddr())) = v
}

func main() {
	mismatches := 0
	for _, name := range []string{
		"async_storage_writes_append_aba_race.txt",
		"async_storage_writes.txt",
		"campaign_learner_must_vote.txt",
		"campaign.txt",
		"checkquorum.txt",
		"confchange_disable_validation.txt",
		"confchange_v1_add_single.txt",
		"confchange_v1_remove_leader_stepdown.txt",
		"confchange_v1_remove_leader.txt",
		"confchange_v2_add_double_auto.txt",
		"confchange_v2_add_double_implicit.txt",
		"confchange_v2_add_single_auto.txt",
		"confchange_v2_add_single_explicit.txt",
		"confchange_v2_replace_leader_stepdown.txt",
		"confchange_v2_replace_leader.txt",
		"forget_leader_prevote_checkquorum.txt",
		"forget_leader_read_only_lease_based.txt",
		"forget_leader.txt",
		"heartbeat_resp_recovers_from_probing.txt",
		"lagging_commit.txt",
		"prevote_checkquorum.txt",
		"prevote.txt",
		"probe_and_replicate.txt",
		"replicate_pause.txt",
		"single_node.txt",
		"slow_follower_after_compaction.txt",
		"snapshot_succeed_via_app_resp_behind.txt",
		"snapshot_succeed_via_app_resp.txt",
	} {
		env := NewInteractionEnv(&InteractionOpts{
			SetRandomizedElectionTimeout: setRandomizedElectionTimeout,
		})
		mismatches += datadriven.RunFile("../../upstream/raft/testdata/"+name, name,
			func(d *datadriven.TestData) string {
				return env.Handle(*d)
			})
	}
	fmt.Println("mismatches:", mismatches)
	if mismatches != 0 {
		os.Exit(1)
	}
}
