//@L rawnode.go:1
#include "go.etcd.io/raft/v3/package.h"

#include <utility>

namespace go_etcd_io_raft_v3 {

namespace {

// The Ready checks only inspect the scalar values, including protobuf's zero defaults.
struct HardStateValues {
  uint64_t term;
  uint64_t vote;
  uint64_t commit;

  auto operator==(const HardStateValues&) const -> bool = default;
};

auto readHardState(const raft& r) -> HardStateValues {
  return {r.Term, r.Vote, r.raftLog->committed};
}

auto readHardState(const ptr<pb::HardState>& state) -> HardStateValues {
  const auto borrowed = eo::borrow(state);
  return {pb::HardState::GetTerm(borrowed), pb::HardState::GetVote(borrowed), pb::HardState::GetCommit(borrowed)};
}

auto hardStateNeedsSync(HardStateValues state, HardStateValues previous) -> bool {
  return state.vote != previous.vote || state.term != previous.term;
}

} // namespace

//@doc NewRawNode
auto NewRawNode(ptr<Config> config) -> func<std::tuple<ptr<RawNode>, error>> {
  auto r = co_await newRaft(config);
  auto rn = New<RawNode>(RawNode{
    .raft = r,
  });
  rn->asyncStorageWrites = config->AsyncStorageWrites;
  auto ss = New<SoftState>(raft::softState(r));
  rn->prevSoftSt = ss;
  rn->prevHardSt = raft::hardState(r);
  co_return std::tuple<ptr<RawNode>, error>{rn, nullptr};
}

//@doc RawNode.Tick
auto RawNode::Tick(ptr<RawNode> rn) -> func<> {
  co_await rn->raft->tick();
}

//@doc RawNode.TickQuiesced
void RawNode::TickQuiesced(ptr<RawNode> rn) {
  rn->raft->electionElapsed++;
}

//@doc RawNode.Campaign
auto RawNode::Campaign(ptr<RawNode> rn) -> func<error> {
  co_return co_await _eo_package::raft::Step(rn->raft,
    New<pb::Message>(pb::Message{
      .Type = pb::MsgHup,
    }));
}

//@doc RawNode.Propose
auto RawNode::Propose(ptr<RawNode> rn, slice<uint8_t> data) -> func<error> {
  auto _eo_call_0 = pb::MsgProp;
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = data})});
  co_return co_await _eo_package::raft::Step(rn->raft,
    New<pb::Message>(pb::Message{
      .Type = _eo_call_0,
      .From = uint64_t(rn->raft->id),
      .Entries = _eo_list_0,
    }));
}

//@doc RawNode.ProposeConfChange
auto RawNode::ProposeConfChange(ptr<RawNode> rn, pb::ConfChangeI cc) -> func<error> {
  auto [m, err] = confChangeToMsg(cc);
  if (err != nullptr) {
    co_return err;
  }
  co_return co_await _eo_package::raft::Step(rn->raft, m);
}

//@doc RawNode.ApplyConfChange
auto RawNode::ApplyConfChange(ptr<RawNode> rn, pb::ConfChangeI cc) -> func<ptr<pb::ConfState>> {
  co_return co_await _eo_package::raft::applyConfChange(rn->raft, cc.AsV2());
}

//@doc RawNode.Step
auto RawNode::Step(ptr<RawNode> rn, ptr<pb::Message> m) -> func<error> {
  //@L rawnode.go:117
  // The getters use the receiver only for the duration of each call.
  const auto borrowed = eo::borrow(m);
  if (IsLocalMsg(pb::Message::GetType(borrowed)) && !IsLocalMsgTarget(pb::Message::GetFrom(borrowed))) {
    co_return ErrStepLocalMsg;
  }
  auto _eo_call_0 = IsResponseMsg(pb::Message::GetType(borrowed)) && !IsLocalMsgTarget(pb::Message::GetFrom(borrowed));
  if (_eo_call_0) {
    auto _eo_call_1 = pb::Message::GetFrom(borrowed);
    _eo_call_0 = eo::map_get(rn->raft->trk.Progress, _eo_call_1) == nullptr;
  }
  if (_eo_call_0) {
    co_return ErrStepPeerNotFound;
  }
  co_return co_await _eo_package::raft::Step(rn->raft, std::move(m));
}

//@doc RawNode.Ready
auto RawNode::Ready(ptr<RawNode> rn) -> func<_eo_package::Ready> {
  auto rd = co_await RawNode::readyWithoutAccept(rn);
  co_await RawNode::acceptReadyBorrowed(rn, rd);
  co_return rd;
}

