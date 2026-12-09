// Copyright 2015 The etcd Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
#include "go.etcd.io/raft/v3/package.h"

#include <array>
#include <utility>

namespace go_etcd_io_raft_v3 {

namespace {

// The protobuf fields keep separate addresses and share the allocation for their values.
template<std::size_t N>
auto boxFields(const std::array<uint64_t, N>& values) -> std::array<ptr<uint64_t>, N> {
  static_assert(N > 0);
  auto storage = New<std::array<uint64_t, N>>(values);
  auto* fields = storage->data();
  std::array<ptr<uint64_t>, N> result;
  for (std::size_t i = 0; i + 1 < N; ++i) {
    result[i] = ptr{storage, fields + i};
  }
  result.back() = ptr{std::move(storage), fields + N - 1};
  return result;
}

} // namespace

auto lockedRand::Intn(ptr<lockedRand> r, int64_t n) -> int64_t {
  r->mu.BlockingLock();
  auto v = std::get<0>(rand::Int(rand::Reader, big::NewInt(int64_t(n))));
  r->mu.Unlock();
  return int64_t(big::Int::Int64(v));
}

auto StateType::String(StateType st) -> std::string {
  return eo::at(stmap, uint64_t(st));
}

auto Config::validate(ptr<Config> c) -> error {
  if (c->ID == None) {
    return errors::New("cannot use none as id"s);
  }
  if (IsLocalMsgTarget(c->ID)) {
    return errors::New("cannot use local target as id"s);
  }

  if (c->HeartbeatTick <= 0) {
    return errors::New("heartbeat tick must be greater than 0"s);
  }

  if (c->ElectionTick <= c->HeartbeatTick) {
    return errors::New("election tick must be greater than heartbeat tick"s);
  }

  if (c->Storage == nullptr) {
    return errors::New("storage cannot be nil"s);
  }

  if (c->MaxUncommittedEntriesSize == 0) {
    c->MaxUncommittedEntriesSize = 18446744073709551615u;
  }

  // default MaxCommittedSizePerReady to MaxSizePerMsg because they were
  // previously the same parameter.
  if (c->MaxCommittedSizePerReady == 0) {
    c->MaxCommittedSizePerReady = c->MaxSizePerMsg;
  }

  if (c->MaxInflightMsgs <= 0) {
    return errors::New("max inflight messages must be greater than 0"s);
  }
  if (c->MaxInflightBytes == 0) {
    c->MaxInflightBytes = 18446744073709551615u;
  } else if (c->MaxInflightBytes < c->MaxSizePerMsg) {
    return errors::New("max inflight bytes must be >= max message size"s);
  }

  if (c->Logger == nullptr) {
    c->Logger = getLogger();
  }

  if (c->ReadOnlyOption == ReadOnlyLeaseBased && !c->CheckQuorum) {
    return errors::New("CheckQuorum must be enabled when ReadOnlyOption is ReadOnlyLeaseBased"s);
  }

  return nullptr;
}

auto newRaft(ptr<Config> c) -> func<ptr<raft>> {
  if (auto err = Config::validate(c); err != nullptr) {
    panic(err.Error());
  }
  auto raftlog = co_await newLogWithSize(c->Storage, c->Logger, entryEncodingSize(c->MaxCommittedSizePerReady));
  auto [hs, cs, err] = c->Storage.InitialState();
  if (err != nullptr) {
    panic(err); // TODO(bdarnell)
  }

  auto _eo_call_0 = tracker::MakeProgressTracker(c->MaxInflightMsgs, c->MaxInflightBytes);
  auto _eo_call_1 = newReadOnly(c->ReadOnlyOption);
  auto r = New<raft>(raft{
    .id = c->ID,
    .raftLog = raftlog,
    .maxMsgSize = entryEncodingSize(c->MaxSizePerMsg),
    .maxUncommittedSize = entryPayloadSize(c->MaxUncommittedEntriesSize),
    .trk = _eo_call_0,
    .isLearner = false,
    .lead = None,
    .disableConfChangeValidation = c->DisableConfChangeValidation,
    .readOnly = _eo_call_1,
    .checkQuorum = c->CheckQuorum,
    .preVote = c->PreVote,
    .heartbeatTimeout = c->HeartbeatTick,
    .electionTimeout = c->ElectionTick,
    .disableProposalForwarding = c->DisableProposalForwarding,
    .stepDownOnRemoval = c->StepDownOnRemoval,
    .logger = c->Logger,
    .traceLogger = c->TraceLogger,
  });

  traceInitState(r);

  auto lastID = co_await raftLog::lastEntryID(r->raftLog);
  tracker::Config cfg{};
  tracker::ProgressMap trk{};
  std::tie(cfg, trk, err) = confchange::Restore(
    confchange::Changer{
      .Tracker = r->trk,
      .LastIndex = lastID.index,
    },
    cs);
  if (err != nullptr) {
    panic(err);
  }
  assertConfStatesEquivalent(r->logger, cs, co_await raft::switchToConfig(r, cfg, trk));

  if (!IsEmptyHardState(hs)) {
    co_await raft::loadState(r, hs);
  }
  if (c->Applied > 0) {
    raftLog::appliedTo(raftlog, c->Applied, entryEncodingSize{0} /* size */);
  }
  co_await raft::becomeFollower(r, r->Term, None);

  slice<std::string> nodesStrs{};
  for (auto [_eo_range_key, n] : eo::range(tracker::ProgressTracker::VoterNodes(ptr(r, &r->trk)))) {
    auto _eo_call_2 = fmt::Sprintf("%x"s, n);
    nodesStrs = eo::append(nodesStrs, {_eo_call_2});
  }

  // TODO(pav-kv): it should be ok to simply print %+v for lastID.
  auto _eo_call_3 = strings::Join(nodesStrs, ","s);
  r->logger.Infof("newRaft %x [peers: [%s], term: %d, commit: %d, applied: %d, lastindex: %d, lastterm: %d]"s,
    slice<any>::of(
      {r->id, _eo_call_3, r->Term, r->raftLog->committed, r->raftLog->applied, lastID.index, lastID.term}));
  co_return r;
}

auto raft::hasLeader(ptr<raft> r) -> bool {
  return r->lead != None;
}

auto raft::softState(ptr<raft> r) -> SoftState {
  return SoftState{.Lead = r->lead, .RaftState = r->state};
}

auto raft::hardState(ptr<raft> r) -> ptr<pb::HardState> {
  auto [term, vote, commit] = boxFields(std::array{r->Term, r->Vote, r->raftLog->committed});
  return New<pb::HardState>(pb::HardState{
    .Term = std::move(term),
    .Vote = std::move(vote),
    .Commit = std::move(commit),
  });
}

// send schedules persisting state to a stable storage and AFTER that
// sending the message (as part of next Ready message processing).
void raft::send(ptr<raft> r, ptr<pb::Message> m) {
  if (pb::Message::GetFrom(m) == None) {
    m->From = New<uint64_t>(r->id);
  }
  if (pb::Message::GetType(m) == pb::MsgVote || pb::Message::GetType(m) == pb::MsgVoteResp ||
    pb::Message::GetType(m) == pb::MsgPreVote || pb::Message::GetType(m) == pb::MsgPreVoteResp) {
    if (pb::Message::GetTerm(m) == 0) {
      // All {pre-,}campaign messages need to have the term set when
      // sending.
      // - MsgVote: m.Term is the term the node is campaigning for,
      //   non-zero as we increment the term when campaigning.
      // - MsgVoteResp: m.Term is the new r.Term if the MsgVote was
      //   granted, non-zero for the same reason MsgVote is
      // - MsgPreVote: m.Term is the term the node will campaign,
      //   non-zero as we use m.Term to indicate the next term we'll be
      //   campaigning for
      // - MsgPreVoteResp: m.Term is the term received in the original
      //   MsgPreVote if the pre-vote was granted, non-zero for the
      //   same reasons MsgPreVote is
      auto _eo_call_0 = pb::Message::GetType(m);
      r->logger.Panicf("term should be set when sending %s"s, slice<any>::of({_eo_call_0}));
    }
  } else {
    if (pb::Message::GetTerm(m) != 0) {
      auto _eo_call_1 = pb::Message::GetType(m);
      auto _eo_call_2 = pb::Message::GetTerm(m);
      r->logger.Panicf("term should not be set when sending %s (was %d)"s, slice<any>::of({_eo_call_1, _eo_call_2}));
    }
    // do not attach term to MsgProp, MsgReadIndex
    // proposals are a way to forward to the leader and
    // should be treated as local message.
    // MsgReadIndex is also forwarded to leader.
    if (pb::Message::GetType(m) != pb::MsgProp && pb::Message::GetType(m) != pb::MsgReadIndex) {
      m->Term = New<uint64_t>(r->Term);
    }
  }
  if (pb::Message::GetType(m) == pb::MsgAppResp || pb::Message::GetType(m) == pb::MsgVoteResp ||
    pb::Message::GetType(m) == pb::MsgPreVoteResp) {
    // If async storage writes are enabled, messages added to the msgs slice
    // are allowed to be sent out before unstable state (e.g. log entry
    // writes and election votes) have been durably synced to the local
    // disk.
    //
    // For most message types, this is not an issue. However, response
    // messages that relate to "voting" on either leader election or log
    // appends require durability before they can be sent. It would be
    // incorrect to publish a vote in an election before that vote has been
    // synced to stable storage locally. Similarly, it would be incorrect to
    // acknowledge a log append to the leader before that entry has been
    // synced to stable storage locally.
    //
    // Per the Raft thesis, section 3.8 Persisted state and server restarts:
    //
    // > Raft servers must persist enough information to stable storage to
    // > survive server restarts safely. In particular, each server persists
    // > its current term and vote; this is necessary to prevent the server
    // > from voting twice in the same term or replacing log entries from a
    // > newer leader with those from a deposed leader. Each server also
    // > persists new log entries before they are counted towards the entries’
    // > commitment; this prevents committed entries from being lost or
    // > “uncommitted” when servers restart
    //
    // To enforce this durability requirement, these response messages are
    // queued to be sent out as soon as the current collection of unstable
    // state (the state that the response message was predicated upon) has
    // been durably persisted. This unstable state may have already been
    // passed to a Ready struct whose persistence is in progress or may be
    // waiting for the next Ready struct to begin being written to Storage.
    // These messages must wait for all of this state to be durable before
    // being published.
    //
    // Rejected responses (m.Reject == true) present an interesting case
    // where the durability requirement is less unambiguous. A rejection may
    // be predicated upon unstable state. For instance, a node may reject a
    // vote for one peer because it has already begun syncing its vote for
    // another peer. Or it may reject a vote from one peer because it has
    // unstable log entries that indicate that the peer is behind on its
    // log. In these cases, it is likely safe to send out the rejection
    // response immediately without compromising safety in the presence of a
    // server restart. However, because these rejections are rare and
    // because the safety of such behavior has not been formally verified,
    // we err on the side of safety and omit a `&& !m.Reject` condition
    // above.
    r->msgsAfterAppend = eo::append(r->msgsAfterAppend, {m});
    traceSendMessage(r, m);
  } else {
    if (pb::Message::GetTo(m) == r->id) {
      auto _eo_call_3 = pb::Message::GetType(m);
      r->logger.Panicf("message should not be self-addressed when sending %s"s, slice<any>::of({_eo_call_3}));
    }
    r->msgs = eo::append(r->msgs, {m});
    traceSendMessage(r, m);
  }
}

// sendAppend sends an append RPC with new entries (if any) and the
// current commit index to the given peer.
auto raft::sendAppend(ptr<raft> r, uint64_t to) -> func<> {
  co_await raft::maybeSendAppend(r, to, true);
}

// maybeSendAppend sends an append RPC with new entries to the given peer,
// if necessary. Returns true if a message was sent. The sendIfEmpty
// argument controls whether messages with no entries will be sent
// ("empty" messages are useful to convey updated Commit indexes, but
// are undesirable when we're sending multiple messages in a batch).
//
// TODO(pav-kv): make invocation of maybeSendAppend stateless. The Progress
// struct contains all the state necessary for deciding whether to send a
// message.
auto raft::maybeSendAppend(ptr<raft> r, uint64_t to, bool sendIfEmpty) -> func<bool> {
  auto pr = eo::map_get(r->trk.Progress, to);
  if (tracker::Progress::IsPaused(eo::borrow(pr))) {
    co_return false;
  }

  auto prevIndex = pr->Next - 1;
  auto [prevTerm, err] = co_await _eo_package::raftLog::term(r->raftLog, prevIndex);
  if (err != nullptr) {
    // The log probably got truncated at >= pr.Next, so we can't catch up the
    // follower log anymore. Send a snapshot instead.
    co_return co_await raft::maybeSendSnapshot(r, to, pr);
  }

  slice<ptr<pb::Entry>> ents{};
  // In a throttled StateReplicate only send empty MsgApp, to ensure progress.
  // Otherwise, if we had a full Inflights and all inflight messages were in
  // fact dropped, replication to that follower would stall. Instead, an empty
  // MsgApp will eventually reach the follower (heartbeats responses prompt the
  // leader to send an append), allowing it to be acked or rejected, both of
  // which will clear out Inflights.
  if (pr->State != tracker::StateReplicate || !tracker::Inflights::Full(eo::borrow(pr->Inflights))) {
    std::tie(ents, err) = co_await _eo_package::raftLog::entries(r->raftLog, pr->Next, r->maxMsgSize);
  }
  if (eo::len(ents) == 0 && !sendIfEmpty) {
    co_return false;
  }
  // TODO(pav-kv): move this check up to where err is returned.
  if (err != nullptr) { // send a snapshot if we failed to get the entries
    co_return co_await raft::maybeSendSnapshot(r, to, pr);
  }

  // Send the actual MsgApp otherwise, and update the progress accordingly.
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgApp);
  auto [target, logTerm, index, commit] = boxFields(std::array{to, prevTerm, prevIndex, r->raftLog->committed});
  raft::send(r,
    New<pb::Message>(pb::Message{
      .Type = std::move(_eo_call_0),
      .To = std::move(target),
      .LogTerm = std::move(logTerm),
      .Index = std::move(index),
      .Entries = ents,
      .Commit = std::move(commit),
    }));
  auto _eo_call_1 = payloadsSize(ents);
  tracker::Progress::SentEntries(pr, eo::len(ents), uint64_t(_eo_call_1));
  tracker::Progress::SentCommit(pr, r->raftLog->committed);
  co_return true;
}

