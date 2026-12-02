//@L node.go:1
#include "go.etcd.io/raft/v3/package.h"

namespace go_etcd_io_raft_v3 {

auto SoftState::equal(ptr<SoftState> a, ptr<SoftState> b) -> bool {
  return a->Lead == b->Lead && a->RaftState == b->RaftState;
}

auto Ready::GetCommit(Ready _eo_receiver) -> uint64_t {
  return pb::HardState::GetCommit(_eo_receiver.HardState);
}

auto Ready::GetTerm(Ready _eo_receiver) -> uint64_t {
  return pb::HardState::GetTerm(_eo_receiver.HardState);
}

auto Ready::GetVote(Ready _eo_receiver) -> uint64_t {
  return pb::HardState::GetVote(_eo_receiver.HardState);
}

void Ready::ProtoMessage(Ready _eo_receiver) {
  return pb::HardState::ProtoMessage(_eo_receiver.HardState);
}

auto Ready::ProtoReflect(Ready _eo_receiver) -> ::google_golang_org_protobuf_reflect_protoreflect::Message {
  return pb::HardState::ProtoReflect(_eo_receiver.HardState);
}

void Ready::Reset(Ready _eo_receiver) {
  return pb::HardState::Reset(_eo_receiver.HardState);
}

auto Ready::equal(Ready _eo_receiver, ptr<_eo_package::SoftState> b) -> bool {
  return _eo_package::SoftState::equal(_eo_receiver.SoftState, b);
}

auto isHardStateEqual(ptr<pb::HardState> a, ptr<pb::HardState> b) -> bool {
  auto _eo_call_0 = pb::HardState::GetTerm(a);
  auto _eo_call_1 = pb::HardState::GetTerm(b);
  auto _eo_call_2 = _eo_call_0 == _eo_call_1;
  if (_eo_call_2) {
    auto _eo_call_3 = pb::HardState::GetVote(a);
    auto _eo_call_4 = pb::HardState::GetVote(b);
    _eo_call_2 = _eo_call_3 == _eo_call_4;
  }
  auto _eo_call_5 = _eo_call_2;
  if (_eo_call_5) {
    auto _eo_call_6 = pb::HardState::GetCommit(a);
    auto _eo_call_7 = pb::HardState::GetCommit(b);
    _eo_call_5 = _eo_call_6 == _eo_call_7;
  }
  return _eo_call_5;
}

//@doc IsEmptyHardState
auto IsEmptyHardState(ptr<pb::HardState> st) -> bool {
  return st == nullptr || isHardStateEqual(st, emptyState);
}

//@doc IsEmptySnap
auto IsEmptySnap(ptr<pb::Snapshot> sp) -> bool {
  return pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(sp)) == 0;
}

auto confChangeToMsg(pb::ConfChangeI c) -> std::tuple<ptr<pb::Message>, error> {
  auto [typ, data, err] = pb::MarshalConfChange(c);
  if (err != nullptr) {
    return {nullptr, err};
  }
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_call_1 = pb::EntryType::Enum(typ);
  return {New<pb::Message>(pb::Message{.Type = _eo_call_0,
            .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Type = _eo_call_1, .Data = data})})}),
    nullptr};
}

} // namespace go_etcd_io_raft_v3
