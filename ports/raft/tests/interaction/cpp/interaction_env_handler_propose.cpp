#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handlePropose(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto idx = firstAsNodeIdx(d);
  if (eo::len(d.CmdArgs) != 2 || eo::len(eo::at(d.CmdArgs, 1).Vals) > 0) {
    panic(fmt::Sprintf("expected exactly one key with no vals: %+v"s, eo::subslice(d.CmdArgs, 1)));
  }
  co_return co_await InteractionEnv::Propose(env, idx, eo::bytes_from_string(eo::at(d.CmdArgs, 1).Key));
}

// Propose a regular entry.
auto InteractionEnv::Propose(ptr<InteractionEnv> env, int64_t idx, slice<uint8_t> data) -> func<error> {
  co_return co_await raft::RawNode::Propose(eo::at(env->Nodes, idx).RawNode, data);
}

} // namespace github_com_conr2d_raft_tests_interaction