// maybeSendSnapshot fetches a snapshot from Storage, and sends it to the given
// node. Returns true iff the snapshot message has been emitted successfully.
auto raft::maybeSendSnapshot(ptr<raft> r, uint64_t to, ptr<tracker::Progress> pr) -> func<bool> {
  if (!pr->RecentActive) {
    r->logger.Debugf("ignore sending snapshot to %x since it is not recently active"s, slice<any>::of({to}));
    co_return false;
  }

  auto [snapshot, err] = co_await _eo_package::raftLog::snapshot(r->raftLog);
  if (err != nullptr) {
    if (err == ErrSnapshotTemporarilyUnavailable) {
      r->logger.Debugf("%x failed to send snapshot to %x because snapshot is temporarily unavailable"s,
        slice<any>::of({r->id, to}));
      co_return false;
    }
    panic(err); // TODO(bdarnell)
  }
  if (IsEmptySnap(snapshot)) {
    panic("need non-empty snapshot"s);
  }
  auto sindex = pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(snapshot));
  auto sterm = pb::SnapshotMetadata::GetTerm(pb::Snapshot::GetMetadata(snapshot));
  auto _eo_call_0 = co_await _eo_package::raftLog::firstIndex(r->raftLog);
  r->logger.Debugf("%x [firstindex: %d, commit: %d] sent snapshot[index: %d, term: %d] to %x [%s]"s,
    slice<any>::of({r->id, _eo_call_0, r->raftLog->committed, sindex, sterm, to, pr}));
  tracker::Progress::BecomeSnapshot(pr, sindex);
  r->logger.Debugf("%x paused sending replication messages to %x [%s]"s, slice<any>::of({r->id, to, pr}));

  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgSnap);
  raft::send(r, New<pb::Message>(pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(to), .Snapshot = snapshot}));
  co_return true;
}

// sendHeartbeat sends a heartbeat RPC to the given peer.
void raft::sendHeartbeat(ptr<raft> r, uint64_t to, slice<uint8_t> ctx) {
  auto pr = eo::map_get(r->trk.Progress, to);
  // Attach the commit as min(to.matched, r.committed).
  // When the leader sends out heartbeat message,
  // the receiver(follower) might not be matched with the leader
  // or it might not have all the committed entries.
  // The leader MUST NOT forward the follower's commit to
  // an unmatched index.
  auto commit = eo::min(pr->Match, r->raftLog->committed);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHeartbeat);
  raft::send(r,
    New<pb::Message>(pb::Message{
      .Type = _eo_call_0,
      .To = New<uint64_t>(to),
      .Commit = New<uint64_t>(commit),
      .Context = ctx,
    }));
  tracker::Progress::SentCommit(pr, commit);
}

// bcastAppend sends RPC, with entries to all peers that are not up-to-date
// according to the progress recorded in r.trk.
auto raft::bcastAppend(ptr<raft> r) -> func<> {
  co_await tracker::ProgressTracker::Visit(ptr(r, &r->trk),
    [=](uint64_t id, ptr<tracker::Progress> _eo_arg_1) mutable -> func<> {
      if (id == r->id) {
        co_return;
      }
      co_await raft::sendAppend(r, id);
    });
}

// bcastHeartbeat sends RPC, without entries to all the peers.
auto raft::bcastHeartbeat(ptr<raft> r) -> func<> {
  co_await raft::bcastHeartbeatWithCtx(r, _eo_package::readOnly::heartbeatCtx(r->readOnly));
}

auto raft::bcastHeartbeatWithCtx(ptr<raft> r, slice<uint8_t> ctx) -> func<> {
  co_await tracker::ProgressTracker::Visit(ptr(r, &r->trk), [=](uint64_t id, ptr<tracker::Progress> _eo_arg_1) mutable {
    if (id == r->id) {
      return;
    }
    raft::sendHeartbeat(r, id, ctx);
  });
}

auto raft::appliedTo(ptr<raft> r, uint64_t index, entryEncodingSize size) -> func<> {
  auto oldApplied = r->raftLog->applied;
  auto newApplied = eo::max(index, oldApplied);
  _eo_package::raftLog::appliedTo(r->raftLog, newApplied, size);

  if (r->trk.Config.AutoLeave && newApplied >= r->pendingConfIndex && r->state == StateLeader) {
    // If the current (and most recent, at least for this leader's term)
    // configuration should be auto-left, initiate that now. We use a
    // nil Data which unmarshals into an empty ConfChangeV2 and has the
    // benefit that appendEntry can never refuse it based on its size
    // (which registers as zero).
    auto [m, err] = confChangeToMsg(nullptr);
    if (err != nullptr) {
      panic(err);
    }
    // NB: this proposal can't be dropped due to size, but can be
    // dropped if a leadership transfer is in progress. We'll keep
    // checking this condition on each applied entry, so either the
    // leadership transfer will succeed and the new leader will leave
    // the joint configuration, or the leadership transfer will fail,
    // and we will propose the config change on the next advance.
    if (auto err = co_await raft::Step(r, m); err != nullptr) {
      r->logger.Debugf("not initiating automatic transition out of joint configuration %s: %v"s,
        slice<any>::of({r->trk.Config, err}));
    } else {
      r->logger.Infof("initiating automatic transition out of joint configuration %s"s,
        slice<any>::of({r->trk.Config}));
    }
  }
}

auto raft::appliedSnap(ptr<raft> r, ptr<pb::Snapshot> snap) -> func<> {
  auto index = pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(snap));
  _eo_package::raftLog::stableSnapTo(r->raftLog, index);
  co_await raft::appliedTo(r, index, entryEncodingSize{0} /* size */);
}

// maybeCommit attempts to advance the commit index. Returns true if the commit
// index changed (in which case the caller should call r.bcastAppend). This can
// only be called in StateLeader.
auto raft::maybeCommit(ptr<raft> r) -> func<bool> {
  bool _eo_result_0{};
  eo_defer_scope;
  try {
    auto _eo_defer_arg_0_0 = r;
    eo_defer([=] { traceCommit(_eo_defer_arg_0_0); });

    _eo_result_0 = co_await _eo_package::raftLog::maybeCommit(r->raftLog,
      entryID{.term = r->Term, .index = tracker::ProgressTracker::Committed(ptr(r, &r->trk))});
    eo_defer_run;
    co_return _eo_result_0;
  } catch (...) {
    eo_defer_panic;
  }
  co_return _eo_result_0;
}

auto raft::reset(ptr<raft> r, uint64_t term) -> func<> {
  if (r->Term != term) {
    r->Term = term;
    r->Vote = None;
  }
  r->lead = None;

  r->electionElapsed = 0;
  r->heartbeatElapsed = 0;
  raft::resetRandomizedElectionTimeout(r);

  raft::abortLeaderTransfer(r);

  tracker::ProgressTracker::ResetVotes(ptr(r, &r->trk));
  co_await tracker::ProgressTracker::Visit(ptr(r, &r->trk),
    [=](uint64_t id, ptr<tracker::Progress> pr) mutable -> func<> {
      *pr = tracker::Progress{
        .Match = 0,
        .Next = co_await _eo_package::raftLog::lastIndex(r->raftLog) + 1,
        .Inflights = tracker::NewInflights(r->trk.MaxInflight, r->trk.MaxInflightBytes),
        .IsLearner = pr->IsLearner,
      };
      if (id == r->id) {
        pr->Match = co_await _eo_package::raftLog::lastIndex(r->raftLog);
      }
    });

  r->pendingConfIndex = 0;
  r->uncommittedSize = entryPayloadSize{0};
  r->readOnly = newReadOnly(r->readOnly->option);
}

auto raft::appendEntry(ptr<raft> r, slice<ptr<pb::Entry>> es) -> func<bool> {
  bool accepted{};
  auto li = co_await _eo_package::raftLog::lastIndex(r->raftLog);
  auto cloned = eo::make_slice<ptr<pb::Entry>>(eo::len(es));
  for (auto i : eo::range(eo::len(es))) {
    // TODO: Consider whether cloning/copying is necessary at all, and aim to eliminate it if possible.
    auto entry = proto::CloneOf(eo::at(es, i));
    auto [term, index] = boxFields(std::array{r->Term, li + 1 + uint64_t(i)});
    entry->Term = std::move(term);
    entry->Index = std::move(index);
    eo::at(cloned, i) = std::move(entry);
  }
  // Track the size of this uncommitted proposal.
  if (!raft::increaseUncommittedSize(r, cloned)) {
    r->logger.Warningf("%x appending new entries to log would exceed uncommitted entry size limit; dropping proposal"s,
      slice<any>::of({r->id}));
    // Drop the proposal.
    co_return false;
  }

  traceReplicate(r, cloned);

  // use latest "last" index after truncate/append
  li = co_await _eo_package::raftLog::append(r->raftLog, cloned);
  // The leader needs to self-ack the entries just appended once they have
  // been durably persisted (since it doesn't send an MsgApp to itself). This
  // response message will be added to msgsAfterAppend and delivered back to
  // this node after these entries have been written to stable storage. When
  // handled, this is roughly equivalent to:
  //
  //  r.trk.Progress[r.id].MaybeUpdate(e.Index)
  //  if r.maybeCommit() {
  //  	r.bcastAppend()
  //  }
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgAppResp);
  auto [target, index] = boxFields(std::array{r->id, li});
  raft::send(r, New<pb::Message>(pb::Message{.Type = std::move(_eo_call_1),
    .To = std::move(target), .Index = std::move(index)}));
  co_return true;
}

// tickElection is run by followers and candidates after r.electionTimeout.
auto raft::tickElection(ptr<raft> r) -> func<> {
  r->electionElapsed++;

  if (raft::promotable(r) && raft::pastElectionTimeout(r)) {
    r->electionElapsed = 0;
    {
      auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
      auto err =
        co_await raft::Step(r, New<pb::Message>(pb::Message{.Type = _eo_call_0, .From = New<uint64_t>(r->id)}));
      if (err != nullptr) {
        r->logger.Debugf("error occurred during election: %v"s, slice<any>::of({err}));
      }
    }
  }
}

