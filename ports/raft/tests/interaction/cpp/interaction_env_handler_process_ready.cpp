#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleProcessReady(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto idxs = nodeIdxs(d);
  for (auto [_eo_range_key, idx] : eo::range(idxs)) {
    error err{};
    if (eo::len(idxs) > 1) {
      fmt::Fprintf(env->Output, "> %d handling Ready\n"s, idx + 1);
      co_await InteractionEnv::withIndent(env,
        [=, &err]() mutable -> func<> { err = co_await InteractionEnv::ProcessReady(env, idx); });
    } else {
      err = co_await InteractionEnv::ProcessReady(env, idx);
    }
    if (err != nullptr) {
      co_return err;
    }
  }
  co_return nullptr;
}

// ProcessReady runs Ready handling on the node with the given index.
auto InteractionEnv::ProcessReady(ptr<InteractionEnv> env, int64_t idx) -> func<error> {
  // TODO(tbg): Allow simulating crashes here.
  auto n = ptr(env->Nodes, &eo::at(env->Nodes, idx));
  auto rd = co_await raft::RawNode::Ready(n->RawNode);
  RedirectLogger::WriteString(env->Output, raft::DescribeReady(rd, defaultEntryFormatter));

  if (!n->Config->AsyncStorageWrites) {
    if (auto err = co_await processAppend(n, rd.HardState, rd.Entries, rd.Snapshot); err != nullptr) {
      co_return err;
    }
    if (auto err = co_await processApply(n, rd.CommittedEntries); err != nullptr) {
      co_return err;
    }
  }

  for (auto [_eo_range_key, m] : eo::range(rd.Messages)) {
    if (raft::IsLocalMsgTarget(raftpb::Message::GetTo(m))) {
      if (!n->Config->AsyncStorageWrites) {
        panic("unexpected local msg target"s);
      }
      if (auto _eo_switch = raftpb::Message::GetType(m); _eo_switch == raftpb::MsgStorageAppend) {
        n->AppendWork = eo::append(n->AppendWork, {m});
      } else if (_eo_switch == raftpb::MsgStorageApply) {
        n->ApplyWork = eo::append(n->ApplyWork, {m});
      } else {
        panic(fmt::Sprintf("unexpected message type %s"s, raftpb::Message::GetType(m)));
      }
    } else {
      env->Messages = eo::append(env->Messages, {m});
    }
  }

  if (!n->Config->AsyncStorageWrites) {
    co_await raft::RawNode::Advance(n->RawNode, rd);
  }
  co_return nullptr;
}

} // namespace github_com_conr2d_raft_tests_interaction
