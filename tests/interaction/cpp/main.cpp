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
#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

void setRandomizedElectionTimeout(ptr<raft::RawNode> rn, int64_t v) {
  rn->raft->randomizedElectionTimeout = v;
}

auto eo_main() -> func<> {
  auto mismatches = int64_t{0};
  for (auto [_eo_range_key, name] : eo::range(slice<std::string>::of({
         "async_storage_writes_append_aba_race.txt"s,
         "async_storage_writes.txt"s,
         "campaign_learner_must_vote.txt"s,
         "campaign.txt"s,
         "checkquorum.txt"s,
         "confchange_disable_validation.txt"s,
         "confchange_v1_add_single.txt"s,
         "confchange_v1_remove_leader_stepdown.txt"s,
         "confchange_v1_remove_leader.txt"s,
         "confchange_v2_add_double_auto.txt"s,
         "confchange_v2_add_double_implicit.txt"s,
         "confchange_v2_add_single_auto.txt"s,
         "confchange_v2_add_single_explicit.txt"s,
         "confchange_v2_replace_leader_stepdown.txt"s,
         "confchange_v2_replace_leader.txt"s,
         "forget_leader_prevote_checkquorum.txt"s,
         "forget_leader_read_only_lease_based.txt"s,
         "forget_leader.txt"s,
         "heartbeat_resp_recovers_from_probing.txt"s,
         "lagging_commit.txt"s,
         "prevote_checkquorum.txt"s,
         "prevote.txt"s,
         "probe_and_replicate.txt"s,
         "replicate_pause.txt"s,
         "single_node.txt"s,
         "slow_follower_after_compaction.txt"s,
         "snapshot_succeed_via_app_resp_behind.txt"s,
         "snapshot_succeed_via_app_resp.txt"s,
       }))) {
    auto env = NewInteractionEnv(New<InteractionOpts>(InteractionOpts{
      .SetRandomizedElectionTimeout = setRandomizedElectionTimeout,
    }));
    mismatches += co_await datadriven::RunFile("../../upstream/raft/testdata/"s + name,
      name,
      [=](ptr<datadriven::TestData> d) mutable -> func<std::string> {
        co_return co_await InteractionEnv::Handle(env, *d);
      });
  }
  fmt::Println("mismatches:"s, mismatches);
  if (mismatches != 0) {
    os::Exit(1);
  }
}

} // namespace github_com_conr2d_raft_tests_interaction

func<> eo_init() {
  co_await github_com_conr2d_raft_tests_datadriven::eo_init();
  co_await go_etcd_io_raft_v3_quorum::eo_init();
  co_await go_etcd_io_raft_v3_raftpb::eo_init();
  co_await go_etcd_io_raft_v3_tracker::eo_init();
  co_await go_etcd_io_raft_v3_confchange::eo_init();
  co_await go_etcd_io_raft_v3::eo_init();
  co_await github_com_conr2d_raft_tests_interaction::eo_init();
}

func<> eo_main() {
  co_await github_com_conr2d_raft_tests_interaction::eo_main();
}