// tickHeartbeat is run by leaders to send a MsgBeat after r.heartbeatTimeout.
auto raft::tickHeartbeat(ptr<raft> r) -> func<> {
  r->heartbeatElapsed++;
  r->electionElapsed++;

  if (r->electionElapsed >= r->electionTimeout) {
    r->electionElapsed = 0;
    if (r->checkQuorum) {
      {
        auto _eo_call_0 = pb::MessageType::Enum(pb::MsgCheckQuorum);
        auto err =
          co_await raft::Step(r, New<pb::Message>(pb::Message{.Type = _eo_call_0, .From = New<uint64_t>(r->id)}));
        if (err != nullptr) {
          r->logger.Debugf("error occurred during checking sending heartbeat: %v"s, slice<any>::of({err}));
        }
      }
    }
    // If current leader cannot transfer leadership in electionTimeout, it becomes leader again.
    if (r->state == StateLeader && r->leadTransferee != None) {
      raft::abortLeaderTransfer(r);
    }
  }

  if (r->state != StateLeader) {
    co_return;
  }

  if (r->heartbeatElapsed >= r->heartbeatTimeout) {
    r->heartbeatElapsed = 0;
    {
      auto _eo_call_1 = pb::MessageType::Enum(pb::MsgBeat);
      auto err =
        co_await raft::Step(r, New<pb::Message>(pb::Message{.Type = _eo_call_1, .From = New<uint64_t>(r->id)}));
      if (err != nullptr) {
        r->logger.Debugf("error occurred during checking sending heartbeat: %v"s, slice<any>::of({err}));
      }
    }
  }
}

auto raft::becomeFollower(ptr<raft> r, uint64_t term, uint64_t lead) -> func<> {
  r->step = stepFollower;
  co_await raft::reset(r, term);
  r->tick = [_eo_receiver = r]() { return raft::tickElection(_eo_receiver); };
  r->lead = lead;
  r->state = StateFollower;
  r->logger.Infof("%x became follower at term %d"s, slice<any>::of({r->id, r->Term}));

  traceBecomeFollower(r);
}

auto raft::becomeCandidate(ptr<raft> r) -> func<> {
  // TODO(xiangli) remove the panic when the raft implementation is stable
  if (r->state == StateLeader) {
    panic("invalid transition [leader -> candidate]"s);
  }
  r->step = stepCandidate;
  co_await raft::reset(r, r->Term + 1);
  r->tick = [_eo_receiver = r]() { return raft::tickElection(_eo_receiver); };
  r->Vote = r->id;
  r->state = StateCandidate;
  r->logger.Infof("%x became candidate at term %d"s, slice<any>::of({r->id, r->Term}));

  traceBecomeCandidate(r);
}

void raft::becomePreCandidate(ptr<raft> r) {
  // TODO(xiangli) remove the panic when the raft implementation is stable
  if (r->state == StateLeader) {
    panic("invalid transition [leader -> pre-candidate]"s);
  }
  // Becoming a pre-candidate changes our step functions and state,
  // but doesn't change anything else. In particular it does not increase
  // r.Term or change r.Vote.
  r->step = stepCandidate;
  tracker::ProgressTracker::ResetVotes(ptr(r, &r->trk));
  r->tick = [_eo_receiver = r]() { return raft::tickElection(_eo_receiver); };
  r->lead = None;
  r->state = StatePreCandidate;
  r->logger.Infof("%x became pre-candidate at term %d"s, slice<any>::of({r->id, r->Term}));
}

auto raft::becomeLeader(ptr<raft> r) -> func<> {
  // TODO(xiangli) remove the panic when the raft implementation is stable
  if (r->state == StateFollower) {
    panic("invalid transition [follower -> leader]"s);
  }
  r->step = stepLeader;
  co_await raft::reset(r, r->Term);
  r->tick = [_eo_receiver = r]() { return raft::tickHeartbeat(_eo_receiver); };
  r->lead = r->id;
  r->state = StateLeader;
  // Followers enter replicate mode when they've been successfully probed
  // (perhaps after having received a snapshot as a result). The leader is
  // trivially in this state. Note that r.reset() has initialized this
  // progress with the last index already.
  auto pr = eo::map_get(r->trk.Progress, r->id);
  tracker::Progress::BecomeReplicate(pr);
  // The leader always has RecentActive == true; MsgCheckQuorum makes sure to
  // preserve this.
  pr->RecentActive = true;

  // Conservatively set the pendingConfIndex to the last index in the
  // log. There may or may not be a pending config change, but it's
  // safe to delay any future proposals until we commit all our
  // pending log entries, and scanning the entire tail of the log
  // could be expensive.
  r->pendingConfIndex = co_await _eo_package::raftLog::lastIndex(r->raftLog);

  traceBecomeLeader(r);
  auto emptyEnt = New<pb::Entry>(pb::Entry{.Data = nullptr});
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({emptyEnt});
  if (!co_await raft::appendEntry(r, _eo_list_0)) {
    // This won't happen because we just called reset() above.
    r->logger.Panic(slice<any>::of({"empty entry was dropped"s}));
  }
  // The payloadSize of an empty entry is 0 (see TestPayloadSizeOfEmptyEntry),
  // so the preceding log append does not count against the uncommitted log
  // quota of the new leader. In other words, after the call to appendEntry,
  // r.uncommittedSize is still 0.
  r->logger.Infof("%x became leader at term %d"s, slice<any>::of({r->id, r->Term}));
}

auto raft::hup(ptr<raft> r, CampaignType t) -> func<> {
  if (r->state == StateLeader) {
    r->logger.Debugf("%x ignoring MsgHup because already leader"s, slice<any>::of({r->id}));
    co_return;
  }

  if (!raft::promotable(r)) {
    r->logger.Warningf("%x is unpromotable and can not campaign"s, slice<any>::of({r->id}));
    co_return;
  }
  if (co_await raft::hasUnappliedConfChanges(r)) {
    r->logger.Warningf("%x cannot campaign at term %d since there are still pending configuration changes to apply"s,
      slice<any>::of({r->id, r->Term}));
    co_return;
  }

  r->logger.Infof("%x is starting a new election at term %d"s, slice<any>::of({r->id, r->Term}));
  co_await raft::campaign(r, t);
}

auto raft::hasUnappliedConfChanges(ptr<raft> r) -> func<bool> {
  if (r->raftLog->applied >= r->raftLog->committed) { // in fact applied == committed
    co_return false;
  }
  auto found = false;
  // Scan all unapplied committed entries to find a config change. Paginate the
  // scan, to avoid a potentially unlimited memory spike.
  auto lo = r->raftLog->applied + 1;
  auto hi = r->raftLog->committed + 1;
  // Reuse the maxApplyingEntsSize limit because it is used for similar purposes
  // (limiting the read of unapplied committed entries) when raft sends entries
  // via the Ready struct for application.
  // TODO(pavelkalinnikov): find a way to budget memory/bandwidth for this scan
  // outside the raft package.
  auto pageSize = r->raftLog->maxApplyingEntsSize;
  if (auto err = co_await _eo_package::raftLog::scan(r->raftLog,
        lo,
        hi,
        pageSize,
        [=, &found](slice<ptr<pb::Entry>> ents) mutable -> error {
          for (auto i : eo::range(eo::len(ents))) {
            if (pb::Entry::GetType(eo::at(ents, i)) == pb::EntryConfChange ||
              pb::Entry::GetType(eo::at(ents, i)) == pb::EntryConfChangeV2) {
              found = true;
              return errBreak;
            }
          }
          return nullptr;
        });
      err != nullptr && err != errBreak) {
    r->logger.Panicf("error scanning unapplied entries [%d, %d): %v"s, slice<any>::of({lo, hi, err}));
  }
  co_return found;
}

// campaign transitions the raft instance to candidate state. This must only be
// called after verifying that this is a legitimate transition.
auto raft::campaign(ptr<raft> r, CampaignType t) -> func<> {
  if (!raft::promotable(r)) {
    // This path should not be hit (callers are supposed to check), but
    // better safe than sorry.
    r->logger.Warningf("%x is unpromotable; campaign() should have been called"s, slice<any>::of({r->id}));
  }
  uint64_t term{};
  pb::MessageType voteMsg{};
  if (t == campaignPreElection) {
    raft::becomePreCandidate(r);
    voteMsg = pb::MsgPreVote;
    // PreVote RPCs are sent for the next term before we've incremented r.Term.
    term = r->Term + 1;
  } else {
    co_await raft::becomeCandidate(r);
    voteMsg = pb::MsgVote;
    term = r->Term;
  }
  slice<uint64_t> ids{};
  {
    auto idMap = quorum::JointConfig::IDs(r->trk.Config.Voters);
    ids = eo::make_slice<uint64_t>(0, eo::len(idMap));
    for (auto [id, _eo_range_value] : eo::range(idMap)) {
      ids = eo::append(ids, {id});
    }
    slices::Sort(ids);
  }
  for (auto [_eo_range_key, id] : eo::range(ids)) {
    if (id == r->id) {
      // The candidate votes for itself and should account for this self
      // vote once the vote has been durably persisted (since it doesn't
      // send a MsgVote to itself). This response message will be added to
      // msgsAfterAppend and delivered back to this node after the vote
      // has been written to stable storage.
      auto _eo_call_0 = voteRespMsgType(voteMsg);
      auto _eo_call_1 = pb::MessageType::Enum(_eo_call_0);
      raft::send(r,
        New<pb::Message>(pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(id), .Term = New<uint64_t>(term)}));
      continue;
    }
    // TODO(pav-kv): it should be ok to simply print %+v for the lastEntryID.
    auto last = co_await _eo_package::raftLog::lastEntryID(r->raftLog);
    r->logger.Infof("%x [logterm: %d, index: %d] sent %s request to %x at term %d"s,
      slice<any>::of({r->id, last.term, last.index, voteMsg, id, r->Term}));

    slice<uint8_t> ctx{};
    if (t == campaignTransfer) {
      ctx = eo::bytes_from_string(t);
    }
    auto _eo_call_2 = pb::MessageType::Enum(voteMsg);
    raft::send(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_2,
        .To = New<uint64_t>(id),
        .Term = New<uint64_t>(term),
        .LogTerm = New<uint64_t>(last.term),
        .Index = New<uint64_t>(last.index),
        .Context = ctx}));
  }
}

auto raft::poll(
  ptr<raft> r, uint64_t id, pb::MessageType t, bool v) -> std::tuple<int64_t, int64_t, quorum::VoteResult> {
  int64_t granted{};
  int64_t rejected{};
  quorum::VoteResult result{};
  if (v) {
    r->logger.Infof("%x received %s from %x at term %d"s, slice<any>::of({r->id, t, id, r->Term}));
  } else {
    r->logger.Infof("%x received %s rejection from %x at term %d"s, slice<any>::of({r->id, t, id, r->Term}));
  }
  tracker::ProgressTracker::RecordVote(ptr(r, &r->trk), id, v);
  return tracker::ProgressTracker::TallyVotes(ptr(r, &r->trk));
}

