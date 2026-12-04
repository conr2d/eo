#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleTickElection(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto idx = firstAsNodeIdx(d);
  co_return co_await InteractionEnv::Tick(env, idx, eo::at(env->Nodes, idx).Config->ElectionTick);
}

auto InteractionEnv::handleTickHeartbeat(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto idx = firstAsNodeIdx(d);
  co_return co_await InteractionEnv::Tick(env, idx, eo::at(env->Nodes, idx).Config->HeartbeatTick);
}

// Tick the node at the given index the given number of times.
auto InteractionEnv::Tick(ptr<InteractionEnv> env, int64_t idx, int64_t num) -> func<error> {
  for (auto i = int64_t{0}; i < num; i++) {
    co_await raft::RawNode::Tick(eo::at(env->Nodes, idx).RawNode);
  }
  co_return nullptr;
}

} // namespace github_com_conr2d_raft_tests_interaction
