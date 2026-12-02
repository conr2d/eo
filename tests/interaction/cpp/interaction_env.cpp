#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto Node::Advance(Node _eo_receiver, raft::Ready _eo_arg_0) -> func<> {
  return raft::RawNode::Advance(_eo_receiver.RawNode, _eo_arg_0);
}

auto Node::Append(Node _eo_receiver, slice<ptr<pb::Entry>> _eo_arg_0) -> func<error> {
  return _eo_receiver.Storage.Append(_eo_arg_0);
}

auto Node::ApplyConfChange(Node _eo_receiver, pb::ConfChangeI cc) -> func<ptr<pb::ConfState>> {
  return raft::RawNode::ApplyConfChange(_eo_receiver.RawNode, cc);
}

auto Node::ApplySnapshot(Node _eo_receiver, ptr<pb::Snapshot> _eo_arg_0) -> func<error> {
  return _eo_receiver.Storage.ApplySnapshot(_eo_arg_0);
}

auto Node::BasicStatus(Node _eo_receiver) -> raft::BasicStatus {
  return raft::RawNode::BasicStatus(_eo_receiver.RawNode);
}

auto Node::Bootstrap(Node _eo_receiver, slice<raft::Peer> peers) -> func<error> {
  return raft::RawNode::Bootstrap(_eo_receiver.RawNode, peers);
}

auto Node::Campaign(Node _eo_receiver) -> func<error> {
  return raft::RawNode::Campaign(_eo_receiver.RawNode);
}

auto Node::Compact(Node _eo_receiver, uint64_t newFirstIndex) -> func<error> {
  return _eo_receiver.Storage.Compact(newFirstIndex);
}

auto Node::Entries(
  Node _eo_receiver, uint64_t lo, uint64_t hi, uint64_t maxSize) -> func<std::tuple<slice<ptr<pb::Entry>>, error>> {
  return _eo_receiver.Storage.Entries(lo, hi, maxSize);
}

auto Node::FirstIndex(Node _eo_receiver) -> func<std::tuple<uint64_t, error>> {
  return _eo_receiver.Storage.FirstIndex();
}

auto Node::ForgetLeader(Node _eo_receiver) -> func<error> {
  return raft::RawNode::ForgetLeader(_eo_receiver.RawNode);
}

auto Node::HasReady(Node _eo_receiver) -> bool {
  return raft::RawNode::HasReady(_eo_receiver.RawNode);
}

auto Node::InitialState(Node _eo_receiver) -> std::tuple<ptr<pb::HardState>, ptr<pb::ConfState>, error> {
  return _eo_receiver.Storage.InitialState();
}

auto Node::LastIndex(Node _eo_receiver) -> func<std::tuple<uint64_t, error>> {
  return _eo_receiver.Storage.LastIndex();
}

auto Node::Propose(Node _eo_receiver, slice<uint8_t> data) -> func<error> {
  return raft::RawNode::Propose(_eo_receiver.RawNode, data);
}

auto Node::ProposeConfChange(Node _eo_receiver, pb::ConfChangeI cc) -> func<error> {
  return raft::RawNode::ProposeConfChange(_eo_receiver.RawNode, cc);
}

auto Node::ReadIndex(Node _eo_receiver, slice<uint8_t> rctx) -> func<> {
  return raft::RawNode::ReadIndex(_eo_receiver.RawNode, rctx);
}

auto Node::Ready(Node _eo_receiver) -> func<raft::Ready> {
  return raft::RawNode::Ready(_eo_receiver.RawNode);
}

auto Node::ReportSnapshot(Node _eo_receiver, uint64_t id, raft::SnapshotStatus status) -> func<> {
  return raft::RawNode::ReportSnapshot(_eo_receiver.RawNode, id, status);
}

auto Node::ReportUnreachable(Node _eo_receiver, uint64_t id) -> func<> {
  return raft::RawNode::ReportUnreachable(_eo_receiver.RawNode, id);
}