// Step advances the state machine using the given message.
//
// Callers must treat m as immutable after passing it to Step. Mutating it
// concurrently can lead to unexpected behavior.
auto raft::Step(ptr<raft> r, ptr<pb::Message> m) -> func<error> {
  // m should never be nil
  if (m == nullptr) {
    co_return errors::New("nil message"s);
  }
  // The coroutine owns m across suspension. Its synchronous getters can borrow it.
  const auto borrowed = eo::borrow(m);
  traceReceiveMessage(r, m);

  // Handle the message term, which may result in our stepping down to a follower.
  if (pb::Message::GetTerm(borrowed) == 0) {
    // local message
  } else if (pb::Message::GetTerm(borrowed) > r->Term) {
    if (pb::Message::GetType(borrowed) == pb::MsgVote || pb::Message::GetType(borrowed) == pb::MsgPreVote) {
      auto _eo_call_0 = pb::Message::GetContext(borrowed);
      auto force = bytes::Equal(_eo_call_0, eo::bytes_from_string(campaignTransfer));
      auto inLease = r->checkQuorum && r->lead != None && r->electionElapsed < r->electionTimeout;
      if (!force && inLease) {
        // If a server receives a RequestVote request within the minimum election timeout
        // of hearing from a current leader, it does not update its term or grant its vote
        auto last = co_await _eo_package::raftLog::lastEntryID(r->raftLog);
        // TODO(pav-kv): it should be ok to simply print the %+v of the lastEntryID.
        auto _eo_call_1 = pb::Message::GetType(borrowed);
        auto _eo_call_2 = pb::Message::GetFrom(borrowed);
        auto _eo_call_3 = pb::Message::GetLogTerm(borrowed);
        auto _eo_call_4 = pb::Message::GetIndex(borrowed);
        r->logger.Infof(
          "%x [logterm: %d, index: %d, vote: %x] ignored %s from %x [logterm: %d, index: %d] at term %d: lease is not expired (remaining ticks: %d)"s,
          slice<any>::of({r->id,
            last.term,
            last.index,
            r->Vote,
            _eo_call_1,
            _eo_call_2,
            _eo_call_3,
            _eo_call_4,
            r->Term,
            r->electionTimeout - r->electionElapsed}));
        co_return nullptr;
      }
    }
    if (pb::Message::GetType(borrowed) == pb::MsgPreVote) {
      // Never change our term in response to a PreVote
    } else if (pb::Message::GetType(borrowed) == pb::MsgPreVoteResp && !pb::Message::GetReject(borrowed)) {
      // We send pre-vote requests with a term in our future. If the
      // pre-vote is granted, we will increment our term when we get a
      // quorum. If it is not, the term comes from the node that
      // rejected our vote so we should become a follower at the new
      // term.
    } else {
      auto _eo_call_5 = pb::Message::GetType(borrowed);
      auto _eo_call_6 = pb::Message::GetFrom(borrowed);
      auto _eo_call_7 = pb::Message::GetTerm(borrowed);
      r->logger.Infof("%x [term: %d] received a %s message with higher term from %x [term: %d]"s,
        slice<any>::of({r->id, r->Term, _eo_call_5, _eo_call_6, _eo_call_7}));
      if (pb::Message::GetType(borrowed) == pb::MsgApp || pb::Message::GetType(borrowed) == pb::MsgHeartbeat ||
        pb::Message::GetType(borrowed) == pb::MsgSnap) {
        auto _eo_call_8 = pb::Message::GetTerm(borrowed);
        auto _eo_call_9 = pb::Message::GetFrom(borrowed);
        co_await raft::becomeFollower(r, _eo_call_8, _eo_call_9);
      } else {
        co_await raft::becomeFollower(r, pb::Message::GetTerm(borrowed), None);
      }
    }

  } else if (pb::Message::GetTerm(borrowed) < r->Term) {
    if ((r->checkQuorum || r->preVote) &&
      (pb::Message::GetType(borrowed) == pb::MsgHeartbeat || pb::Message::GetType(borrowed) == pb::MsgApp)) {
      // We have received messages from a leader at a lower term. It is possible
      // that these messages were simply delayed in the network, but this could
      // also mean that this node has advanced its term number during a network
      // partition, and it is now unable to either win an election or to rejoin
      // the majority on the old term. If checkQuorum is false, this will be
      // handled by incrementing term numbers in response to MsgVote with a
      // higher term, but if checkQuorum is true we may not advance the term on
      // MsgVote and must generate other messages to advance the term. The net
      // result of these two features is to minimize the disruption caused by
      // nodes that have been removed from the cluster's configuration: a
      // removed node will send MsgVotes (or MsgPreVotes) which will be ignored,
      // but it will not receive MsgApp or MsgHeartbeat, so it will not create
      // disruptive term increases, by notifying leader of this node's activeness.
      // The above comments also true for Pre-Vote
      //
      // When follower gets isolated, it soon starts an election ending
      // up with a higher term than leader, although it won't receive enough
      // votes to win the election. When it regains connectivity, this response
      // with "pb.MsgAppResp" of higher term would force leader to step down.
      // However, this disruption is inevitable to free this stuck node with
      // fresh election. This can be prevented with Pre-Vote phase.
      auto _eo_call_10 = pb::MessageType::Enum(pb::MsgAppResp);
      raft::send(r, New<pb::Message>(pb::Message{.Type = _eo_call_10, .To = m->From}));
    } else if (pb::Message::GetType(borrowed) == pb::MsgPreVote) {
      // Before Pre-Vote enable, there may have candidate with higher term,
      // but less log. After update to Pre-Vote, the cluster may deadlock if
      // we drop messages with a lower term.
      auto last = co_await _eo_package::raftLog::lastEntryID(r->raftLog);
      // TODO(pav-kv): it should be ok to simply print %+v of the lastEntryID.
      auto _eo_call_11 = pb::Message::GetType(borrowed);
      auto _eo_call_12 = pb::Message::GetFrom(borrowed);
      auto _eo_call_13 = pb::Message::GetLogTerm(borrowed);
      auto _eo_call_14 = pb::Message::GetIndex(borrowed);
      r->logger.Infof("%x [logterm: %d, index: %d, vote: %x] rejected %s from %x [logterm: %d, index: %d] at term %d"s,
        slice<any>::of(
          {r->id, last.term, last.index, r->Vote, _eo_call_11, _eo_call_12, _eo_call_13, _eo_call_14, r->Term}));
      auto _eo_call_15 = pb::MessageType::Enum(pb::MsgPreVoteResp);
      raft::send(r,
        New<pb::Message>(
          pb::Message{.Type = _eo_call_15, .To = m->From, .Term = New<uint64_t>(r->Term), .Reject = New<bool>(true)}));
    } else if (pb::Message::GetType(borrowed) == pb::MsgStorageAppendResp) {
      if (pb::Message::GetIndex(borrowed) != 0) {
        // Don't consider the appended log entries to be stable because
        // they may have been overwritten in the unstable log during a
        // later term. See the comment in newStorageAppendResp for more
        // about this race.
        auto _eo_call_16 = pb::Message::GetType(borrowed);
        auto _eo_call_17 = pb::Message::GetTerm(borrowed);
        r->logger.Infof("%x [term: %d] ignored entry appends from a %s message with lower term [term: %d]"s,
          slice<any>::of({r->id, r->Term, _eo_call_16, _eo_call_17}));
      }
      if (pb::Message::GetSnapshot(borrowed) != nullptr) {
        // Even if the snapshot applied under a different term, its
        // application is still valid. Snapshots carry committed
        // (term-independent) state.
        co_await raft::appliedSnap(r, pb::Message::GetSnapshot(borrowed));
      }
    } else {
      // ignore other cases
      auto _eo_call_18 = pb::Message::GetType(borrowed);
      auto _eo_call_19 = pb::Message::GetFrom(borrowed);
      auto _eo_call_20 = pb::Message::GetTerm(borrowed);
      r->logger.Infof("%x [term: %d] ignored a %s message with lower term from %x [term: %d]"s,
        slice<any>::of({r->id, r->Term, _eo_call_18, _eo_call_19, _eo_call_20}));
    }
    co_return nullptr;
  }

  if (auto _eo_switch = pb::Message::GetType(borrowed); _eo_switch == pb::MsgHup) {
    if (r->preVote) {
      co_await raft::hup(r, campaignPreElection);
    } else {
      co_await raft::hup(r, campaignElection);
    }

  } else if (_eo_switch == pb::MsgStorageAppendResp) {
    if (pb::Message::GetIndex(borrowed) != 0) {
      _eo_package::raftLog::stableTo(r->raftLog,
        entryID{.term = pb::Message::GetLogTerm(borrowed), .index = pb::Message::GetIndex(borrowed)});
    }
    if (pb::Message::GetSnapshot(borrowed) != nullptr) {
      co_await raft::appliedSnap(r, pb::Message::GetSnapshot(borrowed));
    }

  } else if (_eo_switch == pb::MsgStorageApplyResp) {
    auto _eo_call_21 = pb::Message::GetEntries(borrowed);
    if (eo::len(_eo_call_21) > 0) {
      auto _eo_call_22 = pb::Message::GetEntries(borrowed);
      auto _eo_call_23 = pb::Message::GetEntries(borrowed);
      auto index = pb::Entry::GetIndex(eo::at(_eo_call_22, eo::len(_eo_call_23) - 1));
      co_await raft::appliedTo(r, index, entsSize(pb::Message::GetEntries(borrowed)));
      raft::reduceUncommittedSize(r, payloadsSize(pb::Message::GetEntries(borrowed)));
    }

  } else if (_eo_switch == pb::MsgVote || _eo_switch == pb::MsgPreVote) {
    // We can vote if this is a repeat of a vote we've already cast...
    auto canVote = r->Vote == pb::Message::GetFrom(borrowed) ||
      // ...we haven't voted and we don't think there's a leader yet in this term...
      (r->Vote == None && r->lead == None) ||
      // ...or this is a PreVote for a future term...
      (pb::Message::GetType(borrowed) == pb::MsgPreVote && pb::Message::GetTerm(borrowed) > r->Term);
    // ...and we believe the candidate is up to date.
    auto lastID = co_await _eo_package::raftLog::lastEntryID(r->raftLog);
    auto candLastID = entryID{.term = pb::Message::GetLogTerm(borrowed), .index = pb::Message::GetIndex(borrowed)};
    auto _eo_call_24 = canVote;
    if (_eo_call_24) {
      _eo_call_24 = co_await _eo_package::raftLog::isUpToDate(r->raftLog, candLastID);
    }
    if (_eo_call_24) {
      // Note: it turns out that that learners must be allowed to cast votes.
      // This seems counter- intuitive but is necessary in the situation in which
      // a learner has been promoted (i.e. is now a voter) but has not learned
      // about this yet.
      // For example, consider a group in which id=1 is a learner and id=2 and
      // id=3 are voters. A configuration change promoting 1 can be committed on
      // the quorum `{2,3}` without the config change being appended to the
      // learner's log. If the leader (say 2) fails, there are de facto two
      // voters remaining. Only 3 can win an election (due to its log containing
      // all committed entries), but to do so it will need 1 to vote. But 1
      // considers itself a learner and will continue to do so until 3 has
      // stepped up as leader, replicates the conf change to 1, and 1 applies it.
      // Ultimately, by receiving a request to vote, the learner realizes that
      // the candidate believes it to be a voter, and that it should act
      // accordingly. The candidate's config may be stale, too; but in that case
      // it won't win the election, at least in the absence of the bug discussed
      // in:
      // https://github.com/etcd-io/etcd/issues/7625#issuecomment-488798263.
      auto _eo_call_25 = pb::Message::GetType(borrowed);
      auto _eo_call_26 = pb::Message::GetFrom(borrowed);
      r->logger.Infof("%x [logterm: %d, index: %d, vote: %x] cast %s for %x [logterm: %d, index: %d] at term %d"s,
        slice<any>::of({r->id,
          lastID.term,
          lastID.index,
          r->Vote,
          _eo_call_25,
          _eo_call_26,
          candLastID.term,
          candLastID.index,
          r->Term}));
      // When responding to Msg{Pre,}Vote messages we include the term
      // from the message, not the local term. To see why, consider the
      // case where a single node was previously partitioned away and
      // it's local term is now out of date. If we include the local term
      // (recall that for pre-votes we don't update the local term), the
      // (pre-)campaigning node on the other end will proceed to ignore
      // the message (it ignores all out of date messages).
      // The term in the original message and current local term are the
      // same in the case of regular votes, but different for pre-votes.
      auto _eo_call_27 = pb::Message::GetType(borrowed);
      auto _eo_call_28 = voteRespMsgType(_eo_call_27);
      auto _eo_call_29 = pb::MessageType::Enum(_eo_call_28);
      raft::send(r, New<pb::Message>(pb::Message{.Type = _eo_call_29, .To = m->From, .Term = m->Term}));
      if (pb::Message::GetType(borrowed) == pb::MsgVote) {
        // Only record real votes.
        r->electionElapsed = 0;
        r->Vote = pb::Message::GetFrom(borrowed);
      }
    } else {
      auto _eo_call_30 = pb::Message::GetType(borrowed);
      auto _eo_call_31 = pb::Message::GetFrom(borrowed);
      r->logger.Infof("%x [logterm: %d, index: %d, vote: %x] rejected %s from %x [logterm: %d, index: %d] at term %d"s,
        slice<any>::of({r->id,
          lastID.term,
          lastID.index,
          r->Vote,
          _eo_call_30,
          _eo_call_31,
          candLastID.term,
          candLastID.index,
          r->Term}));
      auto _eo_call_32 = pb::Message::GetType(borrowed);
      auto _eo_call_33 = voteRespMsgType(_eo_call_32);
      auto _eo_call_34 = pb::MessageType::Enum(_eo_call_33);
      raft::send(r,
        New<pb::Message>(
          pb::Message{.Type = _eo_call_34, .To = m->From, .Term = New<uint64_t>(r->Term), .Reject = New<bool>(true)}));
    }

  } else {
    auto err = co_await r->step(r, std::move(m));
    if (err != nullptr) {
      co_return err;
    }
  }
  co_return nullptr;
}

