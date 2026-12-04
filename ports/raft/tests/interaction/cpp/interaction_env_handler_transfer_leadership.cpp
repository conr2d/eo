#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleTransferLeadership(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto from = New<uint64_t>();
  auto to = New<uint64_t>();
  datadriven::TestData::ScanArgs(ref(d), "from"s, slice<any>::of({from}));
  datadriven::TestData::ScanArgs(ref(d), "to"s, slice<any>::of({to}));
  if (*from == 0 || *from > uint64_t(eo::len(env->Nodes))) {
    panic("expected valid \"from\" argument"s);
  }
  if (*to == 0 || *to > uint64_t(eo::len(env->Nodes))) {
    panic("expected valid \"to\" argument"s);
  }
  co_return co_await InteractionEnv::transferLeadership(env, *from, *to);
}

// Initiate leadership transfer.
auto InteractionEnv::transferLeadership(ptr<InteractionEnv> env, uint64_t from, uint64_t to) -> func<error> {
  auto fromIdx = from - 1;
  co_await raft::RawNode::TransferLeader(eo::at(env->Nodes, fromIdx).RawNode, to);
  co_return nullptr;
}

} // namespace github_com_conr2d_raft_tests_interaction