auto Node::SetHardState(Node _eo_receiver, ptr<pb::HardState> state) -> func<error> {
  return _eo_receiver.Storage.SetHardState(state);
}

auto Node::Snapshot(Node _eo_receiver) -> func<std::tuple<ptr<pb::Snapshot>, error>> {
  return _eo_receiver.Storage.Snapshot();
}

auto Node::Status(Node _eo_receiver) -> func<raft::Status> {
  return raft::RawNode::Status(_eo_receiver.RawNode);
}

auto Node::Step(Node _eo_receiver, ptr<pb::Message> m) -> func<error> {
  return raft::RawNode::Step(_eo_receiver.RawNode, m);
}

auto Node::Term(Node _eo_receiver, uint64_t i) -> func<std::tuple<uint64_t, error>> {
  return _eo_receiver.Storage.Term(i);
}

auto Node::Tick(Node _eo_receiver) -> func<> {
  return raft::RawNode::Tick(_eo_receiver.RawNode);
}

void Node::TickQuiesced(Node _eo_receiver) {
  return raft::RawNode::TickQuiesced(_eo_receiver.RawNode);
}

auto Node::TransferLeader(Node _eo_receiver, uint64_t transferee) -> func<> {
  return raft::RawNode::TransferLeader(_eo_receiver.RawNode, transferee);
}

auto Node::WithProgress(Node _eo_receiver,
  fn<void(uint64_t, raft::ProgressType, tracker::Progress)> visitor) -> func<> {
  return raft::RawNode::WithProgress(_eo_receiver.RawNode, visitor);
}

auto Node::acceptReady(Node _eo_receiver, raft::Ready rd) -> func<> {
  return raft::RawNode::acceptReady(_eo_receiver.RawNode, rd);
}

auto Node::applyUnstableEntries(Node _eo_receiver) -> bool {
  return raft::RawNode::applyUnstableEntries(_eo_receiver.RawNode);
}

auto Node::readyWithoutAccept(Node _eo_receiver) -> func<raft::Ready> {
  return raft::RawNode::readyWithoutAccept(_eo_receiver.RawNode);
}

// NewInteractionEnv initializes an InteractionEnv. opts may be nil.
auto NewInteractionEnv(ptr<InteractionOpts> opts) -> ptr<InteractionEnv> {
  if (opts == nullptr) {
    opts = New<InteractionOpts>(InteractionOpts{});
  }
  return New<InteractionEnv>(InteractionEnv{
    .Options = opts,
    .Output = New<RedirectLogger>(RedirectLogger{
      .Builder = New<strings::Builder>(strings::Builder{}),
    }),
  });
}

auto InteractionEnv::withIndent(ptr<InteractionEnv> env, fn<func<>()> f) -> func<> {
  auto orig = env->Output->Builder;
  env->Output->Builder = New<strings::Builder>(strings::Builder{});
  co_await f();

  auto scanner = bufio::NewScanner(strings::NewReader(env->Output->Builder->String()));
  while (bufio::Scanner::Scan(scanner)) {
    orig->WriteString("  "s + bufio::Scanner::Text(scanner) + "\n"s);
  }
  env->Output->Builder = orig;
}

// raftConfigStub sets up a raft.Config stub with reasonable testing defaults.
// In particular, no limits are set. It is not a complete config: ID and Storage
// must be set for each node using the stub as a template.
auto raftConfigStub() -> raft::Config {
  return raft::Config{
    .ElectionTick = 3,
    .HeartbeatTick = 1,
    .MaxSizePerMsg = 18446744073709551615u,
    .MaxInflightMsgs = 2147483647,
  };
}

auto defaultEntryFormatter(slice<uint8_t> b) -> std::string {
  return fmt::Sprintf("%q"s, b);
}

} // namespace github_com_conr2d_raft_tests_interaction