//@doc RawNode.readyWithoutAccept
auto RawNode::readyWithoutAccept(ptr<RawNode> rn) -> func<_eo_package::Ready> {
  auto r = rn->raft;

  auto rd = _eo_package::Ready{
    .Entries = raftLog::nextUnstableEnts(r->raftLog),
    .CommittedEntries = co_await raftLog::nextCommittedEnts(r->raftLog, RawNode::applyUnstableEntries(rn)),
    .Messages = r->msgs,
  };
  if (auto softSt = _eo_package::raft::softState(r); !SoftState::equal(ref(softSt), rn->prevSoftSt)) {
    //@L rawnode.go:148
    auto escapingSoftSt = New<SoftState>(softSt);
    rd.SoftState = escapingSoftSt;
  }
  const auto hardState = readHardState(*r);
  const auto previousHardState = readHardState(rn->prevHardSt);
  if (hardState != previousHardState) {
    rd.HardState = _eo_package::raft::hardState(r);
  }
  if (raftLog::hasNextUnstableSnapshot(r->raftLog)) {
    rd.Snapshot = raftLog::nextUnstableSnapshot(r->raftLog);
  }
  if (eo::len(r->readStates) != 0) {
    rd.ReadStates = r->readStates;
  }
  rd.MustSync = eo::len(rd.Entries) != 0 || hardStateNeedsSync(hardState, previousHardState);

  if (rn->asyncStorageWrites) {
    //@L rawnode.go:164
    if (needStorageAppendMsg(r, rd)) {
      auto m = co_await newStorageAppendMsg(r, rd);
      rd.Messages = eo::append(rd.Messages, {m});
    }
    if (needStorageApplyMsg(rd)) {
      auto m = newStorageApplyMsg(r, rd);
      rd.Messages = eo::append(rd.Messages, {m});
    }
  } else {
    //@L rawnode.go:175
    for (auto [_eo_range_key, m] : eo::range(r->msgsAfterAppend)) {
      if (pb::Message::GetTo(eo::borrow(m)) != r->id) {
        rd.Messages = eo::append(rd.Messages, {m});
      }
    }
  }

  co_return rd;
}

//@doc MustSync
auto MustSync(ptr<pb::HardState> st, ptr<pb::HardState> prevst, int64_t entsnum) -> bool {
  //@L rawnode.go:192
  return entsnum != 0 || hardStateNeedsSync(readHardState(st), readHardState(prevst));
}

auto needStorageAppendMsg(ptr<raft> r, const Ready& rd) -> bool {
  //@L rawnode.go:201
  return eo::len(rd.Entries) > 0 || !IsEmptyHardState(rd.HardState) || !IsEmptySnap(rd.Snapshot) ||
    eo::len(r->msgsAfterAppend) > 0;
}

auto needStorageAppendRespMsg(ptr<raft> r, const Ready& rd) -> bool {
  //@L rawnode.go:211
  return raftLog::hasNextOrInProgressUnstableEnts(r->raftLog) || !IsEmptySnap(rd.Snapshot);
}

//@doc newStorageAppendMsg
auto newStorageAppendMsg(ptr<raft> r, const Ready& rd) -> func<ptr<pb::Message>> {
  auto m = New<pb::Message>(pb::Message{
    .Type = pb::MsgStorageAppend,
    .To = uint64_t(LocalAppendThread),
    .From = uint64_t(r->id),
    .Entries = rd.Entries,
  });
  if (!IsEmptyHardState(rd.HardState)) {
    //@L rawnode.go:231
    m->Term = uint64_t(pb::HardState::GetTerm(eo::borrow(rd.HardState)));
    m->Vote = uint64_t(pb::HardState::GetVote(eo::borrow(rd.HardState)));
    m->Commit = uint64_t(pb::HardState::GetCommit(eo::borrow(rd.HardState)));
  }
  if (!IsEmptySnap(rd.Snapshot)) {
    m->Snapshot = rd.Snapshot;
  }
  //@L rawnode.go:245
  m->Responses = r->msgsAfterAppend;
  if (needStorageAppendRespMsg(r, rd)) {
    auto resp = co_await newStorageAppendRespMsg(r, rd);
    auto _eo_call_0 = pb::Message::GetResponses(m);
    m->Responses = eo::append(_eo_call_0, {resp});
  }
  co_return m;
}

//@doc newStorageAppendRespMsg
auto newStorageAppendRespMsg(ptr<raft> r, const Ready& rd) -> func<ptr<pb::Message>> {
  auto m = New<pb::Message>(pb::Message{
    .Type = pb::MsgStorageAppendResp,
    .To = uint64_t(r->id),
    .From = uint64_t(LocalAppendThread),
    //@L rawnode.go:271
    .Term = uint64_t(r->Term),
  });
  if (raftLog::hasNextOrInProgressUnstableEnts(r->raftLog)) {
    //@L rawnode.go:275
    auto last = co_await raftLog::lastEntryID(r->raftLog);
    m->Index = uint64_t(last.index);
    m->LogTerm = uint64_t(last.term);
  }
  if (!IsEmptySnap(rd.Snapshot)) {
    m->Snapshot = rd.Snapshot;
  }
  co_return m;
}

