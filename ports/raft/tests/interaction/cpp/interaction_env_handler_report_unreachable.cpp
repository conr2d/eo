#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleReportUnreachable(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto sl = nodeIdxs(d);
  if (eo::len(sl) != 2) {
    co_return errors::New("must specify exactly two node indexes: node on which to report, and reported node"s);
  }
  co_await raft::RawNode::ReportUnreachable(eo::at(env->Nodes, eo::at(sl, 0)).RawNode,
    eo::at(env->Nodes, eo::at(sl, 1)).Config->ID);
  co_return nullptr;
}

} // namespace github_com_conr2d_raft_tests_interaction
