#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleCompact(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto idx = firstAsNodeIdx(d);
  auto [newFirstIndex, err] = strconv::ParseUint(eo::at(d.CmdArgs, 1).Key, 10, 64);
  if (err != nullptr) {
    co_return err;
  }
  co_return co_await InteractionEnv::Compact(env, idx, newFirstIndex);
}

// Compact truncates the log on the node at index idx so that the supplied new
// first index results.
auto InteractionEnv::Compact(ptr<InteractionEnv> env, int64_t idx, uint64_t newFirstIndex) -> func<error> {
  if (auto err = co_await eo::at(env->Nodes, idx).Storage.Compact(newFirstIndex); err != nullptr) {
    co_return err;
  }
  co_return co_await InteractionEnv::RaftLog(env, idx);
}

} // namespace github_com_conr2d_raft_tests_interaction
