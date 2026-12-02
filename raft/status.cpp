//@L status.go:1
#include "go.etcd.io/raft/v3/package.h"

namespace go_etcd_io_raft_v3 {

auto BasicStatus::GetCommit(BasicStatus _eo_receiver) -> uint64_t {
  return pb::HardState::GetCommit(_eo_receiver.HardState);
}

auto BasicStatus::GetTerm(BasicStatus _eo_receiver) -> uint64_t {
  return pb::HardState::GetTerm(_eo_receiver.HardState);
}

auto BasicStatus::GetVote(BasicStatus _eo_receiver) -> uint64_t {
  return pb::HardState::GetVote(_eo_receiver.HardState);
}

void BasicStatus::ProtoMessage(BasicStatus _eo_receiver) {
  return pb::HardState::ProtoMessage(_eo_receiver.HardState);
}

auto BasicStatus::ProtoReflect(BasicStatus _eo_receiver) -> ::google_golang_org_protobuf_reflect_protoreflect::Message {
  return pb::HardState::ProtoReflect(_eo_receiver.HardState);
}

void BasicStatus::Reset(BasicStatus _eo_receiver) {
  return pb::HardState::Reset(_eo_receiver.HardState);
}

auto BasicStatus::equal(ptr<BasicStatus> _eo_receiver, ptr<_eo_package::SoftState> b) -> bool {
  return SoftState::equal(ptr(_eo_receiver, &_eo_receiver->SoftState), b);
}

auto Status::GetCommit(Status _eo_receiver) -> uint64_t {
  return pb::HardState::GetCommit(_eo_receiver.BasicStatus.HardState);
}

auto Status::GetTerm(Status _eo_receiver) -> uint64_t {
  return pb::HardState::GetTerm(_eo_receiver.BasicStatus.HardState);
}

auto Status::GetVote(Status _eo_receiver) -> uint64_t {
  return pb::HardState::GetVote(_eo_receiver.BasicStatus.HardState);
}

void Status::ProtoMessage(Status _eo_receiver) {
  return pb::HardState::ProtoMessage(_eo_receiver.BasicStatus.HardState);
}

auto Status::ProtoReflect(Status _eo_receiver) -> ::google_golang_org_protobuf_reflect_protoreflect::Message {
  return pb::HardState::ProtoReflect(_eo_receiver.BasicStatus.HardState);
}

void Status::Reset(Status _eo_receiver) {
  return pb::HardState::Reset(_eo_receiver.BasicStatus.HardState);
}

auto Status::equal(ptr<Status> _eo_receiver, ptr<SoftState> b) -> bool {
  return SoftState::equal(ptr(_eo_receiver, &_eo_receiver->BasicStatus.SoftState), b);
}

auto getProgressCopy(ptr<raft> r) -> func<map<uint64_t, tracker::Progress>> {
  auto m = eo::make_map<uint64_t, tracker::Progress>();
  co_await tracker::ProgressTracker::Visit(ptr(r, &r->trk), [=, &m](uint64_t id, ptr<tracker::Progress> pr) mutable {
    auto p = *pr;
    p.Inflights = tracker::Inflights::Clone(pr->Inflights);
    pr = nullptr;

    eo::map_entry(m, id) = p;
  });
  co_return m;
}

auto getBasicStatus(ptr<raft> r) -> BasicStatus {
  auto s = BasicStatus{
    .ID = r->id,
    .LeadTransferee = r->leadTransferee,
  };
  s.HardState = raft::hardState(r);
  s.SoftState = raft::softState(r);
  s.Applied = r->raftLog->applied;
  return s;
}

//@doc getStatus
auto getStatus(ptr<raft> r) -> func<Status> {
  Status s{};
  s.BasicStatus = getBasicStatus(r);
  if (s.BasicStatus.SoftState.RaftState == StateLeader) {
    s.Progress = co_await getProgressCopy(r);
  }
  s.Config = tracker::Config::Clone(ptr(r, &r->trk.Config));
  co_return s;
}

//@doc Status.MarshalJSON
auto Status::MarshalJSON(Status s) -> std::tuple<slice<uint8_t>, error> {
  auto _eo_call_0 = Status::GetTerm(s);
  auto _eo_call_1 = Status::GetVote(s);
  auto _eo_call_2 = Status::GetCommit(s);
  auto j = fmt::Sprintf(
    R"({"id":"%x","term":%d,"vote":"%x","commit":%d,"lead":"%x","raftState":%q,"applied":%d,"progress":{)"s,
    s.BasicStatus.ID,
    _eo_call_0,
    _eo_call_1,
    _eo_call_2,
    s.BasicStatus.SoftState.Lead,
    s.BasicStatus.SoftState.RaftState,
    s.BasicStatus.Applied);

  if (eo::len(s.Progress) == 0) {
    j += "},"s;
  } else {
    for (auto [k, v] : eo::range(s.Progress)) {
      auto subj = fmt::Sprintf(R"("%x":{"match":%d,"next":%d,"state":%q},)"s, k, v.Match, v.Next, v.State);
      j += subj;
    }
    //@L status.go:91
    j = eo::substr(j, 0, eo::len(j) - 1) + "},"s;
  }

  j += fmt::Sprintf(R"("leadtransferee":"%x"})"s, s.BasicStatus.LeadTransferee);
  return {eo::bytes_from_string(j), nullptr};
}

auto Status::String(Status s) -> std::string {
  auto [b, err] = Status::MarshalJSON(s);
  if (err != nullptr) {
    getLogger().Panicf("unexpected error: %v"s, slice<any>::of({err}));
  }
  return eo::string_from_bytes(b);
}

} // namespace go_etcd_io_raft_v3