auto stepLeader(ptr<raft> r, ptr<pb::Message> m) -> func<error> {
  // Keep m owning for any handler that saves it. Getters only borrow it.
  const auto borrowed = eo::borrow(m);
  // These message types do not require any progress for m.From.
  if (auto _eo_switch = pb::Message::GetType(borrowed); _eo_switch == pb::MsgBeat) {
    co_await raft::bcastHeartbeat(r);
    co_return nullptr;
  } else if (_eo_switch == pb::MsgCheckQuorum) {
    if (!co_await tracker::ProgressTracker::QuorumActive(ptr(r, &r->trk))) {
      r->logger.Warningf("%x stepped down to follower since quorum is not active"s, slice<any>::of({r->id}));
      co_await raft::becomeFollower(r, r->Term, None);
    }
    // Mark everyone (but ourselves) as inactive in preparation for the next
    // CheckQuorum.
    co_await tracker::ProgressTracker::Visit(ptr(r, &r->trk), [=](uint64_t id, ptr<tracker::Progress> pr) mutable {
      if (id != r->id) {
        pr->RecentActive = false;
      }
    });
    co_return nullptr;
  } else if (_eo_switch == pb::MsgProp) {
    auto _eo_call_0 = pb::Message::GetEntries(borrowed);
    if (eo::len(_eo_call_0) == 0) {
      r->logger.Panicf("%x stepped empty MsgProp"s, slice<any>::of({r->id}));
    }
    if (eo::map_get(r->trk.Progress, r->id) == nullptr) {
      // If we are not currently a member of the range (i.e. this node
      // was removed from the configuration while serving as leader),
      // drop any new proposals.
      co_return ErrProposalDropped;
    }
    if (r->leadTransferee != None) {
      r->logger.Debugf("%x [term %d] transfer leadership to %x is in progress; dropping proposal"s,
        slice<any>::of({r->id, r->Term, r->leadTransferee}));
      co_return ErrProposalDropped;
    }

    auto entryCount = eo::len(pb::Message::GetEntries(borrowed));
    for (auto i : eo::range(entryCount)) {
      auto _eo_call_2 = pb::Message::GetEntries(borrowed);
      auto e = eo::at(_eo_call_2, i);
      pb::ConfChangeI cc{};
      if (pb::Entry::GetType(e) == pb::EntryConfChange) {
        auto ccc = New<pb::ConfChange>(pb::ConfChange{});
        if (auto err = proto::Unmarshal(pb::Entry::GetData(e), ccc); err != nullptr) {
          panic(err);
        }
        cc = ccc;
      } else if (pb::Entry::GetType(e) == pb::EntryConfChangeV2) {
        auto ccc = New<pb::ConfChangeV2>(pb::ConfChangeV2{});
        if (auto err = proto::Unmarshal(pb::Entry::GetData(e), ccc); err != nullptr) {
          panic(err);
        }
        cc = ccc;
      }
      if (cc != nullptr) {
        auto alreadyPending = r->pendingConfIndex > r->raftLog->applied;
        auto alreadyJoint = eo::len(eo::at(r->trk.Config.Voters, 1)) > 0;
        auto _eo_call_3 = cc.AsV2();
        auto wantsLeaveJoint = eo::len(_eo_call_3->Changes) == 0;

        std::string failedCheck{};
        if (alreadyPending) {
          failedCheck = fmt::Sprintf("possible unapplied conf change at index %d (applied to %d)"s,
            r->pendingConfIndex,
            r->raftLog->applied);
        } else if (alreadyJoint && !wantsLeaveJoint) {
          failedCheck = "must transition out of joint config first"s;
        } else if (!alreadyJoint && wantsLeaveJoint) {
          failedCheck = "not in joint state; refusing empty conf change"s;
        }

        if (failedCheck != ""s && !r->disableConfChangeValidation) {
          auto _eo_call_4 = DescribeConfChange(cc);
          r->logger.Infof("%x ignoring conf change %s at config %s: %s"s,
            slice<any>::of({r->id, _eo_call_4, r->trk.Config, failedCheck}));
          auto _eo_call_5 = pb::Message::GetEntries(borrowed);
          auto _eo_call_6 = pb::EntryType::Enum(pb::EntryNormal);
          eo::at(_eo_call_5, i) = New<pb::Entry>(pb::Entry{.Type = _eo_call_6});
        } else {
          r->pendingConfIndex = co_await _eo_package::raftLog::lastIndex(r->raftLog) + uint64_t(i) + 1;
          traceChangeConfEvent(cc, r);
        }
      }
    }

    if (!co_await raft::appendEntry(r, pb::Message::GetEntries(borrowed))) {
      co_return ErrProposalDropped;
    }
    co_await raft::bcastAppend(r);
    co_return nullptr;
  } else if (_eo_switch == pb::MsgReadIndex) {
    // only one voting member (the leader) in the cluster
    if (tracker::ProgressTracker::IsSingleton(ptr(r, &r->trk))) {
      if (auto resp = raft::responseToReadIndexReq(r, m, r->raftLog->committed); pb::Message::GetTo(resp) != None) {
        raft::send(r, resp);
      }
      co_return nullptr;
    }

    // Postpone read only request when this leader has not committed
    // any log entry at its term.
    if (!co_await raft::committedEntryInCurrentTerm(r)) {
      r->pendingReadIndexMessages = eo::append(r->pendingReadIndexMessages, {m});
      co_return nullptr;
    }

    co_await sendMsgReadIndexResponse(r, m);

    co_return nullptr;
  } else if (_eo_switch == pb::MsgForgetLeader) {
    co_return nullptr; // noop on leader
  }

  // All other message types require a progress for m.From (pr).
  auto _eo_call_7 = pb::Message::GetFrom(borrowed);
  auto pr = eo::map_get(r->trk.Progress, _eo_call_7);
  if (pr == nullptr) {
    auto _eo_call_8 = pb::Message::GetFrom(borrowed);
    r->logger.Debugf("%x no progress available for %x"s, slice<any>::of({r->id, _eo_call_8}));
    co_return nullptr;
  }
  if (auto _eo_switch = pb::Message::GetType(borrowed); _eo_switch == pb::MsgAppResp) {
    // NB: this code path is also hit from (*raft).advance, where the leader steps
    // an MsgAppResp to acknowledge the appended entries in the last Ready.

    pr->RecentActive = true;

    if (pb::Message::GetReject(borrowed)) {
      // RejectHint is the suggested next base entry for appending (i.e.
      // we try to append entry RejectHint+1 next), and LogTerm is the
      // term that the follower has at index RejectHint. Older versions
      // of this library did not populate LogTerm for rejections and it
      // is zero for followers with an empty log.
      //
      // Under normal circumstances, the leader's log is longer than the
      // follower's and the follower's log is a prefix of the leader's
      // (i.e. there is no divergent uncommitted suffix of the log on the
      // follower). In that case, the first probe reveals where the
      // follower's log ends (RejectHint=follower's last index) and the
      // subsequent probe succeeds.
      //
      // However, when networks are partitioned or systems overloaded,
      // large divergent log tails can occur. The naive attempt, probing
      // entry by entry in decreasing order, will be the product of the
      // length of the diverging tails and the network round-trip latency,
      // which can easily result in hours of time spent probing and can
      // even cause outright outages. The probes are thus optimized as
      // described below.
      auto _eo_call_9 = pb::Message::GetRejectHint(borrowed);
      auto _eo_call_10 = pb::Message::GetLogTerm(borrowed);
      auto _eo_call_11 = pb::Message::GetFrom(borrowed);
      auto _eo_call_12 = pb::Message::GetIndex(borrowed);
      r->logger.Debugf("%x received MsgAppResp(rejected, hint: (index %d, term %d)) from %x for index %d"s,
        slice<any>::of({r->id, _eo_call_9, _eo_call_10, _eo_call_11, _eo_call_12}));
      auto nextProbeIdx = pb::Message::GetRejectHint(borrowed);
      if (pb::Message::GetLogTerm(borrowed) > 0) {
        // If the follower has an uncommitted log tail, we would end up
        // probing one by one until we hit the common prefix.
        //
        // For example, if the leader has:
        //
        //   idx        1 2 3 4 5 6 7 8 9
        //              -----------------
        //   term (L)   1 3 3 3 5 5 5 5 5
        //   term (F)   1 1 1 1 2 2
        //
        // Then, after sending an append anchored at (idx=9,term=5) we
        // would receive a RejectHint of 6 and LogTerm of 2. Without the
        // code below, we would try an append at index 6, which would
        // fail again.
        //
        // However, looking only at what the leader knows about its own
        // log and the rejection hint, it is clear that a probe at index
        // 6, 5, 4, 3, and 2 must fail as well:
        //
        // For all of these indexes, the leader's log term is larger than
        // the rejection's log term. If a probe at one of these indexes
        // succeeded, its log term at that index would match the leader's,
        // i.e. 3 or 5 in this example. But the follower already told the
        // leader that it is still at term 2 at index 6, and since the
        // log term only ever goes up (within a log), this is a contradiction.
        //
        // At index 1, however, the leader can draw no such conclusion,
        // as its term 1 is not larger than the term 2 from the
        // follower's rejection. We thus probe at 1, which will succeed
        // in this example. In general, with this approach we probe at
        // most once per term found in the leader's log.
        //
        // There is a similar mechanism on the follower (implemented in
        // handleAppendEntries via a call to findConflictByTerm) that is
        // useful if the follower has a large divergent uncommitted log
        // tail[1], as in this example:
        //
        //   idx        1 2 3 4 5 6 7 8 9
        //              -----------------
        //   term (L)   1 3 3 3 3 3 3 3 7
        //   term (F)   1 3 3 4 4 5 5 5 6
        //
        // Naively, the leader would probe at idx=9, receive a rejection
        // revealing the log term of 6 at the follower. Since the leader's
        // term at the previous index is already smaller than 6, the leader-
        // side optimization discussed above is ineffective. The leader thus
        // probes at index 8 and, naively, receives a rejection for the same
        // index and log term 5. Again, the leader optimization does not improve
        // over linear probing as term 5 is above the leader's term 3 for that
        // and many preceding indexes; the leader would have to probe linearly
        // until it would finally hit index 3, where the probe would succeed.
        //
        // Instead, we apply a similar optimization on the follower. When the
        // follower receives the probe at index 8 (log term 3), it concludes
        // that all of the leader's log preceding that index has log terms of
        // 3 or below. The largest index in the follower's log with a log term
        // of 3 or below is index 3. The follower will thus return a rejection
        // for index=3, log term=3 instead. The leader's next probe will then
        // succeed at that index.
        //
        // [1]: more precisely, if the log terms in the large uncommitted
        // tail on the follower are larger than the leader's. At first,
        // it may seem unintuitive that a follower could even have such
        // a large tail, but it can happen:
        //
        // 1. Leader appends (but does not commit) entries 2 and 3, crashes.
        //   idx        1 2 3 4 5 6 7 8 9
        //              -----------------
        //   term (L)   1 2 2     [crashes]
        //   term (F)   1
        //   term (F)   1
        //
        // 2. a follower becomes leader and appends entries at term 3.
        //              -----------------
        //   term (x)   1 2 2     [down]
        //   term (F)   1 3 3 3 3
        //   term (F)   1
        //
        // 3. term 3 leader goes down, term 2 leader returns as term 4
        //    leader. It commits the log & entries at term 4.
        //
        //              -----------------
        //   term (L)   1 2 2 2
        //   term (x)   1 3 3 3 3 [down]
        //   term (F)   1
        //              -----------------
        //   term (L)   1 2 2 2 4 4 4
        //   term (F)   1 3 3 3 3 [gets probed]
        //   term (F)   1 2 2 2 4 4 4
        //
        // 4. the leader will now probe the returning follower at index
        //    7, the rejection points it at the end of the follower's log
        //    which is at a higher log term than the actually committed
        //    log.
        auto _eo_call_13 = pb::Message::GetRejectHint(borrowed);
        auto _eo_call_14 = pb::Message::GetLogTerm(borrowed);
        std::tie(nextProbeIdx, std::ignore) =
          co_await _eo_package::raftLog::findConflictByTerm(r->raftLog, _eo_call_13, _eo_call_14);
      }
      if (tracker::Progress::MaybeDecrTo(pr, pb::Message::GetIndex(borrowed), nextProbeIdx)) {
        auto _eo_call_15 = pb::Message::GetFrom(borrowed);
        r->logger.Debugf("%x decreased progress of %x to [%s]"s, slice<any>::of({r->id, _eo_call_15, pr}));
        if (pr->State == tracker::StateReplicate) {
          tracker::Progress::BecomeProbe(pr);
        }
        co_await raft::sendAppend(r, pb::Message::GetFrom(borrowed));
      }
    } else {
      // We want to update our tracking if the response updates our
      // matched index or if the response can move a probing peer back
      // into StateReplicate (see heartbeat_rep_recovers_from_probing.txt
      // for an example of the latter case).
      // NB: the same does not make sense for StateSnapshot - if `m.Index`
      // equals pr.Match we know we don't m.Index+1 in our log, so moving
      // back to replicating state is not useful; besides pr.PendingSnapshot
      // would prevent it.
      if (tracker::Progress::MaybeUpdate(pr, pb::Message::GetIndex(borrowed)) ||
        (pr->Match == pb::Message::GetIndex(borrowed) && pr->State == tracker::StateProbe)) {
        if (pr->State == tracker::StateProbe) {
          tracker::Progress::BecomeReplicate(pr);
        } else {
          auto _eo_call_16 = pr->State == tracker::StateSnapshot;
          if (_eo_call_16) {
            _eo_call_16 = pr->Match + 1 >= co_await _eo_package::raftLog::firstIndex(r->raftLog);
          }
          if (_eo_call_16) {
            // Note that we don't take into account PendingSnapshot to
            // enter this branch. No matter at which index a snapshot
            // was actually applied, as long as this allows catching up
            // the follower from the log, we will accept it. This gives
            // systems more flexibility in how they implement snapshots;
            // see the comments on PendingSnapshot.
            auto _eo_call_17 = pb::Message::GetFrom(borrowed);
            r->logger.Debugf("%x recovered from needing snapshot, resumed sending replication messages to %x [%s]"s,
              slice<any>::of({r->id, _eo_call_17, pr}));
            // Transition back to replicating state via probing state
            // (which takes the snapshot into account). If we didn't
            // move to replicating state, that would only happen with
            // the next round of appends (but there may not be a next
            // round for a while, exposing an inconsistent RaftStatus).
            tracker::Progress::BecomeProbe(pr);
            tracker::Progress::BecomeReplicate(pr);
          } else if (pr->State == tracker::StateReplicate) {
            tracker::Inflights::FreeLE(pr->Inflights, pb::Message::GetIndex(borrowed));
          }
        }

        if (co_await raft::maybeCommit(r)) {
          // committed index has progressed for the term, so it is safe
          // to respond to pending read index requests
          co_await releasePendingReadIndexMessages(r);
          co_await raft::bcastAppend(r);
        } else if (r->id != pb::Message::GetFrom(borrowed) &&
          tracker::Progress::CanBumpCommit(pr, r->raftLog->committed)) {
          // This node may be missing the latest commit index, so send it.
          // NB: this is not strictly necessary because the periodic heartbeat
          // messages deliver commit indices too. However, a message sent now
          // may arrive earlier than the next heartbeat fires.
          co_await raft::sendAppend(r, pb::Message::GetFrom(borrowed));
        }
        // We've updated flow control information above, which may
        // allow us to send multiple (size-limited) in-flight messages
        // at once (such as when transitioning from probe to
        // replicate, or when freeTo() covers multiple messages). If
        // we have more entries to send, send as many messages as we
        // can (without sending empty messages for the commit index)
        if (r->id != pb::Message::GetFrom(borrowed)) {
          while (co_await raft::maybeSendAppend(r, pb::Message::GetFrom(borrowed), false /* sendIfEmpty */)) {
          }
        }
        // Transfer leadership is in progress.
        auto _eo_call_18 = pb::Message::GetFrom(borrowed) == r->leadTransferee;
        if (_eo_call_18) {
          _eo_call_18 = pr->Match == co_await _eo_package::raftLog::lastIndex(r->raftLog);
        }
        if (_eo_call_18) {
          auto _eo_call_19 = pb::Message::GetFrom(borrowed);
          r->logger.Infof("%x sent MsgTimeoutNow to %x after received MsgAppResp"s,
            slice<any>::of({r->id, _eo_call_19}));
          raft::sendTimeoutNow(r, pb::Message::GetFrom(borrowed));
        }
      }
    }
  } else if (_eo_switch == pb::MsgHeartbeatResp) {
    pr->RecentActive = true;
    pr->MsgAppFlowPaused = false;

    // NB: if the follower is paused (full Inflights), this will still send an
    // empty append, allowing it to recover from situations in which all the
    // messages that filled up Inflights in the first place were dropped. Note
    // also that the outgoing heartbeat already communicated the commit index.
    //
    // If the follower is fully caught up but also in StateProbe (as can happen
    // if ReportUnreachable was called), we also want to send an append (it will
    // be empty) to allow the follower to transition back to StateReplicate once
    // it responds.
    //
    // Note that StateSnapshot typically satisfies pr.Match < lastIndex, but
    // `pr.Paused()` is always true for StateSnapshot, so sendAppend is a
    // no-op.
    auto _eo_call_20 = pr->Match < co_await _eo_package::raftLog::lastIndex(r->raftLog);
    if (!_eo_call_20) {
      _eo_call_20 = pr->State == tracker::StateProbe;
    }
    if (_eo_call_20) {
      co_await raft::sendAppend(r, pb::Message::GetFrom(borrowed));
    }

    auto _eo_call_21 = r->readOnly->option != ReadOnlySafe;
    if (!_eo_call_21) {
      auto _eo_call_22 = pb::Message::GetContext(borrowed);
      _eo_call_21 = eo::len(_eo_call_22) == 0;
    }
    if (_eo_call_21) {
      co_return nullptr;
    }

    auto _eo_call_23 = pb::Message::GetFrom(borrowed);
    auto _eo_call_24 = pb::Message::GetContext(borrowed);
    _eo_package::readOnly::recvAck(r->readOnly, _eo_call_23, _eo_call_24);
    auto rss = _eo_package::readOnly::maybeAdvance(r->readOnly, r->trk.Config.Voters);
    for (auto [_eo_range_key, rs] : eo::range(rss)) {
      if (auto resp = raft::responseToReadIndexReq(r, rs->req, rs->index); pb::Message::GetTo(resp) != None) {
        raft::send(r, resp);
      }
    }
  } else if (_eo_switch == pb::MsgSnapStatus) {
    if (pr->State != tracker::StateSnapshot) {
      co_return nullptr;
    }
    if (!pb::Message::GetReject(borrowed)) {
      tracker::Progress::BecomeProbe(pr);
      auto _eo_call_25 = pb::Message::GetFrom(borrowed);
      r->logger.Debugf("%x snapshot succeeded, resumed sending replication messages to %x [%s]"s,
        slice<any>::of({r->id, _eo_call_25, pr}));
    } else {
      // NB: the order here matters or we'll be probing erroneously from
      // the snapshot index, but the snapshot never applied.
      pr->PendingSnapshot = 0;
      tracker::Progress::BecomeProbe(pr);
      auto _eo_call_26 = pb::Message::GetFrom(borrowed);
      r->logger.Debugf("%x snapshot failed, resumed sending replication messages to %x [%s]"s,
        slice<any>::of({r->id, _eo_call_26, pr}));
    }
    // If snapshot finish, wait for the MsgAppResp from the remote node before sending
    // out the next MsgApp.
    // If snapshot failure, wait for a heartbeat interval before next try
    pr->MsgAppFlowPaused = true;
  } else if (_eo_switch == pb::MsgUnreachable) {
    // During optimistic replication, if the remote becomes unreachable,
    // there is huge probability that a MsgApp is lost.
    if (pr->State == tracker::StateReplicate) {
      tracker::Progress::BecomeProbe(pr);
    }
    auto _eo_call_27 = pb::Message::GetFrom(borrowed);
    r->logger.Debugf("%x failed to send message to %x because it is unreachable [%s]"s,
      slice<any>::of({r->id, _eo_call_27, pr}));
  } else if (_eo_switch == pb::MsgTransferLeader) {
    if (pr->IsLearner) {
      r->logger.Debugf("%x is learner. Ignored transferring leadership"s, slice<any>::of({r->id}));
      co_return nullptr;
    }
    auto leadTransferee = pb::Message::GetFrom(borrowed);
    auto lastLeadTransferee = r->leadTransferee;
    if (lastLeadTransferee != None) {
      if (lastLeadTransferee == leadTransferee) {
        r->logger.Infof("%x [term %d] transfer leadership to %x is in progress, ignores request to same node %x"s,
          slice<any>::of({r->id, r->Term, leadTransferee, leadTransferee}));
        co_return nullptr;
      }
      raft::abortLeaderTransfer(r);
      r->logger.Infof("%x [term %d] abort previous transferring leadership to %x"s,
        slice<any>::of({r->id, r->Term, lastLeadTransferee}));
    }
    if (leadTransferee == r->id) {
      r->logger.Debugf("%x is already leader. Ignored transferring leadership to self"s, slice<any>::of({r->id}));
      co_return nullptr;
    }
    // Transfer leadership to third party.
    r->logger.Infof("%x [term %d] starts to transfer leadership to %x"s,
      slice<any>::of({r->id, r->Term, leadTransferee}));
    // Transfer leadership should be finished in one electionTimeout, so reset r.electionElapsed.
    r->electionElapsed = 0;
    r->leadTransferee = leadTransferee;
    if (pr->Match == co_await _eo_package::raftLog::lastIndex(r->raftLog)) {
      raft::sendTimeoutNow(r, leadTransferee);
      r->logger.Infof("%x sends MsgTimeoutNow to %x immediately as %x already has up-to-date log"s,
        slice<any>::of({r->id, leadTransferee, leadTransferee}));
    } else {
      co_await raft::sendAppend(r, leadTransferee);
    }
  }
  co_return nullptr;
}

