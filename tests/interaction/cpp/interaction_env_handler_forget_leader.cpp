#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleForgetLeader(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto idx = firstAsNodeIdx(d);
  co_await InteractionEnv::ForgetLeader(env, idx);
  co_return nullptr;
}

// ForgetLeader makes the follower at the given index forget its leader.
auto InteractionEnv::ForgetLeader(ptr<InteractionEnv> env, int64_t idx) -> func<> {
  co_await raft::RawNode::ForgetLeader(eo::at(env->Nodes, idx).RawNode);
}

} // namespace github_com_conr2d_raft_tests_interaction
