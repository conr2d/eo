#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleCampaign(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto idx = firstAsNodeIdx(d);
  co_return co_await InteractionEnv::Campaign(env, idx);
}

// Campaign the node at the given index.
auto InteractionEnv::Campaign(ptr<InteractionEnv> env, int64_t idx) -> func<error> {
  co_return co_await raft::RawNode::Campaign(eo::at(env->Nodes, idx).RawNode);
}

} // namespace github_com_conr2d_raft_tests_interaction