// stepCandidate is shared by StateCandidate and StatePreCandidate; the difference is
// whether they respond to MsgVoteResp or MsgPreVoteResp.
auto stepCandidate(ptr<raft> r, ptr<pb::Message> m) -> func<error> {
  // Only handle vote responses corresponding to our candidacy (while in
  // StateCandidate, we may get stale MsgPreVoteResp messages in this term from
  // our pre-candidate state).
  pb::MessageType myVoteRespType{};
  if (r->state == StatePreCandidate) {
    myVoteRespType = pb::MsgPreVoteResp;
  } else {
    myVoteRespType = pb::MsgVoteResp;
  }
  if (auto _eo_switch = pb::Message::GetType(m); _eo_switch == pb::MsgProp) {
    r->logger.Infof("%x no leader at term %d; dropping proposal"s, slice<any>::of({r->id, r->Term}));
    co_return ErrProposalDropped;
  } else if (_eo_switch == pb::MsgApp) {
    auto _eo_call_0 = pb::Message::GetTerm(m);
    auto _eo_call_1 = pb::Message::GetFrom(m);
    co_await raft::becomeFollower(r, _eo_call_0, _eo_call_1); // always m.Term == r.Term
    co_await raft::handleAppendEntries(r, m);
  } else if (_eo_switch == pb::MsgHeartbeat) {
    auto _eo_call_2 = pb::Message::GetTerm(m);
    auto _eo_call_3 = pb::Message::GetFrom(m);
    co_await raft::becomeFollower(r, _eo_call_2, _eo_call_3); // always m.Term == r.Term
    co_await raft::handleHeartbeat(r, m);
  } else if (_eo_switch == pb::MsgSnap) {
    auto _eo_call_4 = pb::Message::GetTerm(m);
    auto _eo_call_5 = pb::Message::GetFrom(m);
    co_await raft::becomeFollower(r, _eo_call_4, _eo_call_5); // always m.Term == r.Term
    co_await raft::handleSnapshot(r, m);
  } else if (_eo_switch == myVoteRespType) {
    auto _eo_call_6 = pb::Message::GetFrom(m);
    auto _eo_call_7 = pb::Message::GetType(m);
    auto _eo_call_8 = pb::Message::GetReject(m);
    auto [gr, rj, res] = raft::poll(r, _eo_call_6, _eo_call_7, !_eo_call_8);
    auto _eo_call_9 = pb::Message::GetType(m);
    r->logger.Infof("%x has received %d %s votes and %d vote rejections"s, slice<any>::of({r->id, gr, _eo_call_9, rj}));
    if (auto _eo_switch = res; _eo_switch == quorum::VoteWon) {
      if (r->state == StatePreCandidate) {
        co_await raft::campaign(r, campaignElection);
      } else {
        co_await raft::becomeLeader(r);
        co_await raft::bcastAppend(r);
      }
    } else if (_eo_switch == quorum::VoteLost) {
      // pb.MsgPreVoteResp contains future term of pre-candidate
      // m.Term > r.Term; reuse r.Term
      co_await raft::becomeFollower(r, r->Term, None);
    }
  } else if (_eo_switch == pb::MsgTimeoutNow) {
    auto _eo_call_10 = pb::Message::GetFrom(m);
    r->logger.Debugf("%x [term %d state %v] ignored MsgTimeoutNow from %x"s,
      slice<any>::of({r->id, r->Term, r->state, _eo_call_10}));
  }
  co_return nullptr;
}

