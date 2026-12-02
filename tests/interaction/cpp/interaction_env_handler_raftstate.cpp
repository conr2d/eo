#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

// isVoter checks whether node id is in the voter list within st.
auto isVoter(uint64_t id, raft::Status st) -> bool {
  auto idMap = quorum::JointConfig::IDs(st.Config.Voters);
  for (auto [idx, _eo_range_value] : eo::range(idMap)) {
    if (id == idx) {
      return true;
    }
  }
  return false;
}

// handleRaftState pretty-prints the raft state for all nodes to the output buffer.
// For each node, the information is based on its own configuration view.
auto InteractionEnv::handleRaftState(ptr<InteractionEnv> env) -> func<error> {
  for (auto [_eo_range_key, n] : eo::range(env->Nodes)) {
    auto st = co_await raft::RawNode::Status(n.RawNode);
    std::string voterStatus{};
    if (isVoter(st.BasicStatus.ID, st)) {
      voterStatus = "(Voter)"s;
    } else {
      voterStatus = "(Non-Voter)"s;
    }
    fmt::Fprintf(env->Output,
      "%d: %s %s Term:%d Lead:%d\n"s,
      st.BasicStatus.ID,
      st.BasicStatus.SoftState.RaftState,
      voterStatus,
      pb::HardState::GetTerm(st.BasicStatus.HardState),
      st.BasicStatus.SoftState.Lead);
  }
  co_return nullptr;
}

} // namespace github_com_conr2d_raft_tests_interaction
