#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleSendSnapshot(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto idxs = nodeIdxs(d);
  if (eo::len(idxs) != 2) {
    panic(fmt::Sprintf("expected 2 nodes, got %v"s, idxs));
  }
  co_return co_await InteractionEnv::SendSnapshot(env, eo::at(idxs, 0), eo::at(idxs, 1));
}

// SendSnapshot sends a snapshot.
auto InteractionEnv::SendSnapshot(ptr<InteractionEnv> env, int64_t fromIdx, int64_t toIdx) -> func<error> {
  auto [snap, err] = co_await eo::at(env->Nodes, fromIdx).Storage.Snapshot();
  if (err != nullptr) {
    co_return err;
  }
  auto from = uint64_t(fromIdx + 1);
  auto to = uint64_t(toIdx + 1);
  auto fromStatus = raft::RawNode::BasicStatus(eo::at(env->Nodes, fromIdx).RawNode);
  auto msg = New<raftpb::Message>(raftpb::Message{
    .Type = raftpb::MessageType::Enum(raftpb::MsgSnap),
    .To = New<uint64_t>(to),
    .From = New<uint64_t>(from),
    .Term = New<uint64_t>(pb::HardState::GetTerm(fromStatus.HardState)),
    .Snapshot = snap,
  });
  env->Messages = eo::append(env->Messages, {msg});
  RedirectLogger::WriteString(env->Output, raft::DescribeMessage(msg, nullptr));
  co_return nullptr;
}

} // namespace github_com_conr2d_raft_tests_interaction