auto stepFollower(ptr<raft> r, ptr<pb::Message> m) -> func<error> {
  if (auto _eo_switch = pb::Message::GetType(m); _eo_switch == pb::MsgProp) {
    if (r->lead == None) {
      r->logger.Infof("%x no leader at term %d; dropping proposal"s, slice<any>::of({r->id, r->Term}));
      co_return ErrProposalDropped;
    } else if (r->disableProposalForwarding) {
      r->logger.Infof("%x not forwarding to leader %x at term %d; dropping proposal"s,
        slice<any>::of({r->id, r->lead, r->Term}));
      co_return ErrProposalDropped;
    }
    m->To = New<uint64_t>(r->lead);
    raft::send(r, m);
  } else if (_eo_switch == pb::MsgApp) {
    r->electionElapsed = 0;
    r->lead = pb::Message::GetFrom(m);
    co_await raft::handleAppendEntries(r, m);
  } else if (_eo_switch == pb::MsgHeartbeat) {
    r->electionElapsed = 0;
    r->lead = pb::Message::GetFrom(m);
    co_await raft::handleHeartbeat(r, m);
  } else if (_eo_switch == pb::MsgSnap) {
    r->electionElapsed = 0;
    r->lead = pb::Message::GetFrom(m);
    co_await raft::handleSnapshot(r, m);
  } else if (_eo_switch == pb::MsgTransferLeader) {
    if (r->lead == None) {
      r->logger.Infof("%x no leader at term %d; dropping leader transfer msg"s, slice<any>::of({r->id, r->Term}));
      co_return nullptr;
    }
    m->To = New<uint64_t>(r->lead);
    raft::send(r, m);
  } else if (_eo_switch == pb::MsgForgetLeader) {
    if (r->readOnly->option == ReadOnlyLeaseBased) {
      r->logger.Error(slice<any>::of({"ignoring MsgForgetLeader due to ReadOnlyLeaseBased"s}));
      co_return nullptr;
    }
    if (r->lead != None) {
      r->logger.Infof("%x forgetting leader %x at term %d"s, slice<any>::of({r->id, r->lead, r->Term}));
      r->lead = None;
    }
  } else if (_eo_switch == pb::MsgTimeoutNow) {
    auto _eo_call_0 = pb::Message::GetFrom(m);
    r->logger.Infof("%x [term %d] received MsgTimeoutNow from %x and starts an election to get leadership."s,
      slice<any>::of({r->id, r->Term, _eo_call_0}));
    // Leadership transfers never use pre-vote even if r.preVote is true; we
    // know we are not recovering from a partition so there is no need for the
    // extra round trip.
    co_await raft::hup(r, campaignTransfer);
  } else if (_eo_switch == pb::MsgReadIndex) {
    if (r->lead == None) {
      r->logger.Infof("%x no leader at term %d; dropping index reading msg"s, slice<any>::of({r->id, r->Term}));
      co_return nullptr;
    }
    m->To = New<uint64_t>(r->lead);
    raft::send(r, m);
  } else if (_eo_switch == pb::MsgReadIndexResp) {
    auto _eo_call_1 = pb::Message::GetEntries(m);
    if (eo::len(_eo_call_1) != 1) {
      auto _eo_call_2 = pb::Message::GetFrom(m);
      auto _eo_call_3 = pb::Message::GetEntries(m);
      r->logger.Errorf("%x invalid format of MsgReadIndexResp from %x, entries count: %d"s,
        slice<any>::of({r->id, _eo_call_2, eo::len(_eo_call_3)}));
      co_return nullptr;
    }
    auto _eo_call_4 = pb::Message::GetIndex(m);
    auto _eo_call_5 = pb::Message::GetEntries(m);
    auto _eo_call_6 = pb::Entry::GetData(eo::at(_eo_call_5, 0));
    r->readStates = eo::append(r->readStates, {ReadState{.Index = _eo_call_4, .RequestCtx = _eo_call_6}});
  }
  co_return nullptr;
}

// logSliceFromMsgApp extracts the appended logSlice from a MsgApp message.
auto logSliceFromMsgApp(ptr<pb::Message> m) -> logSlice {
  // TODO(pav-kv): consider also validating the logSlice here.
  return logSlice{
    .term = pb::Message::GetTerm(m),
    .prev = entryID{.term = pb::Message::GetLogTerm(m), .index = pb::Message::GetIndex(m)},
    .entries = pb::Message::GetEntries(m),
  };
}

auto raft::handleAppendEntries(ptr<raft> r, ptr<pb::Message> m) -> func<> {
  // TODO(pav-kv): construct logSlice up the stack next to receiving the
  // message, and validate it before taking any action (e.g. bumping term).
  auto a = logSliceFromMsgApp(m);

  if (a.prev.index < r->raftLog->committed) {
    auto _eo_call_0 = pb::MessageType::Enum(pb::MsgAppResp);
    raft::send(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_0, .To = m->From, .Index = New<uint64_t>(r->raftLog->committed)}));
    co_return;
  }
  if (auto [mlastIndex, ok] = co_await _eo_package::raftLog::maybeAppend(r->raftLog, a, pb::Message::GetCommit(m));
      ok) {
    auto _eo_call_1 = pb::MessageType::Enum(pb::MsgAppResp);
    raft::send(r, New<pb::Message>(pb::Message{.Type = _eo_call_1, .To = m->From, .Index = New<uint64_t>(mlastIndex)}));
    co_return;
  }
  auto _eo_call_2 = pb::Message::GetIndex(m);
  auto _eo_call_3 = co_await _eo_package::raftLog::term(r->raftLog, _eo_call_2);
  auto _eo_call_4 = std::apply(
    [&](uint64_t _eo_arg_0, error _eo_arg_1) {
      return _eo_package::raftLog::zeroTermOnOutOfBounds(r->raftLog, _eo_arg_0, _eo_arg_1);
    },
    _eo_call_3);
  auto _eo_call_5 = pb::Message::GetIndex(m);
  auto _eo_call_6 = pb::Message::GetLogTerm(m);
  auto _eo_call_7 = pb::Message::GetIndex(m);
  auto _eo_call_8 = pb::Message::GetFrom(m);
  r->logger.Debugf("%x [logterm: %d, index: %d] rejected MsgApp [logterm: %d, index: %d] from %x"s,
    slice<any>::of({r->id, _eo_call_4, _eo_call_5, _eo_call_6, _eo_call_7, _eo_call_8}));

  // Our log does not match the leader's at index m.Index. Return a hint to the
  // leader - a guess on the maximal (index, term) at which the logs match. Do
  // this by searching through the follower's log for the maximum (index, term)
  // pair with a term <= the MsgApp's LogTerm and an index <= the MsgApp's
  // Index. This can help skip all indexes in the follower's uncommitted tail
  // with terms greater than the MsgApp's LogTerm.
  //
  // See the other caller for findConflictByTerm (in stepLeader) for a much more
  // detailed explanation of this mechanism.

  // NB: m.Index >= raftLog.committed by now (see the early return above), and
  // raftLog.lastIndex() >= raftLog.committed by invariant, so min of the two is
  // also >= raftLog.committed. Hence, the findConflictByTerm argument is within
  // the valid interval, which then will return a valid (index, term) pair with
  // a non-zero term (unless the log is empty). However, it is safe to send a zero
  // LogTerm in this response in any case, so we don't verify it here.
  auto _eo_call_9 = pb::Message::GetIndex(m);
  auto _eo_call_10 = co_await _eo_package::raftLog::lastIndex(r->raftLog);
  auto hintIndex = eo::min(_eo_call_9, _eo_call_10);
  uint64_t hintTerm{};
  std::tie(hintIndex, hintTerm) =
    co_await _eo_package::raftLog::findConflictByTerm(r->raftLog, hintIndex, pb::Message::GetLogTerm(m));
  auto _eo_call_11 = pb::MessageType::Enum(pb::MsgAppResp);
  auto _eo_call_12 = pb::Message::GetIndex(m);
  raft::send(r,
    New<pb::Message>(pb::Message{
      .Type = _eo_call_11,
      .To = m->From,
      .LogTerm = New<uint64_t>(hintTerm),
      .Index = New<uint64_t>(_eo_call_12),
      .Reject = New<bool>(true),
      .RejectHint = New<uint64_t>(hintIndex),
    }));
}

auto raft::handleHeartbeat(ptr<raft> r, ptr<pb::Message> m) -> func<> {
  co_await _eo_package::raftLog::commitTo(r->raftLog, pb::Message::GetCommit(m));
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHeartbeatResp);
  auto _eo_call_1 = pb::Message::GetContext(m);
  raft::send(r, New<pb::Message>(pb::Message{.Type = _eo_call_0, .To = m->From, .Context = _eo_call_1}));
}

auto raft::handleSnapshot(ptr<raft> r, ptr<pb::Message> m) -> func<> {
  // MsgSnap messages should always carry a non-nil Snapshot, but err on the
  // side of safety and treat a nil Snapshot as a zero-valued Snapshot.
  auto s = pb::Message::GetSnapshot(m);
  s = pb::EnsureSnapshot(s);
  auto sindex = pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(s));
  auto sterm = pb::SnapshotMetadata::GetTerm(pb::Snapshot::GetMetadata(s));
  if (co_await raft::restore(r, s)) {
    r->logger.Infof("%x [commit: %d] restored snapshot [index: %d, term: %d]"s,
      slice<any>::of({r->id, r->raftLog->committed, sindex, sterm}));
    auto _eo_call_0 = pb::MessageType::Enum(pb::MsgAppResp);
    auto _eo_call_1 = co_await _eo_package::raftLog::lastIndex(r->raftLog);
    raft::send(r, New<pb::Message>(pb::Message{.Type = _eo_call_0, .To = m->From, .Index = New<uint64_t>(_eo_call_1)}));
  } else {
    r->logger.Infof("%x [commit: %d] ignored snapshot [index: %d, term: %d]"s,
      slice<any>::of({r->id, r->raftLog->committed, sindex, sterm}));
    auto _eo_call_2 = pb::MessageType::Enum(pb::MsgAppResp);
    raft::send(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_2, .To = m->From, .Index = New<uint64_t>(r->raftLog->committed)}));
  }
}

// restore recovers the state machine from a snapshot. It restores the log and the
// configuration of state machine. If this method returns false, the snapshot was
// ignored, either because it was obsolete or because of an error.
auto raft::restore(ptr<raft> r, ptr<pb::Snapshot> s) -> func<bool> {
  if (pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(s)) <= r->raftLog->committed) {
    co_return false;
  }
  if (r->state != StateFollower) {
    // This is defense-in-depth: if the leader somehow ended up applying a
    // snapshot, it could move into a new term without moving into a
    // follower state. This should never fire, but if it did, we'd have
    // prevented damage by returning early, so log only a loud warning.
    //
    // At the time of writing, the instance is guaranteed to be in follower
    // state when this method is called.
    r->logger.Warningf("%x attempted to restore snapshot as leader; should never happen"s, slice<any>::of({r->id}));
    co_await raft::becomeFollower(r, r->Term + 1, None);
    co_return false;
  }

  // More defense-in-depth: throw away snapshot if recipient is not in the
  // config. This shouldn't ever happen (at the time of writing) but lots of
  // code here and there assumes that r.id is in the progress tracker.
  auto found = false;
  auto cs = pb::SnapshotMetadata::GetConfState(pb::Snapshot::GetMetadata(s));
  cs = pb::EnsureConfState(cs);

  for (auto [_eo_range_key, set] : eo::range(slice<slice<uint64_t>>::of({
         cs->Voters,
         cs->Learners,
         cs->VotersOutgoing,
         // `LearnersNext` doesn't need to be checked. According to the rules, if a peer in
         // `LearnersNext`, it has to be in `VotersOutgoing`.
       }))) {
    for (auto [_eo_range_key, id] : eo::range(set)) {
      if (id == r->id) {
        found = true;
        break;
      }
    }
    if (found) {
      break;
    }
  }
  if (!found) {
    r->logger.Warningf("%x attempted to restore snapshot but it is not in the ConfState %v; should never happen"s,
      slice<any>::of({r->id, cs}));
    co_return false;
  }

  // Now go ahead and actually restore.

  auto id = entryID{.term = pb::SnapshotMetadata::GetTerm(pb::Snapshot::GetMetadata(s)),
    .index = pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(s))};
  if (co_await _eo_package::raftLog::matchTerm(r->raftLog, id)) {
    // TODO(pav-kv): can print %+v of the id, but it will change the format.
    auto last = co_await _eo_package::raftLog::lastEntryID(r->raftLog);
    r->logger.Infof(
      "%x [commit: %d, lastindex: %d, lastterm: %d] fast-forwarded commit to snapshot [index: %d, term: %d]"s,
      slice<any>::of({r->id, r->raftLog->committed, last.index, last.term, id.index, id.term}));
    co_await _eo_package::raftLog::commitTo(r->raftLog, pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(s)));
    co_return false;
  }

  _eo_package::raftLog::restore(r->raftLog, s);

  // Reset the configuration and add the (potentially updated) peers in anew.
  r->trk = tracker::MakeProgressTracker(r->trk.MaxInflight, r->trk.MaxInflightBytes);
  auto [cfg, trk, err] = confchange::Restore(
    confchange::Changer{
      .Tracker = r->trk,
      .LastIndex = co_await _eo_package::raftLog::lastIndex(r->raftLog),
    },
    cs);

  if (err != nullptr) {
    // This should never happen. Either there's a bug in our config change
    // handling or the client corrupted the conf change.
    panic(fmt::Sprintf("unable to restore config %+v: %s"s, cs, err));
  }

  assertConfStatesEquivalent(r->logger, cs, co_await raft::switchToConfig(r, cfg, trk));

  auto last = co_await _eo_package::raftLog::lastEntryID(r->raftLog);
  r->logger.Infof("%x [commit: %d, lastindex: %d, lastterm: %d] restored snapshot [index: %d, term: %d]"s,
    slice<any>::of({r->id, r->raftLog->committed, last.index, last.term, id.index, id.term}));
  co_return true;
}

