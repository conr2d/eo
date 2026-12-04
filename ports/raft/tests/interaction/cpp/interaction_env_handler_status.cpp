#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleStatus(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto idx = firstAsNodeIdx(d);
  co_return co_await InteractionEnv::Status(env, idx);
}

// Status pretty-prints the raft status for the node at the given index to the output
// buffer.
auto InteractionEnv::Status(ptr<InteractionEnv> env, int64_t idx) -> func<error> {
  // TODO(tbg): actually print the full status.
  auto st = co_await raft::RawNode::Status(eo::at(env->Nodes, idx).RawNode);
  auto m = tracker::ProgressMap(map<uint64_t, ptr<tracker::Progress>>::of({}));
  for (auto [id, pr] : eo::range(st.Progress)) {
    auto _eo_shadow_pr = New<tracker::Progress>(pr); // loop-local copy
    eo::map_entry(m, id) = _eo_shadow_pr;
  }
  fmt::Fprint(env->Output, m);
  co_return nullptr;
}

} // namespace github_com_conr2d_raft_tests_interaction