//@doc needStorageApplyMsg
auto needStorageApplyMsg(const Ready& rd) -> bool {
  return eo::len(rd.CommittedEntries) > 0;
}

auto needStorageApplyRespMsg(const Ready& rd) -> bool {
  return needStorageApplyMsg(rd);
}

//@doc newStorageApplyMsg
auto newStorageApplyMsg(ptr<raft> r, const Ready& rd) -> ptr<pb::Message> {
  auto ents = rd.CommittedEntries;
  auto _eo_call_0 = pb::MsgStorageApply;
  auto _eo_call_1 = newStorageApplyRespMsg(r, ents);
  return New<pb::Message>(pb::Message{
    .Type = _eo_call_0,
    .To = uint64_t(LocalApplyThread),
    .From = uint64_t(r->id),
    .Term = uint64_t(uint64_t{0}), // committed entries don't apply under a specific term
    .Entries = ents,
    .Responses = slice<ptr<pb::Message>>::of({_eo_call_1}),
  });
}

//@doc newStorageApplyRespMsg
auto newStorageApplyRespMsg(ptr<raft> r, slice<ptr<pb::Entry>> ents) -> ptr<pb::Message> {
  return New<pb::Message>(pb::Message{
    .Type = pb::MsgStorageApplyResp,
    .To = uint64_t(r->id),
    .From = uint64_t(LocalApplyThread),
    .Term = uint64_t(uint64_t{0}), // committed entries don't apply under a specific term
    .Entries = ents,
  });
}

//@doc RawNode.acceptReady
auto RawNode::acceptReady(ptr<RawNode> rn, _eo_package::Ready rd) -> func<> {
  co_await acceptReadyBorrowed(std::move(rn), rd);
}

auto RawNode::acceptReadyBorrowed(ptr<RawNode> rn, const _eo_package::Ready& rd) -> func<> {
  if (rd.SoftState != nullptr) {
    rn->prevSoftSt = rd.SoftState;
  }
  if (!IsEmptyHardState(rd.HardState)) {
    rn->prevHardSt = rd.HardState;
  }
  if (eo::len(rd.ReadStates) != 0) {
    rn->raft->readStates = nullptr;
  }
  if (!rn->asyncStorageWrites) {
    if (eo::len(rn->stepsOnAdvance) != 0) {
      rn->raft->logger.Panicf("two accepted Ready structs without call to Advance"s, nullptr);
    }
    for (auto [_eo_range_key, m] : eo::range(rn->raft->msgsAfterAppend)) {
      if (pb::Message::GetTo(eo::borrow(m)) == rn->raft->id) {
        rn->stepsOnAdvance = eo::append(rn->stepsOnAdvance, {m});
      }
    }
    if (needStorageAppendRespMsg(rn->raft, rd)) {
      auto m = co_await newStorageAppendRespMsg(rn->raft, rd);
      rn->stepsOnAdvance = eo::append(rn->stepsOnAdvance, {m});
    }
    if (needStorageApplyRespMsg(rd)) {
      auto m = newStorageApplyRespMsg(rn->raft, rd.CommittedEntries);
      rn->stepsOnAdvance = eo::append(rn->stepsOnAdvance, {m});
    }
  }
  rn->raft->msgs = nullptr;
  rn->raft->msgsAfterAppend = nullptr;
  raftLog::acceptUnstable(rn->raft->raftLog);
  if (eo::len(rd.CommittedEntries) > 0) {
    const auto& ents = rd.CommittedEntries;
    auto index = pb::Entry::GetIndex(eo::borrow(eo::at(ents, eo::len(ents) - 1)));
    auto _eo_call_0 = entsSize(ents);
    auto _eo_call_1 = RawNode::applyUnstableEntries(rn);
    raftLog::acceptApplying(rn->raft->raftLog, index, _eo_call_0, _eo_call_1);
  }

  traceReady(rn->raft);
}

//@doc RawNode.applyUnstableEntries
auto RawNode::applyUnstableEntries(ptr<RawNode> rn) -> bool {
  return !rn->asyncStorageWrites;
}