// promotable indicates whether state machine can be promoted to leader,
// which is true when its own id is in progress list.
auto raft::promotable(ptr<raft> r) -> bool {
  auto pr = eo::map_get(r->trk.Progress, r->id);
  return pr != nullptr && !pr->IsLearner && !_eo_package::raftLog::hasNextOrInProgressSnapshot(r->raftLog);
}

auto raft::applyConfChange(ptr<raft> r, ptr<pb::ConfChangeV2> cc) -> func<ptr<pb::ConfState>> {
  auto [cfg, trk, err] = co_await [=]() mutable -> func<std::tuple<tracker::Config, tracker::ProgressMap, error>> {
    auto changer = confchange::Changer{
      .Tracker = r->trk,
      .LastIndex = co_await _eo_package::raftLog::lastIndex(r->raftLog),
    };
    if (pb::ConfChangeV2::LeaveJoint(cc)) {
      co_return confchange::Changer::LeaveJoint(changer);
    } else if (auto [autoLeave, ok] = pb::ConfChangeV2::EnterJoint(cc); ok) {
      co_return confchange::Changer::EnterJoint(changer, autoLeave, cc->Changes);
    }
    co_return confchange::Changer::Simple(changer, cc->Changes);
  }();

  if (err != nullptr) {
    // TODO(tbg): return the error to the caller.
    panic(err);
  }

  co_return co_await raft::switchToConfig(r, cfg, trk);
}

// switchToConfig reconfigures this node to use the provided configuration. It
// updates the in-memory state and, when necessary, carries out additional
// actions such as reacting to the removal of nodes or changed quorum
// requirements.
//
// The inputs usually result from restoring a ConfState or applying a ConfChange.
auto raft::switchToConfig(ptr<raft> r, tracker::Config cfg, tracker::ProgressMap trk) -> func<ptr<pb::ConfState>> {
  traceConfChangeEvent(cfg, r);

  r->trk.Config = cfg;
  r->trk.Progress = trk;

  r->logger.Infof("%x switched to configuration %s"s, slice<any>::of({r->id, r->trk.Config}));
  auto cs = tracker::ProgressTracker::ConfState(ptr(r, &r->trk));
  auto [pr, ok] = eo::map_get_ok(r->trk.Progress, r->id);

  // Update whether the node itself is a learner, resetting to false when the
  // node is removed.
  r->isLearner = ok && pr->IsLearner;

  if ((!ok || r->isLearner) && r->state == StateLeader) {
    // This node is leader and was removed or demoted, step down if requested.
    //
    // We prevent demotions at the time writing but hypothetically we handle
    // them the same way as removing the leader.
    //
    // TODO(tbg): ask follower with largest Match to TimeoutNow (to avoid
    // interruption). This might still drop some proposals but it's better than
    // nothing.
    if (r->stepDownOnRemoval) {
      co_await raft::becomeFollower(r, r->Term, None);
    }
    co_return cs;
  }

  // The remaining steps only make sense if this node is the leader and there
  // are other nodes.
  if (r->state != StateLeader || eo::len(cs->Voters) == 0) {
    co_return cs;
  }

  if (co_await raft::maybeCommit(r)) {
    // If the configuration change means that more entries are committed now,
    // broadcast/append to everyone in the updated config.
    co_await raft::bcastAppend(r);
  } else {
    // Otherwise, still probe the newly added replicas; there's no reason to
    // let them wait out a heartbeat interval (or the next incoming
    // proposal).
    co_await tracker::ProgressTracker::Visit(ptr(r, &r->trk),
      [=](uint64_t id, ptr<tracker::Progress> _eo_arg_1) mutable -> func<> {
        if (id == r->id) {
          co_return;
        }
        co_await raft::maybeSendAppend(r, id, false /* sendIfEmpty */);
      });
  }
  // If the leadTransferee was removed or demoted, abort the leadership transfer.
  auto _eo_call_0 = quorum::JointConfig::IDs(r->trk.Config.Voters);
  if (auto tOK = eo::map_get_ok(_eo_call_0, r->leadTransferee).second; !tOK && r->leadTransferee != 0) {
    raft::abortLeaderTransfer(r);
  }

  co_return cs;
}

auto raft::loadState(ptr<raft> r, ptr<pb::HardState> state) -> func<> {
  auto _eo_call_0 = pb::HardState::GetCommit(state) < r->raftLog->committed;
  if (!_eo_call_0) {
    auto _eo_call_1 = pb::HardState::GetCommit(state);
    auto _eo_call_2 = co_await _eo_package::raftLog::lastIndex(r->raftLog);
    _eo_call_0 = _eo_call_1 > _eo_call_2;
  }
  if (_eo_call_0) {
    auto _eo_call_3 = pb::HardState::GetCommit(state);
    auto _eo_call_4 = co_await _eo_package::raftLog::lastIndex(r->raftLog);
    r->logger.Panicf("%x state.commit %d is out of range [%d, %d]"s,
      slice<any>::of({r->id, _eo_call_3, r->raftLog->committed, _eo_call_4}));
  }
  r->raftLog->committed = pb::HardState::GetCommit(state);
  r->Term = pb::HardState::GetTerm(state);
  r->Vote = pb::HardState::GetVote(state);
}

// pastElectionTimeout returns true if r.electionElapsed is greater
// than or equal to the randomized election timeout in
// [electiontimeout, 2 * electiontimeout - 1].
auto raft::pastElectionTimeout(ptr<raft> r) -> bool {
  return r->electionElapsed >= r->randomizedElectionTimeout;
}

void raft::resetRandomizedElectionTimeout(ptr<raft> r) {
  r->randomizedElectionTimeout = r->electionTimeout + lockedRand::Intn(globalRand, r->electionTimeout);
}

void raft::sendTimeoutNow(ptr<raft> r, uint64_t to) {
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgTimeoutNow);
  raft::send(r, New<pb::Message>(pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(to)}));
}

void raft::abortLeaderTransfer(ptr<raft> r) {
  r->leadTransferee = None;
}

// committedEntryInCurrentTerm return true if the peer has committed an entry in its term.
auto raft::committedEntryInCurrentTerm(ptr<raft> r) -> func<bool> {
  // NB: r.Term is never 0 on a leader, so if zeroTermOnOutOfBounds returns 0,
  // we won't see it as a match with r.Term.
  auto _eo_call_0 = co_await _eo_package::raftLog::term(r->raftLog, r->raftLog->committed);
  co_return std::apply(
    [&](uint64_t _eo_arg_0, error _eo_arg_1) {
      return _eo_package::raftLog::zeroTermOnOutOfBounds(r->raftLog, _eo_arg_0, _eo_arg_1);
    },
    _eo_call_0) == r->Term;
}

// responseToReadIndexReq constructs a response for `req`. If `req` comes from the peer
// itself, a blank value will be returned.
auto raft::responseToReadIndexReq(ptr<raft> r, ptr<pb::Message> req, uint64_t readIndex) -> ptr<pb::Message> {
  if (pb::Message::GetFrom(req) == None || pb::Message::GetFrom(req) == r->id) {
    auto _eo_call_0 = pb::Message::GetEntries(req);
    auto _eo_call_1 = pb::Entry::GetData(eo::at(_eo_call_0, 0));
    r->readStates = eo::append(r->readStates,
      {ReadState{
        .Index = readIndex,
        .RequestCtx = _eo_call_1,
      }});
    return New<pb::Message>(pb::Message{});
  }
  return New<pb::Message>(pb::Message{
    .Type = pb::MessageType::Enum(pb::MsgReadIndexResp),
    .To = req->From,
    .Index = New<uint64_t>(readIndex),
    .Entries = pb::Message::GetEntries(req),
  });
}

// increaseUncommittedSize computes the size of the proposed entries and
// determines whether they would push leader over its maxUncommittedSize limit.
// If the new entries would exceed the limit, the method returns false. If not,
// the increase in uncommitted entry size is recorded and the method returns
// true.
//
// Empty payloads are never refused. This is used both for appending an empty
// entry at a new leader's term, as well as leaving a joint configuration.
auto raft::increaseUncommittedSize(ptr<raft> r, slice<ptr<pb::Entry>> ents) -> bool {
  auto s = payloadsSize(ents);
  if (r->uncommittedSize > entryPayloadSize{0} && s > entryPayloadSize{0} &&
    r->uncommittedSize + s > r->maxUncommittedSize) {
    // If the uncommitted tail of the Raft log is empty, allow any size
    // proposal. Otherwise, limit the size of the uncommitted tail of the
    // log and drop any proposal that would push the size over the limit.
    // Note the added requirement s>0 which is used to make sure that
    // appending single empty entries to the log always succeeds, used both
    // for replicating a new leader's initial empty entry, and for
    // auto-leaving joint configurations.
    return false;
  }
  r->uncommittedSize += s;
  return true;
}

// reduceUncommittedSize accounts for the newly committed entries by decreasing
// the uncommitted entry size limit.
void raft::reduceUncommittedSize(ptr<raft> r, entryPayloadSize s) {
  if (s > r->uncommittedSize) {
    // uncommittedSize may underestimate the size of the uncommitted Raft
    // log tail but will never overestimate it. Saturate at 0 instead of
    // allowing overflow.
    r->uncommittedSize = entryPayloadSize{0};
  } else {
    r->uncommittedSize -= s;
  }
}

auto releasePendingReadIndexMessages(ptr<raft> r) -> func<> {
  if (eo::len(r->pendingReadIndexMessages) == 0) {
    // Fast path for the common case to avoid a call to storage.LastIndex()
    // via committedEntryInCurrentTerm.
    co_return;
  }
  if (!co_await raft::committedEntryInCurrentTerm(r)) {
    r->logger.Error(
      slice<any>::of({"pending MsgReadIndex should be released only after first commit in current term"s}));
    co_return;
  }

  auto msgs = r->pendingReadIndexMessages;
  r->pendingReadIndexMessages = nullptr;

  for (auto [_eo_range_key, m] : eo::range(msgs)) {
    co_await sendMsgReadIndexResponse(r, m);
  }
}

auto sendMsgReadIndexResponse(ptr<raft> r, ptr<pb::Message> m) -> func<> {
  // thinking: use an internally defined context instead of the user given context.
  // We can express this in terms of the term and index instead of a user-supplied value.
  // This would allow multiple reads to piggyback on the same message.
  if (auto _eo_switch = r->readOnly->option; _eo_switch == ReadOnlySafe) {
    // If more than the local vote is needed, go through a full broadcast.
    _eo_package::readOnly::addRequest(r->readOnly, r->raftLog->committed, m);
    // The local node automatically acks the request.
    _eo_package::readOnly::recvAck(r->readOnly, r->id, _eo_package::readOnly::heartbeatCtx(r->readOnly));
    co_await raft::bcastHeartbeat(r);
  } else if (_eo_switch == ReadOnlyLeaseBased) {
    if (auto resp = raft::responseToReadIndexReq(r, m, r->raftLog->committed); pb::Message::GetTo(resp) != None) {
      raft::send(r, resp);
    }
  }
}

} // namespace go_etcd_io_raft_v3