//@doc RawNode.HasReady
auto RawNode::HasReady(ptr<RawNode> rn) -> bool {
  const auto r = eo::borrow(rn->raft);
  if (auto softSt = _eo_package::raft::softState(r); !SoftState::equal(ref(softSt), eo::borrow(rn->prevSoftSt))) {
    return true;
  }
  if (const auto hardState = readHardState(*r);
    hardState != readHardState(emptyState) && hardState != readHardState(rn->prevHardSt)) {
    return true;
  }
  const auto log = eo::borrow(r->raftLog);
  if (raftLog::hasNextUnstableSnapshot(log)) {
    return true;
  }
  if (eo::len(r->msgs) > 0 || eo::len(r->msgsAfterAppend) > 0) {
    return true;
  }
  if (raftLog::hasNextUnstableEnts(log) ||
    raftLog::hasNextCommittedEnts(log, RawNode::applyUnstableEntries(eo::borrow(rn)))) {
    return true;
  }
  if (eo::len(r->readStates) != 0) {
    return true;
  }
  return false;
}

//@doc RawNode.Advance
auto RawNode::Advance(ptr<RawNode> rn, const _eo_package::Ready&) -> func<> {
  if (rn->asyncStorageWrites) {
    rn->raft->logger.Panicf("Advance must not be called when using AsyncStorageWrites"s, nullptr);
  }
  for (auto [i, m] : eo::range(rn->stepsOnAdvance)) {
    static_cast<void>(co_await _eo_package::raft::Step(rn->raft, m));
    eo::at(rn->stepsOnAdvance, i) = nullptr;
  }
  rn->stepsOnAdvance = eo::subslice(rn->stepsOnAdvance, 0, 0);
}

// Keep the Go method-set signature. The unused Ready never enters the coroutine frame.
auto RawNode::advanceMethod(ptr<RawNode> rn, _eo_package::Ready rd) -> func<> {
  return Advance(std::move(rn), rd);
}

//@doc RawNode.Status
auto RawNode::Status(ptr<RawNode> rn) -> func<_eo_package::Status> {
  auto status = co_await getStatus(rn->raft);
  co_return status;
}

//@doc RawNode.BasicStatus
auto RawNode::BasicStatus(ptr<RawNode> rn) -> _eo_package::BasicStatus {
  return getBasicStatus(rn->raft);
}

//@doc RawNode.WithProgress
auto RawNode::WithProgress(ptr<RawNode> rn, fn<void(uint64_t, ProgressType, tracker::Progress)> visitor) -> func<> {
  co_await tracker::ProgressTracker::Visit(ptr(rn->raft, &rn->raft->trk),
    [=](uint64_t id, ptr<tracker::Progress> pr) mutable {
      auto typ = ProgressTypePeer;
      if (pr->IsLearner) {
        typ = ProgressTypeLearner;
      }
      auto p = *pr;
      p.Inflights = nullptr;
      visitor(id, typ, p);
    });
}

//@doc RawNode.ReportUnreachable
auto RawNode::ReportUnreachable(ptr<RawNode> rn, uint64_t id) -> func<> {
  static_cast<void>(co_await _eo_package::raft::Step(rn->raft,
    New<pb::Message>(pb::Message{.Type = pb::MsgUnreachable, .From = uint64_t(id)})));
}

//@doc RawNode.ReportSnapshot
auto RawNode::ReportSnapshot(ptr<RawNode> rn, uint64_t id, SnapshotStatus status) -> func<> {
  auto rej = status == SnapshotFailure;

  static_cast<void>(co_await _eo_package::raft::Step(rn->raft,
    New<pb::Message>(pb::Message{.Type = pb::MsgSnapStatus,
      .From = uint64_t(id),
      .Reject = bool(rej)})));
}

//@doc RawNode.TransferLeader
auto RawNode::TransferLeader(ptr<RawNode> rn, uint64_t transferee) -> func<> {
  static_cast<void>(co_await _eo_package::raft::Step(rn->raft,
    New<pb::Message>(
      pb::Message{.Type = pb::MsgTransferLeader, .From = uint64_t(transferee)})));
}

//@doc RawNode.ForgetLeader
auto RawNode::ForgetLeader(ptr<RawNode> rn) -> func<error> {
  co_return co_await _eo_package::raft::Step(rn->raft,
    New<pb::Message>(pb::Message{.Type = pb::MsgForgetLeader}));
}

//@doc RawNode.ReadIndex
auto RawNode::ReadIndex(ptr<RawNode> rn, slice<uint8_t> rctx) -> func<> {
  auto _eo_call_0 = pb::MsgReadIndex;
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = rctx})});
  static_cast<void>(co_await _eo_package::raft::Step(rn->raft,
    New<pb::Message>(pb::Message{.Type = _eo_call_0, .Entries = _eo_list_0})));
}

} // namespace go_etcd_io_raft_v3
