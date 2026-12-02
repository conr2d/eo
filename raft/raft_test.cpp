//@L raft_test.go:1
#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

// requireEqualEntries asserts that two entry slices are semantically equal,
// comparing field values via proto.Equal to avoid false failures from internal
// protobuf metadata fields (e.g. atomicMessageInfo) that differ between
// entries created as struct literals and those returned by proto operations.
void requireEqualEntries(
  testing::TB t, slice<ptr<pb::Entry>> expected, slice<ptr<pb::Entry>> actual, slice<any> msgAndArgs) {
  t.Helper();
  require::Len(t, actual, eo::len(expected), msgAndArgs);
  for (auto i : eo::range(eo::len(expected))) {
    auto _eo_call_0 = proto::Equal(eo::at(expected, i), eo::at(actual, i));
    require::True(t,
      _eo_call_0,
      slice<any>::of({"entry %d mismatch: expected %v, got %v"s, i, eo::at(expected, i), eo::at(actual, i)}));
  }
}

// assertEqualMessages asserts that two message slices are semantically equal,
// using proto.Equal to avoid false failures from atomicMessageInfo in embedded
// entry fields.
void assertEqualMessages(
  testing::TB t, slice<ptr<pb::Message>> expected, slice<ptr<pb::Message>> actual, slice<any> msgAndArgs) {
  t.Helper();
  assert::Len(t, actual, eo::len(expected), msgAndArgs);
  auto n = eo::len(expected);
  if (eo::len(actual) < n) {
    n = eo::len(actual);
  }
  for (auto i = int64_t{0}; i < n; i++) {
    auto _eo_call_0 = proto::Equal(eo::at(expected, i), eo::at(actual, i));
    assert::True(t,
      _eo_call_0,
      slice<any>::of({"message %d mismatch: expected %v, got %v"s, i, eo::at(expected, i), eo::at(actual, i)}));
  }
}

// requireEqualReady asserts that two Ready values are semantically equal,
// comparing protobuf message fields (Entries, CommittedEntries, Messages)
// via proto.Equal to avoid atomicMessageInfo false failures.
void requireEqualReady(testing::TB t, Ready expected, Ready actual) {
  t.Helper();
  requireEqualEntries(t, expected.Entries, actual.Entries, nullptr);
  requireEqualEntries(t, expected.CommittedEntries, actual.CommittedEntries, nullptr);
  assertEqualMessages(t, expected.Messages, actual.Messages, nullptr);
  auto exp = expected;
  exp.Entries = nullptr;
  exp.CommittedEntries = nullptr;
  exp.Messages = nullptr;
  auto act = actual;
  act.Entries = nullptr;
  act.CommittedEntries = nullptr;
  act.Messages = nullptr;
  require::Equal(t, exp, act, nullptr);
}

// nextEnts returns the appliable entries and updates the applied index.
auto nextEnts(ptr<raft> r, ptr<MemoryStorage> s) -> func<slice<ptr<pb::Entry>>> {
  slice<ptr<pb::Entry>> ents{};
  // Append unstable entries.
  co_await MemoryStorage::Append(s, raftLog::nextUnstableEnts(r->raftLog));
  raftLog::stableTo(r->raftLog, co_await raftLog::lastEntryID(r->raftLog));

  // Run post-append steps.
  co_await raft::advanceMessagesAfterAppend(r);

  // Return committed entries.
  ents = co_await raftLog::nextCommittedEnts(r->raftLog, true);
  raftLog::appliedTo(r->raftLog, r->raftLog->committed, entryEncodingSize{0} /* size */);
  co_return ents;
}

auto mustAppendEntry(ptr<raft> r, slice<ptr<pb::Entry>> ents) -> func<> {
  if (!co_await raft::appendEntry(r, ents)) {
    panic("entry unexpectedly dropped"s);
  }
}

auto raft::readMessages(ptr<raft> r) -> func<slice<ptr<pb::Message>>> {
  co_await raft::advanceMessagesAfterAppend(r);
  auto msgs = r->msgs;
  r->msgs = nullptr;
  co_return msgs;
}

auto raft::advanceMessagesAfterAppend(ptr<raft> r) -> func<> {
  for (;;) {
    auto msgs = raft::takeMessagesAfterAppend(r);
    if (eo::len(msgs) == 0) {
      break;
    }
    co_await raft::stepOrSend(r, msgs);
  }
}

auto raft::takeMessagesAfterAppend(ptr<raft> r) -> slice<ptr<pb::Message>> {
  auto msgs = r->msgsAfterAppend;
  r->msgsAfterAppend = nullptr;
  return msgs;
}

auto raft::stepOrSend(ptr<raft> r, slice<ptr<pb::Message>> msgs) -> func<error> {
  for (auto [_eo_range_key, m] : eo::range(msgs)) {
    if (pb::Message::GetTo(m) == r->id) {
      if (auto err = co_await raft::Step(r, m); err != nullptr) {
        co_return err;
      }
    } else {
      r->msgs = eo::append(r->msgs, {m});
    }
  }
  co_return nullptr;
}

//@L raft_test.go:142
auto TestProgressLeader(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 5, 1, s);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);
  tracker::Progress::BecomeReplicate(eo::map_get(r->trk.Progress, 2));

  // Send proposals to r1. The first 5 entries should be queued in the unstable log.
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgProp);
  auto propMsg = New<pb::Message>(pb::Message{.Type = _eo_call_1,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("foo"s)})})});
  for (auto i = int64_t{0}; i < 5; i++) {
    auto _eo_call_2 = co_await raft::Step(r, propMsg);
    require::NoError(t, _eo_call_2, slice<any>::of({"#%d"s, i}));
  }

  require::Zero(t, eo::map_get(r->trk.Progress, 1)->Match, nullptr);

  auto ents = raftLog::nextUnstableEnts(r->raftLog);
  require::Len(t, ents, 6, nullptr);
  require::Len(t, pb::Entry::GetData(eo::at(ents, 0)), 0, nullptr);
  auto _eo_call_3 = pb::Entry::GetData(eo::at(ents, 5));
  require::Equal(t, "foo"s, eo::string_from_bytes(_eo_call_3), nullptr);

  co_await raft::advanceMessagesAfterAppend(r);

  require::Equal(t, uint64_t{6}, eo::map_get(r->trk.Progress, 1)->Match, nullptr);
  require::Equal(t, uint64_t{7}, eo::map_get(r->trk.Progress, 1)->Next, nullptr);
}

// TestProgressResumeByHeartbeatResp ensures raft.heartbeat reset progress.paused by heartbeat response.
auto TestProgressResumeByHeartbeatResp(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 5, 1, _eo_call_1);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);

  eo::map_get(r->trk.Progress, 2)->MsgAppFlowPaused = true;

  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgBeat);
  co_await raft::Step(r,
    New<pb::Message>(
      pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})}));
  assert::True(t, eo::map_get(r->trk.Progress, 2)->MsgAppFlowPaused, nullptr);

  tracker::Progress::BecomeReplicate(eo::map_get(r->trk.Progress, 2));
  assert::False(t, eo::map_get(r->trk.Progress, 2)->MsgAppFlowPaused, nullptr);
  eo::map_get(r->trk.Progress, 2)->MsgAppFlowPaused = true;
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgHeartbeatResp);
  co_await raft::Step(r,
    New<pb::Message>(
      pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{2})}));
  assert::False(t, eo::map_get(r->trk.Progress, 2)->MsgAppFlowPaused, nullptr);
}

auto TestProgressPaused(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 5, 1, _eo_call_1);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
  co_await raft::Step(r,
    New<pb::Message>(pb::Message{.Type = _eo_call_2,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = _eo_list_0}));
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_1 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
  co_await raft::Step(r,
    New<pb::Message>(pb::Message{.Type = _eo_call_3,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = _eo_list_1}));
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_2 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
  co_await raft::Step(r,
    New<pb::Message>(pb::Message{.Type = _eo_call_4,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = _eo_list_2}));

  auto ms = co_await raft::readMessages(r);
  assert::Len(t, ms, 1, nullptr);
}

auto TestProgressFlowControl(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto cfg = newTestConfig(1, 5, 1, _eo_call_1);
  cfg->MaxInflightMsgs = 3;
  cfg->MaxSizePerMsg = 2048;
  cfg->MaxInflightBytes = 9000; // A little over MaxInflightMsgs * MaxSizePerMsg.
  auto r = co_await newRaft(cfg);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);

  // Throw away all the messages relating to the initial election.
  co_await raft::readMessages(r);

  // While node 2 is in probe state, propose a bunch of entries.
  tracker::Progress::BecomeProbe(eo::map_get(r->trk.Progress, 2));
  auto _eo_call_2 = strings::Repeat("a"s, 1000);
  auto blob = eo::bytes_from_string(_eo_call_2);
  auto _eo_call_3 = strings::Repeat("b"s, 5000);
  auto large = eo::bytes_from_string(_eo_call_3);
  for (auto i = int64_t{0}; i < 22; i++) {
    auto _eo_shadow_blob = blob;
    if (i >= 10 && i < 16) { // Temporarily send large messages.
      _eo_shadow_blob = large;
    }
    auto _eo_call_4 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = _eo_shadow_blob})});
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_4,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{1}),
        .Entries = _eo_list_0}));
  }

  auto ms = co_await raft::readMessages(r);
  // First append has two entries: the empty entry to confirm the
  // election, and the first proposal (only one proposal gets sent
  // because we're in probe state).
  require::Len(t, ms, 1, nullptr);
  require::Equal(t, pb::MsgApp, pb::Message::GetType(eo::at(ms, 0)), nullptr);

  require::Len(t, pb::Message::GetEntries(eo::at(ms, 0)), 2, nullptr);

  auto _eo_call_5 = pb::Message::GetEntries(eo::at(ms, 0));
  auto _eo_call_6 = pb::Entry::GetData(eo::at(_eo_call_5, 0));
  require::Empty(t, _eo_call_6, nullptr);
  auto _eo_call_7 = pb::Message::GetEntries(eo::at(ms, 0));
  auto _eo_call_8 = pb::Entry::GetData(eo::at(_eo_call_7, 1));
  require::Len(t, _eo_call_8, 1000, nullptr);

  auto ackAndVerify = [=](uint64_t index, slice<int64_t> expEntries) mutable -> func<uint64_t> {
    auto _eo_call_9 = pb::MessageType::Enum(pb::MsgAppResp);
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_9,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{2}),
        .Index = New<uint64_t>(index)}));
    auto ms = co_await raft::readMessages(r);
    require::Equal(t, eo::len(expEntries), eo::len(ms), nullptr);

    for (auto [i, m] : eo::range(ms)) {
      auto _eo_call_10 = pb::Message::GetType(m);
      assert::Equal(t, pb::MsgApp, _eo_call_10, slice<any>::of({"#%d"s, i}));
      auto _eo_call_11 = pb::Message::GetEntries(m);
      assert::Len(t, _eo_call_11, eo::at(expEntries, i), slice<any>::of({"#%d"s, i}));
    }
    auto last = pb::Message::GetEntries(eo::at(ms, eo::len(ms) - 1));
    if (eo::len(last) == 0) {
      co_return index;
    }
    co_return pb::Entry::GetIndex(eo::at(last, eo::len(last) - 1));
  };

  // When this append is acked, we change to replicate state and can
  // send multiple messages at once.
  auto _eo_call_12 = pb::Message::GetEntries(eo::at(ms, 0));
  auto _eo_call_13 = pb::Entry::GetIndex(eo::at(_eo_call_12, 1));
  auto _eo_list_1 = slice<int64_t>::of({2, 2, 2});
  auto index = co_await ackAndVerify(_eo_call_13, _eo_list_1);
  // Ack all three of those messages together and get another 3 messages. The
  // third message contains a single large entry, in contrast to 2 before.
  auto _eo_list_2 = slice<int64_t>::of({2, 1, 1});
  index = co_await ackAndVerify(index, _eo_list_2);
  // All subsequent messages contain one large entry, and we cap at 2 messages
  // because it overflows MaxInflightBytes.
  auto _eo_list_3 = slice<int64_t>::of({1, 1});
  index = co_await ackAndVerify(index, _eo_list_3);
  auto _eo_list_4 = slice<int64_t>::of({1, 1});
  index = co_await ackAndVerify(index, _eo_list_4);
  // Start getting small messages again.
  auto _eo_list_5 = slice<int64_t>::of({1, 2, 2});
  index = co_await ackAndVerify(index, _eo_list_5);
  auto _eo_list_6 = slice<int64_t>::of({2});
  co_await ackAndVerify(index, _eo_list_6);
}

auto TestUncommittedEntryLimit(ptr<testing::T> t) -> func<> {
  // Use a relatively large number of entries here to prevent regression of a
  // bug which computed the size before it was fixed. This test would fail
  // with the bug, either because we'd get dropped proposals earlier than we
  // expect them, or because the final tally ends up nonzero. (At the time of
  // writing, the former).
  static constexpr int64_t maxEntries = 1024;
  auto testEntry = New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("testdata"s)});
  auto maxEntrySize = entryPayloadSize{1024u} * payloadSize(testEntry);

  require::Zero(t, payloadSize(New<pb::Entry>(pb::Entry{.Data = nullptr})), nullptr);

  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto cfg = newTestConfig(1, 5, 1, _eo_call_1);
  cfg->MaxUncommittedEntriesSize = uint64_t(maxEntrySize);
  cfg->MaxInflightMsgs = int64_t{2048}; // avoid interference
  auto r = co_await newRaft(cfg);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);
  require::Zero(t, r->uncommittedSize, nullptr);

  // Set the two followers to the replicate state. Commit to tail of log.
  [[maybe_unused]] static constexpr int64_t numFollowers = 2;
  tracker::Progress::BecomeReplicate(eo::map_get(r->trk.Progress, 2));
  tracker::Progress::BecomeReplicate(eo::map_get(r->trk.Progress, 3));
  r->uncommittedSize = entryPayloadSize{0u};

  // Send proposals to r1. The first 5 entries should be appended to the log.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
  auto propMsg = New<pb::Message>(pb::Message{.Type = _eo_call_2,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({testEntry})});
  auto propEnts = eo::make_slice<ptr<pb::Entry>>(maxEntries);
  for (auto i = int64_t{0}; i < maxEntries; i++) {
    auto _eo_call_3 = co_await raft::Step(r, propMsg);
    require::NoError(t, _eo_call_3, slice<any>::of({"#%d"s, i}));
    eo::at(propEnts, i) = testEntry;
  }

  // Send one more proposal to r1. It should be rejected.
  require::Equal(t, ErrProposalDropped, co_await raft::Step(r, propMsg), nullptr);

  // Read messages and reduce the uncommitted size as if we had committed
  // these entries.
  auto ms = co_await raft::readMessages(r);
  require::Len(t, ms, int64_t{2048}, nullptr);
  raft::reduceUncommittedSize(r, payloadsSize(propEnts));
  require::Zero(t, r->uncommittedSize, nullptr);

  // Send a single large proposal to r1. Should be accepted even though it
  // pushes us above the limit because we were beneath it before the proposal.
  propEnts = eo::make_slice<ptr<pb::Entry>>(int64_t{2048});
  for (auto i : eo::range(eo::len(propEnts))) {
    eo::at(propEnts, i) = testEntry;
  }
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgProp);
  auto propMsgLarge = New<pb::Message>(pb::Message{.Type = _eo_call_4,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = propEnts});
  require::NoError(t, co_await raft::Step(r, propMsgLarge), nullptr);

  // Send one more proposal to r1. It should be rejected, again.
  require::Equal(t, ErrProposalDropped, co_await raft::Step(r, propMsg), nullptr);

  // But we can always append an entry with no Data. This is used both for the
  // leader's first empty entry and for auto-transitioning out of joint config
  // states.
  auto _eo_call_5 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})});
  auto _eo_call_6 = co_await raft::Step(r,
    New<pb::Message>(pb::Message{.Type = _eo_call_5,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = _eo_list_0}));
  require::NoError(t, _eo_call_6, nullptr);

  // Read messages and reduce the uncommitted size as if we had committed
  // these entries.
  ms = co_await raft::readMessages(r);
  require::Len(t, ms, int64_t{4}, nullptr);
  raft::reduceUncommittedSize(r, payloadsSize(propEnts));
  require::Zero(t, r->uncommittedSize, nullptr);
}

auto TestLeaderElection(ptr<testing::T> t) -> func<> {
  co_await testLeaderElection(t, false);
}

auto TestLeaderElectionPreVote(ptr<testing::T> t) -> func<> {
  co_await testLeaderElection(t, true);
}

auto testLeaderElection(ptr<testing::T> t, bool preVote) -> func<> {
  fn<void(ptr<Config>)> cfg{};
  auto candState = StateCandidate;
  auto candTerm = uint64_t{1};
  if (preVote) {
    cfg = preVoteConfig;
    // In pre-vote mode, an election that fails to complete
    // leaves the node in pre-candidate state without advancing
    // the term.
    candState = StatePreCandidate;
    candTerm = 0;
  }
  struct _eo_struct_0 {
    ptr<_eo_package::network> network{};
    StateType state{};
    uint64_t expTerm{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto _eo_call_0 = co_await newNetworkWithConfig(cfg, _eo_list_0);
  auto _eo_list_1 = slice<stateMachine>::of({nullptr, nullptr, nopStepper});
  auto _eo_call_1 = co_await newNetworkWithConfig(cfg, _eo_list_1);
  auto _eo_list_2 = slice<stateMachine>::of({nullptr, nopStepper, nopStepper});
  auto _eo_call_2 = co_await newNetworkWithConfig(cfg, _eo_list_2);
  auto _eo_list_3 = slice<stateMachine>::of({nullptr, nopStepper, nopStepper, nullptr});
  auto _eo_call_3 = co_await newNetworkWithConfig(cfg, _eo_list_3);
  auto _eo_list_4 = slice<stateMachine>::of({nullptr, nopStepper, nopStepper, nullptr, nullptr});
  auto _eo_call_4 = co_await newNetworkWithConfig(cfg, _eo_list_4);
  auto _eo_list_5 = slice<uint64_t>::of({1});
  auto _eo_call_5 = co_await entsWithConfig(cfg, _eo_list_5);
  auto _eo_list_6 = slice<uint64_t>::of({1});
  auto _eo_call_6 = co_await entsWithConfig(cfg, _eo_list_6);
  auto _eo_list_7 = slice<uint64_t>::of({1, 1});
  auto _eo_call_7 = co_await entsWithConfig(cfg, _eo_list_7);
  auto _eo_list_8 = slice<stateMachine>::of({nullptr, _eo_call_5, _eo_call_6, _eo_call_7, nullptr});
  auto _eo_call_8 = co_await newNetworkWithConfig(cfg, _eo_list_8);
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{_eo_call_0, StateLeader, 1},
    _eo_struct_0{_eo_call_1, StateLeader, 1},
    _eo_struct_0{_eo_call_2, candState, candTerm},
    _eo_struct_0{_eo_call_3, candState, candTerm},
    _eo_struct_0{_eo_call_4, StateLeader, 1},

    // three logs further along than 0, but in the same term so rejections
    // are returned instead of the votes being ignored.
    _eo_struct_0{_eo_call_8, StateFollower, 1},
  });

  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_9 = pb::MessageType::Enum(pb::MsgHup);
    auto _eo_list_9 = slice<ptr<pb::Message>>::of({New<pb::Message>(
      pb::Message{.Type = _eo_call_9, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
    co_await network::send(tt.network, _eo_list_9);
    auto sm = eo::type_assert<ptr<raft>>(eo::map_get(tt.network->peers, 1));
    assert::Equal(t, tt.state, sm->state, slice<any>::of({"#%d"s, i}));
    assert::Equal(t, tt.expTerm, sm->Term, slice<any>::of({"#%d"s, i}));
  }
}

// TestLearnerElectionTimeout verfies that the leader should not start election even
// when times out.
auto TestLearnerElectionTimeout(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = withLearners(slice<uint64_t>::of({2}));
  auto _eo_call_2 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0, _eo_call_1}));
  auto n1 = co_await newTestLearnerRaft(1, 10, 1, _eo_call_2);
  auto _eo_call_3 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_4 = withLearners(slice<uint64_t>::of({2}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_3, _eo_call_4}));
  auto n2 = co_await newTestLearnerRaft(2, 10, 1, _eo_call_5);

  co_await raft::becomeFollower(n1, 1, None);
  co_await raft::becomeFollower(n2, 1, None);

  // n2 is learner. Learner should not start election even when times out.
  setRandomizedElectionTimeout(n2, n2->electionTimeout);
  for (auto i = int64_t{0}; i < n2->electionTimeout; i++) {
    co_await n2->tick();
  }

  assert::Equal(t, StateFollower, n2->state, nullptr);
}

// TestLearnerPromotion verifies that the learner should not election until
// it is promoted to a normal peer.
auto TestLearnerPromotion(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = withLearners(slice<uint64_t>::of({2}));
  auto _eo_call_2 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0, _eo_call_1}));
  auto n1 = co_await newTestLearnerRaft(1, 10, 1, _eo_call_2);
  auto _eo_call_3 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_4 = withLearners(slice<uint64_t>::of({2}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_3, _eo_call_4}));
  auto n2 = co_await newTestLearnerRaft(2, 10, 1, _eo_call_5);

  co_await raft::becomeFollower(n1, 1, None);
  co_await raft::becomeFollower(n2, 1, None);

  auto _eo_list_0 = slice<stateMachine>::of({n1, n2});
  auto nt = co_await newNetwork(_eo_list_0);

  assert::NotEqual(t, StateLeader, n1->state, nullptr);

  // n1 should become leader
  setRandomizedElectionTimeout(n1, n1->electionTimeout);
  for (auto i = int64_t{0}; i < n1->electionTimeout; i++) {
    co_await n1->tick();
  }
  co_await raft::advanceMessagesAfterAppend(n1);

  assert::Equal(t, StateLeader, n1->state, nullptr);
  assert::Equal(t, StateFollower, n2->state, nullptr);

  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgBeat);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  auto _eo_call_7 = pb::ConfChangeType::Enum(pb::ConfChangeAddNode);
  auto _eo_call_8 =
    pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_7, .NodeId = New<uint64_t>(uint64_t{2})}));
  co_await raft::applyConfChange(n1, _eo_call_8);
  auto _eo_call_9 = pb::ConfChangeType::Enum(pb::ConfChangeAddNode);
  auto _eo_call_10 =
    pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_9, .NodeId = New<uint64_t>(uint64_t{2})}));
  co_await raft::applyConfChange(n2, _eo_call_10);
  assert::False(t, n2->isLearner, nullptr);

  // n2 start election, should become leader
  setRandomizedElectionTimeout(n2, n2->electionTimeout);
  for (auto i = int64_t{0}; i < n2->electionTimeout; i++) {
    co_await n2->tick();
  }
  co_await raft::advanceMessagesAfterAppend(n2);

  auto _eo_call_11 = pb::MessageType::Enum(pb::MsgBeat);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_11, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(nt, _eo_list_2);

  assert::Equal(t, StateFollower, n1->state, nullptr);
  assert::Equal(t, StateLeader, n2->state, nullptr);
}

// TestLearnerCanVote checks that a learner can vote when it receives a valid Vote request.
// See (*raft).Step for why this is necessary and correct behavior.
auto TestLearnerCanVote(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = withLearners(slice<uint64_t>::of({2}));
  auto _eo_call_2 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0, _eo_call_1}));
  auto n2 = co_await newTestLearnerRaft(2, 10, 1, _eo_call_2);

  co_await raft::becomeFollower(n2, 1, None);

  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgVote);
  co_await raft::Step(n2,
    New<pb::Message>(pb::Message{.Type = _eo_call_3,
      .To = New<uint64_t>(uint64_t{2}),
      .From = New<uint64_t>(uint64_t{1}),
      .Term = New<uint64_t>(uint64_t{2}),
      .LogTerm = New<uint64_t>(uint64_t{11}),
      .Index = New<uint64_t>(uint64_t{11})}));

  auto msgs = co_await raft::readMessages(n2);
  require::Len(t, msgs, 1, nullptr);
  require::Equal(t, pb::Message::GetType(eo::at(msgs, 0)), pb::MsgVoteResp, nullptr);
  auto _eo_call_4 = pb::Message::GetReject(eo::at(msgs, 0));
  require::False(t, _eo_call_4, slice<any>::of({"expected learner to not reject vote"s}));
}

auto TestLeaderCycle(ptr<testing::T> t) -> func<> {
  co_await testLeaderCycle(t, false);
}

auto TestLeaderCyclePreVote(ptr<testing::T> t) -> func<> {
  co_await testLeaderCycle(t, true);
}

// testLeaderCycle verifies that each node in a cluster can campaign
// and be elected in turn. This ensures that elections (including
// pre-vote) work when not starting from a clean slate (as they do in
// TestLeaderElection)
auto testLeaderCycle(ptr<testing::T> t, bool preVote) -> func<> {
  fn<void(ptr<Config>)> cfg{};
  if (preVote) {
    cfg = preVoteConfig;
  }
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto n = co_await newNetworkWithConfig(cfg, _eo_list_0);
  for (auto campaignerID = uint64_t{1}; campaignerID <= 3; campaignerID++) {
    auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
    auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
      pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(campaignerID), .From = New<uint64_t>(campaignerID)})});
    co_await network::send(n, _eo_list_1);

    for (auto [_eo_range_key, peer] : eo::range(n->peers)) {
      auto sm = eo::type_assert<ptr<raft>>(peer);
      if (sm->id == campaignerID) {
        assert::Equal(t, StateLeader, sm->state, slice<any>::of({"preVote=%v: campaigning node %d"s, preVote, sm->id}));
      } else {
        assert::Equal(t,
          StateFollower,
          sm->state,
          slice<any>::of({"preVote=%v: campaigning node %d, current node %d"s, preVote, campaignerID, sm->id}));
      }
    }
  }
}

// TestLeaderElectionOverwriteNewerLogs tests a scenario in which a
// newly-elected leader does *not* have the newest (i.e. highest term)
// log entries, and must overwrite higher-term log entries with
// lower-term ones.
auto TestLeaderElectionOverwriteNewerLogs(ptr<testing::T> t) -> func<> {
  co_await testLeaderElectionOverwriteNewerLogs(t, false);
}

auto TestLeaderElectionOverwriteNewerLogsPreVote(ptr<testing::T> t) -> func<> {
  co_await testLeaderElectionOverwriteNewerLogs(t, true);
}

auto testLeaderElectionOverwriteNewerLogs(ptr<testing::T> t, bool preVote) -> func<> {
  fn<void(ptr<Config>)> cfg{};
  if (preVote) {
    cfg = preVoteConfig;
  }
  // This network represents the results of the following sequence of
  // events:
  // - Node 1 won the election in term 1.
  // - Node 1 replicated a log entry to node 2 but died before sending
  //   it to other nodes.
  // - Node 3 won the second election in term 2.
  // - Node 3 wrote an entry to its logs but died without sending it
  //   to any other nodes.
  //
  // At this point, nodes 1, 2, and 3 all have uncommitted entries in
  // their logs and could win an election at term 3. The winner's log
  // entry overwrites the losers'. (TestLeaderSyncFollowerLog tests
  // the case where older log entries are overwritten, so this test
  // focuses on the case where the newer entries are lost).
  auto _eo_list_0 = slice<uint64_t>::of({1});
  auto _eo_call_0 = co_await entsWithConfig(cfg, _eo_list_0); // Node 1: Won first election
  auto _eo_list_1 = slice<uint64_t>::of({1});
  auto _eo_call_1 = co_await entsWithConfig(cfg, _eo_list_1); // Node 2: Got logs from node 1
  auto _eo_list_2 = slice<uint64_t>::of({2});
  auto _eo_call_2 = co_await entsWithConfig(cfg, _eo_list_2); // Node 3: Won second election
  auto _eo_call_3 = co_await votedWithConfig(cfg, 3, 2); // Node 4: Voted but didn't get logs
  auto _eo_call_4 = co_await votedWithConfig(cfg, 3, 2); // Node 5: Voted but didn't get logs
  auto _eo_list_3 = slice<stateMachine>::of({_eo_call_0, _eo_call_1, _eo_call_2, _eo_call_3, _eo_call_4});
  auto n = co_await newNetworkWithConfig(cfg, _eo_list_3);

  // Node 1 campaigns. The election fails because a quorum of nodes
  // know about the election that already happened at term 2. Node 1's
  // term is pushed ahead to 2.
  auto _eo_call_5 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_5, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(n, _eo_list_4);
  auto sm1 = eo::type_assert<ptr<raft>>(eo::map_get(n->peers, 1));
  assert::Equal(t, StateFollower, sm1->state, nullptr);
  assert::Equal(t, uint64_t{2}, sm1->Term, nullptr);

  // Node 1 campaigns again with a higher term. This time it succeeds.
  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_5 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(n, _eo_list_5);
  assert::Equal(t, StateLeader, sm1->state, nullptr);
  assert::Equal(t, uint64_t{3}, sm1->Term, nullptr);

  // Now all nodes agree on a log entry with term 1 at index 1 (and
  // term 3 at index 2).
  for (auto [i, _eo_range_value] : eo::range(n->peers)) {
    auto sm = eo::type_assert<ptr<raft>>(eo::map_get(n->peers, i));
    auto entries = co_await raftLog::allEntries(sm->raftLog);
    require::Len(t, entries, 2, nullptr);
    assert::Equal(t, uint64_t{1}, pb::Entry::GetTerm(eo::at(entries, 0)), nullptr);
    assert::Equal(t, uint64_t{3}, pb::Entry::GetTerm(eo::at(entries, 1)), nullptr);
  }
}

auto TestVoteFromAnyState(ptr<testing::T> t) -> func<> {
  co_await testVoteFromAnyState(t, pb::MsgVote);
}

auto TestPreVoteFromAnyState(ptr<testing::T> t) -> func<> {
  co_await testVoteFromAnyState(t, pb::MsgPreVote);
}

auto testVoteFromAnyState(ptr<testing::T> t, pb::MessageType vt) -> func<> {
  for (auto st = StateType{0u}; st < numStates; st++) {
    auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
    auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
    r->Term = 1;

    if (auto _eo_switch = st; _eo_switch == StateFollower) {
      co_await raft::becomeFollower(r, r->Term, 3);
    } else if (_eo_switch == StatePreCandidate) {
      raft::becomePreCandidate(r);
    } else if (_eo_switch == StateCandidate) {
      co_await raft::becomeCandidate(r);
    } else if (_eo_switch == StateLeader) {
      co_await raft::becomeCandidate(r);
      co_await raft::becomeLeader(r);
    }

    // Note that setting our state above may have advanced r.Term
    // past its initial value.
    auto origTerm = r->Term;
    auto newTerm = r->Term + 1;

    auto _eo_call_2 = pb::MessageType::Enum(vt);
    auto msg = New<pb::Message>(pb::Message{
      .Type = _eo_call_2,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{2}),
      .Term = New<uint64_t>(newTerm),
      .LogTerm = New<uint64_t>(newTerm),
      .Index = New<uint64_t>(uint64_t{42}),
    });
    auto _eo_call_3 = co_await raft::Step(r, msg);
    assert::NoError(t, _eo_call_3, slice<any>::of({"%s,%s"s, vt, st}));
    auto msgs = co_await raft::readMessages(r);
    if (assert::Len(t, msgs, 1, slice<any>::of({"%s,%s"s, vt, st}))) {
      auto resp = eo::at(msgs, 0);
      auto _eo_call_4 = voteRespMsgType(vt);
      auto _eo_call_5 = pb::Message::GetType(resp);
      assert::Equal(t, _eo_call_4, _eo_call_5, slice<any>::of({"%s,%s"s, vt, st}));
      auto _eo_call_6 = pb::Message::GetReject(resp);
      assert::False(t, _eo_call_6, slice<any>::of({"%s,%s"s, vt, st}));
    }

    // If this was a real vote, we reset our state and term.
    if (vt == pb::MsgVote) {
      assert::Equal(t, StateFollower, r->state, slice<any>::of({"%s,%s"s, vt, st}));
      assert::Equal(t, newTerm, r->Term, slice<any>::of({"%s,%s"s, vt, st}));
      assert::Equal(t, uint64_t{2}, r->Vote, slice<any>::of({"%s,%s"s, vt, st}));
    } else {
      // In a prevote, nothing changes.
      assert::Equal(t, st, r->state, slice<any>::of({"%s,%s"s, vt, st}));
      assert::Equal(t, origTerm, r->Term, slice<any>::of({"%s,%s"s, vt, st}));
      // if st == StateFollower or StatePreCandidate, r hasn't voted yet.
      // In StateCandidate or StateLeader, it's voted for itself.
      assert::True(t,
        r->Vote == None || r->Vote == 1,
        slice<any>::of({"%s,%s: vote %d, want %d or 1"s, vt, st, r->Vote, None}));
    }
  }
}

auto TestLogReplication(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    ptr<_eo_package::network> network{};
    slice<ptr<pb::Message>> msgs{};
    uint64_t wcommitted{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto _eo_call_0 = co_await newNetwork(_eo_list_0);
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_1 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto _eo_call_2 = co_await newNetwork(_eo_list_1);
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_call_5 = pb::MessageType::Enum(pb::MsgProp);
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{
      _eo_call_0,
      slice<ptr<pb::Message>>::of({
        New<pb::Message>(pb::Message{.Type = _eo_call_1,
          .To = New<uint64_t>(uint64_t{1}),
          .From = New<uint64_t>(uint64_t{1}),
          .Entries =
            slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})})}),
      }),
      2,
    },
    _eo_struct_0{
      _eo_call_2,
      slice<ptr<pb::Message>>::of({
        New<pb::Message>(pb::Message{.Type = _eo_call_3,
          .To = New<uint64_t>(uint64_t{1}),
          .From = New<uint64_t>(uint64_t{1}),
          .Entries =
            slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})})}),
        New<pb::Message>(
          pb::Message{.Type = _eo_call_4, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{1})}),
        New<pb::Message>(pb::Message{.Type = _eo_call_5,
          .To = New<uint64_t>(uint64_t{2}),
          .From = New<uint64_t>(uint64_t{1}),
          .Entries =
            slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})})}),
      }),
      4,
    },
  });

  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
    auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
      pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
    co_await network::send(tt.network, _eo_list_2);

    for (auto [_eo_range_key, m] : eo::range(tt.msgs)) {
      auto _eo_list_3 = slice<ptr<pb::Message>>::of({m});
      co_await network::send(tt.network, _eo_list_3);
    }

    for (auto [j, x] : eo::range(tt.network->peers)) {
      auto sm = eo::type_assert<ptr<raft>>(x);

      assert::Equal(t, tt.wcommitted, sm->raftLog->committed, slice<any>::of({"#%d.%d"s, i, j}));

      slice<ptr<pb::Entry>> ents{};
      for (auto [_eo_range_key, e] : eo::range(co_await nextEnts(sm, eo::map_get(tt.network->storage, j)))) {
        if (pb::Entry::GetData(e) != nullptr) {
          ents = eo::append(ents, {e});
        }
      }
      slice<ptr<pb::Message>> props{};
      for (auto [_eo_range_key, m] : eo::range(tt.msgs)) {
        if (pb::Message::GetType(m) == pb::MsgProp) {
          props = eo::append(props, {m});
        }
      }
      for (auto [k, m] : eo::range(props)) {
        auto _eo_call_7 = pb::Message::GetEntries(m);
        auto _eo_call_8 = pb::Entry::GetData(eo::at(_eo_call_7, 0));
        auto _eo_call_9 = pb::Entry::GetData(eo::at(ents, k));
        assert::Equal(t, _eo_call_8, _eo_call_9, slice<any>::of({"#%d.%d"s, i, j}));
      }
    }
  }
}

// TestLearnerLogReplication tests that a learner can receive entries from the leader.
auto TestLearnerLogReplication(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = withLearners(slice<uint64_t>::of({2}));
  auto s1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0, _eo_call_1}));
  auto n1 = co_await newTestLearnerRaft(1, 10, 1, s1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_3 = withLearners(slice<uint64_t>::of({2}));
  auto _eo_call_4 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2, _eo_call_3}));
  auto n2 = co_await newTestLearnerRaft(2, 10, 1, _eo_call_4);

  auto _eo_list_0 = slice<stateMachine>::of({n1, n2});
  auto nt = co_await newNetwork(_eo_list_0);
  nt->t = t;

  co_await raft::becomeFollower(n1, 1, None);
  co_await raft::becomeFollower(n2, 1, None);

  setRandomizedElectionTimeout(n1, n1->electionTimeout);
  for (auto i = int64_t{0}; i < n1->electionTimeout; i++) {
    co_await n1->tick();
  }
  co_await raft::advanceMessagesAfterAppend(n1);

  auto _eo_call_5 = pb::MessageType::Enum(pb::MsgBeat);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_5, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  // n1 is leader and n2 is learner
  assert::Equal(t, StateLeader, n1->state, nullptr);
  assert::True(t, n2->isLearner, nullptr);

  auto nextCommitted = uint64_t{2};
  {
    auto _eo_call_6 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_6,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})})})});
    co_await network::send(nt, _eo_list_2);
  }

  assert::Equal(t, nextCommitted, n1->raftLog->committed, nullptr);
  assert::Equal(t, n1->raftLog->committed, n2->raftLog->committed, nullptr);

  auto match = eo::map_get(n1->trk.Progress, 2)->Match;
  assert::Equal(t, n2->raftLog->committed, match, nullptr);
}

auto TestSingleNodeCommit(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto cfg = newTestConfig(1, 10, 1, s);
  auto r = co_await newRaft(cfg);
  auto _eo_list_0 = slice<stateMachine>::of({r});
  auto tt = co_await newNetwork(_eo_list_0);
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(tt, _eo_list_1);
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_2,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("some data"s)})})})});
  co_await network::send(tt, _eo_list_2);
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_3,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("some data"s)})})})});
  co_await network::send(tt, _eo_list_3);

  auto sm = eo::type_assert<ptr<raft>>(eo::map_get(tt->peers, 1));
  assert::Equal(t, uint64_t{3}, sm->raftLog->committed, nullptr);
}

// TestCannotCommitWithoutNewTermEntry tests the entries cannot be committed
// when leader changes, no new proposal comes in and ChangeTerm proposal is
// filtered.
auto TestCannotCommitWithoutNewTermEntry(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr, nullptr, nullptr});
  auto tt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(tt, _eo_list_1);

  // 0 cannot reach 2,3,4
  network::cut(tt, 1, 3);
  network::cut(tt, 1, 4);
  network::cut(tt, 1, 5);

  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_1,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("some data"s)})})})});
  co_await network::send(tt, _eo_list_2);
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_2,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("some data"s)})})})});
  co_await network::send(tt, _eo_list_3);

  auto sm = eo::type_assert<ptr<raft>>(eo::map_get(tt->peers, 1));
  assert::Equal(t, uint64_t{1}, sm->raftLog->committed, nullptr);

  // network recovery
  network::recover(tt);
  // avoid committing ChangeTerm proposal
  network::ignore(tt, pb::MsgApp);

  // elect 2 as the new leader with term 2
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(tt, _eo_list_4);

  // no log entries from previous term should be committed
  sm = eo::type_assert<ptr<raft>>(eo::map_get(tt->peers, 2));
  assert::Equal(t, uint64_t{1}, sm->raftLog->committed, nullptr);

  network::recover(tt);
  // send heartbeat; reset wait
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgBeat);
  auto _eo_list_5 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_4, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(tt, _eo_list_5);
  // append an entry at current term
  auto _eo_call_5 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_6 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_5,
    .To = New<uint64_t>(uint64_t{2}),
    .From = New<uint64_t>(uint64_t{2}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("some data"s)})})})});
  co_await network::send(tt, _eo_list_6);
  // expect the committed to be advanced
  assert::Equal(t, uint64_t{5}, sm->raftLog->committed, nullptr);
}

// TestCommitWithoutNewTermEntry tests the entries could be committed
// when leader changes, no new proposal comes in.
auto TestCommitWithoutNewTermEntry(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr, nullptr, nullptr});
  auto tt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(tt, _eo_list_1);

  // 0 cannot reach 3,4,5
  network::cut(tt, 1, 3);
  network::cut(tt, 1, 4);
  network::cut(tt, 1, 5);

  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_1,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("some data"s)})})})});
  co_await network::send(tt, _eo_list_2);
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_2,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("some data"s)})})})});
  co_await network::send(tt, _eo_list_3);

  auto sm = eo::type_assert<ptr<raft>>(eo::map_get(tt->peers, 1));
  assert::Equal(t, uint64_t{1}, sm->raftLog->committed, nullptr);

  // network recovery
  network::recover(tt);

  // elect 2 as the new leader with term 2
  // after append a ChangeTerm entry from the current term, all entries
  // should be committed
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(tt, _eo_list_4);

  assert::Equal(t, uint64_t{4}, sm->raftLog->committed, nullptr);
}

auto TestDuelingCandidates(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto s1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto _eo_call_1 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto s2 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_1}));
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto s3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto a = co_await newTestRaft(1, 10, 1, s1);
  auto b = co_await newTestRaft(2, 10, 1, s2);
  auto c = co_await newTestRaft(3, 10, 1, s3);

  auto _eo_list_0 = slice<stateMachine>::of({a, b, c});
  auto nt = co_await newNetwork(_eo_list_0);
  network::cut(nt, 1, 3);

  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_4, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);

  // 1 becomes leader since it receives votes from 1 and 2
  auto sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));
  assert::Equal(t, StateLeader, sm->state, nullptr);

  // 3 stays as candidate since it receives a vote from 3 and a rejection from 2
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));
  assert::Equal(t, StateCandidate, sm->state, nullptr);

  network::recover(nt);

  // candidate 3 now increases its term and tries to vote again
  // we expect it to disrupt the leader 1 since it has a higher term
  // 3 will be follower again since both 1 and 2 rejects its vote request since 3 does not have a long enough log
  auto _eo_call_5 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_5, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_3);
  assert::Equal(t, StateFollower, sm->state, nullptr);

  struct _eo_struct_0 {
    ptr<raft> sm{};
    StateType state{};
    uint64_t term{};
    uint64_t lastIndex{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{a, StateFollower, 2, 1},
    _eo_struct_0{b, StateFollower, 2, 1},
    _eo_struct_0{c, StateFollower, 2, 0},
  });

  for (auto [i, tt] : eo::range(tests)) {
    assert::Equal(t, tt.state, tt.sm->state, slice<any>::of({"#%d"s, i}));
    assert::Equal(t, tt.term, tt.sm->Term, slice<any>::of({"#%d"s, i}));
    auto _eo_call_6 = co_await raftLog::lastIndex(tt.sm->raftLog);
    assert::Equal(t, tt.lastIndex, _eo_call_6, slice<any>::of({"#%d"s, i}));
  }
}

auto TestDuelingPreCandidates(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto cfgA = newTestConfig(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto cfgB = newTestConfig(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto cfgC = newTestConfig(3, 10, 1, _eo_call_5);
  cfgA->PreVote = true;
  cfgB->PreVote = true;
  cfgC->PreVote = true;
  auto a = co_await newRaft(cfgA);
  auto b = co_await newRaft(cfgB);
  auto c = co_await newRaft(cfgC);

  auto _eo_list_0 = slice<stateMachine>::of({a, b, c});
  auto nt = co_await newNetwork(_eo_list_0);
  nt->t = t;
  network::cut(nt, 1, 3);

  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);
  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_7, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);

  // 1 becomes leader since it receives votes from 1 and 2
  auto sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));
  assert::Equal(t, StateLeader, sm->state, nullptr);

  // 3 campaigns then reverts to follower when its PreVote is rejected
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));
  assert::Equal(t, StateFollower, sm->state, nullptr);

  network::recover(nt);

  // Candidate 3 now increases its term and tries to vote again.
  // With PreVote, it does not disrupt the leader.
  auto _eo_call_8 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_8, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_3);

  struct _eo_struct_0 {
    ptr<raft> sm{};
    StateType state{};
    uint64_t term{};
    uint64_t lastIndex{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{a, StateLeader, 1, 1},
    _eo_struct_0{b, StateFollower, 1, 1},
    _eo_struct_0{c, StateFollower, 1, 0},
  });

  for (auto [i, tt] : eo::range(tests)) {
    assert::Equal(t, tt.state, tt.sm->state, slice<any>::of({"#%d"s, i}));
    assert::Equal(t, tt.term, tt.sm->Term, slice<any>::of({"#%d"s, i}));
    auto _eo_call_9 = co_await raftLog::lastIndex(tt.sm->raftLog);
    assert::Equal(t, tt.lastIndex, _eo_call_9, slice<any>::of({"#%d"s, i}));
  }
}

// Not built: it calls diffu and ltoa of diff_test.go, which is not translated (diffu runs diff -u
// through os/exec).
#if 0
auto TestCandidateConcede(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto tt = co_await newNetwork(_eo_list_0);
  network::isolate(tt, 1);

  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(tt, _eo_list_1);
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(tt, _eo_list_2);

  // heal the partition
  network::recover(tt);
  // send heartbeat; reset wait
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgBeat);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(tt, _eo_list_3);

  auto data = eo::bytes_from_string("force follower"s);
  // send a proposal to 3 to flush out a MsgApp to 1
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_3,
    .To = New<uint64_t>(uint64_t{3}),
    .From = New<uint64_t>(uint64_t{3}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = data})})})});
  co_await network::send(tt, _eo_list_4);
  // send heartbeat; flush out commit
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgBeat);
  auto _eo_list_5 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_4, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(tt, _eo_list_5);

  auto a = eo::type_assert<ptr<raft>>(eo::map_get(tt->peers, 1));
  assert::Equal(t, StateFollower, a->state, nullptr);
  assert::Equal(t, uint64_t{1}, a->Term, nullptr);

  auto _eo_list_6 = slice<ptr<pb::Entry>>::of({
    New<pb::Entry>(pb::Entry{}),
    New<pb::Entry>(
      pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{1}), .Data = nullptr}),
    New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{2}), .Data = data}),
  });
  auto wantLog = co_await ltoa(co_await newLog(New<MemoryStorage>(MemoryStorage{
                                                 .ents = _eo_list_6,
                                               }),
    nullptr));
  for (auto [i, p] : eo::range(tt->peers)) {
    if (auto [sm, ok] = eo::type_assert_ok<ptr<raft>>(p); ok) {
      auto l = co_await ltoa(sm->raftLog);
      auto _eo_call_5 = diffu(wantLog, l);
      assert::Empty(t, _eo_call_5, slice<any>::of({"#%d"s, i}));
    } else {
      testing::T::Logf(t, "#%d: empty log"s, slice<any>::of({i}));
    }
  }
}
#endif

auto TestSingleNodeCandidate(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr});
  auto tt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(tt, _eo_list_1);

  auto sm = eo::type_assert<ptr<raft>>(eo::map_get(tt->peers, 1));
  assert::Equal(t, StateLeader, sm->state, nullptr);
}

auto TestSingleNodePreCandidate(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr});
  auto tt = co_await newNetworkWithConfig(preVoteConfig, _eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(tt, _eo_list_1);

  auto sm = eo::type_assert<ptr<raft>>(eo::map_get(tt->peers, 1));
  assert::Equal(t, StateLeader, sm->state, nullptr);
}

// Not built: it calls diffu and ltoa of diff_test.go, which is not translated (diffu runs diff -u
// through os/exec).
#if 0
auto TestOldMessages(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto tt = co_await newNetwork(_eo_list_0);
  // make 0 leader @ term 3
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(tt, _eo_list_1);
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(tt, _eo_list_2);
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(tt, _eo_list_3);
  // pretend we're an old leader trying to make progress; this entry is expected to be ignored.
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgApp);
  auto _eo_call_4 = index::terms(index{3}, slice<uint64_t>::of({2}));
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_3,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{2}),
    .Term = New<uint64_t>(uint64_t{2}),
    .Entries = _eo_call_4})});
  co_await network::send(tt, _eo_list_4);
  // commit a new entry
  auto _eo_call_5 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_5 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_5,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})})})});
  co_await network::send(tt, _eo_list_5);

  auto ents = index::terms(index{0}, slice<uint64_t>::of({0, 1, 2, 3, 3}));
  eo::at(ents, 4)->Data = eo::bytes_from_string("somedata"s);
  auto ilog = co_await newLog(New<MemoryStorage>(MemoryStorage{.ents = ents}), nullptr);
  auto base = co_await ltoa(ilog);
  for (auto [i, p] : eo::range(tt->peers)) {
    if (auto [sm, ok] = eo::type_assert_ok<ptr<raft>>(p); ok) {
      auto l = co_await ltoa(sm->raftLog);
      auto _eo_call_6 = diffu(base, l);
      assert::Empty(t, _eo_call_6, slice<any>::of({"#%d"s, i}));
    } else {
      testing::T::Logf(t, "#%d: empty log"s, slice<any>::of({i}));
    }
  }
}

// TestOldMessagesReply - optimization - reply with new term.

auto TestProposal(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    ptr<_eo_package::network> network{};
    bool success{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto _eo_call_0 = co_await newNetwork(_eo_list_0);
  auto _eo_list_1 = slice<stateMachine>::of({nullptr, nullptr, nopStepper});
  auto _eo_call_1 = co_await newNetwork(_eo_list_1);
  auto _eo_list_2 = slice<stateMachine>::of({nullptr, nopStepper, nopStepper});
  auto _eo_call_2 = co_await newNetwork(_eo_list_2);
  auto _eo_list_3 = slice<stateMachine>::of({nullptr, nopStepper, nopStepper, nullptr});
  auto _eo_call_3 = co_await newNetwork(_eo_list_3);
  auto _eo_list_4 = slice<stateMachine>::of({nullptr, nopStepper, nopStepper, nullptr, nullptr});
  auto _eo_call_4 = co_await newNetwork(_eo_list_4);
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{_eo_call_0, true},
    _eo_struct_0{_eo_call_1, true},
    _eo_struct_0{_eo_call_2, false},
    _eo_struct_0{_eo_call_3, false},
    _eo_struct_0{_eo_call_4, true},
  });

  for (auto [j, tt] : eo::range(tests)) {
    auto send = [=](ptr<pb::Message> m) mutable -> func<> {
      eo_defer_scope;
      try {
        eo_defer([&] {
          // only recover if we expect it to panic (success==false)
          if (!tt.success) {
            auto e = recover();
            if (e != nullptr) {
              testing::T::Logf(t, "#%d: err: %s"s, slice<any>::of({j, e}));
            }
          }
        });
        auto _eo_list_5 = slice<ptr<pb::Message>>::of({m});
        co_await network::send(tt.network, _eo_list_5);
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
      co_return;
    };

    auto data = eo::bytes_from_string("somedata"s);

    // promote 1 to become leader
    auto _eo_call_5 = pb::MessageType::Enum(pb::MsgHup);
    co_await send(New<pb::Message>(
      pb::Message{.Type = _eo_call_5, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})}));
    auto _eo_call_6 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_6 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = data})});
    co_await send(New<pb::Message>(pb::Message{.Type = _eo_call_6,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = _eo_list_6}));
    auto r = eo::type_assert<ptr<raft>>(eo::map_get(tt.network->peers, 1));

    auto wantLog = co_await newLog(NewMemoryStorage(), raftLogger);
    if (tt.success) {
      auto _eo_list_7 = slice<ptr<pb::Entry>>::of({
        New<pb::Entry>(pb::Entry{}),
        New<pb::Entry>(
          pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{1}), .Data = nullptr}),
        New<pb::Entry>(
          pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{2}), .Data = data}),
      });
      wantLog = co_await newLog(New<MemoryStorage>(MemoryStorage{
                                  .ents = _eo_list_7,
                                }),
        nullptr);
    }
    auto base = co_await ltoa(wantLog);
    for (auto [i, p] : eo::range(tt.network->peers)) {
      if (auto [sm, ok] = eo::type_assert_ok<ptr<raft>>(p); ok) {
        auto l = co_await ltoa(sm->raftLog);
        auto _eo_call_7 = diffu(base, l);
        assert::Empty(t, _eo_call_7, slice<any>::of({"#%d, peer %d"s, j, i}));
      } else {
        testing::T::Logf(t, "#%d: peer %d empty log"s, slice<any>::of({j, i}));
      }
    }
    assert::Equal(t, uint64_t{1}, r->Term, slice<any>::of({"#%d"s, j}));
  }
}

auto TestProposalByProxy(ptr<testing::T> t) -> func<> {
  auto data = eo::bytes_from_string("somedata"s);
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto _eo_call_0 = co_await newNetwork(_eo_list_0);
  auto _eo_list_1 = slice<stateMachine>::of({nullptr, nullptr, nopStepper});
  auto _eo_call_1 = co_await newNetwork(_eo_list_1);
  auto tests = slice<ptr<network>>::of({
    _eo_call_0,
    _eo_call_1,
  });

  for (auto [j, tt] : eo::range(tests)) {
    // promote 0 the leader
    auto _eo_call_2 = pb::MessageType::Enum(pb::MsgHup);
    auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
      pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
    co_await network::send(tt, _eo_list_2);

    // propose via follower
    auto _eo_call_3 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_3,
      .To = New<uint64_t>(uint64_t{2}),
      .From = New<uint64_t>(uint64_t{2}),
      .Entries =
        slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})})})});
    co_await network::send(tt, _eo_list_3);

    auto _eo_list_4 = slice<ptr<pb::Entry>>::of({
      New<pb::Entry>(pb::Entry{}),
      New<pb::Entry>(
        pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{1}), .Data = nullptr}),
      New<pb::Entry>(
        pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{2}), .Data = data}),
    });
    auto wantLog = co_await newLog(New<MemoryStorage>(MemoryStorage{
                                     .ents = _eo_list_4,
                                   }),
      nullptr);
    auto base = co_await ltoa(wantLog);
    for (auto [i, p] : eo::range(tt->peers)) {
      if (auto [sm, ok] = eo::type_assert_ok<ptr<raft>>(p); ok) {
        auto l = co_await ltoa(sm->raftLog);
        auto _eo_call_4 = diffu(base, l);
        assert::Empty(t, _eo_call_4, slice<any>::of({"#%d.%d"s, j, i}));
      } else {
        testing::T::Logf(t, "#%d: peer %d empty log"s, slice<any>::of({j, i}));
      }
    }
    auto sm = eo::type_assert<ptr<raft>>(eo::map_get(tt->peers, 1));
    assert::Equal(t, uint64_t{1}, sm->Term, slice<any>::of({"#%d"s, j}));
  }
}
#endif

auto TestCommit(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    slice<uint64_t> matches{};
    slice<ptr<pb::Entry>> logs{};
    uint64_t smTerm{};
    uint64_t w{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{1}, slice<uint64_t>::of({1}));
  auto _eo_call_1 = index::terms(index{1}, slice<uint64_t>::of({1}));
  auto _eo_call_2 = index::terms(index{1}, slice<uint64_t>::of({1, 2}));
  auto _eo_call_3 = index::terms(index{1}, slice<uint64_t>::of({2}));
  auto _eo_call_4 = index::terms(index{1}, slice<uint64_t>::of({1, 2}));
  auto _eo_call_5 = index::terms(index{1}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_6 = index::terms(index{1}, slice<uint64_t>::of({1, 2}));
  auto _eo_call_7 = index::terms(index{1}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_8 = index::terms(index{1}, slice<uint64_t>::of({1, 2}));
  auto _eo_call_9 = index::terms(index{1}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_10 = index::terms(index{1}, slice<uint64_t>::of({1, 2}));
  auto _eo_call_11 = index::terms(index{1}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_12 = index::terms(index{1}, slice<uint64_t>::of({1, 2}));
  auto _eo_call_13 = index::terms(index{1}, slice<uint64_t>::of({1, 1}));
  auto tests = slice<_eo_struct_0>::of({
    // single
    _eo_struct_0{slice<uint64_t>::of({1}), _eo_call_0, 1, 1},
    _eo_struct_0{slice<uint64_t>::of({1}), _eo_call_1, 2, 0},
    _eo_struct_0{slice<uint64_t>::of({2}), _eo_call_2, 2, 2},
    _eo_struct_0{slice<uint64_t>::of({1}), _eo_call_3, 2, 1},

    // odd
    _eo_struct_0{slice<uint64_t>::of({2, 1, 1}), _eo_call_4, 1, 1},
    _eo_struct_0{slice<uint64_t>::of({2, 1, 1}), _eo_call_5, 2, 0},
    _eo_struct_0{slice<uint64_t>::of({2, 1, 2}), _eo_call_6, 2, 2},
    _eo_struct_0{slice<uint64_t>::of({2, 1, 2}), _eo_call_7, 2, 0},

    // even
    _eo_struct_0{slice<uint64_t>::of({2, 1, 1, 1}), _eo_call_8, 1, 1},
    _eo_struct_0{slice<uint64_t>::of({2, 1, 1, 1}), _eo_call_9, 2, 0},
    _eo_struct_0{slice<uint64_t>::of({2, 1, 1, 2}), _eo_call_10, 1, 1},
    _eo_struct_0{slice<uint64_t>::of({2, 1, 1, 2}), _eo_call_11, 2, 0},
    _eo_struct_0{slice<uint64_t>::of({2, 1, 2, 2}), _eo_call_12, 2, 2},
    _eo_struct_0{slice<uint64_t>::of({2, 1, 2, 2}), _eo_call_13, 2, 0},
  });

  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_14 = withPeers(slice<uint64_t>::of({1}));
    auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_14}));
    co_await MemoryStorage::Append(storage, tt.logs);
    storage->hardState = New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(tt.smTerm)});

    auto sm = co_await newTestRaft(1, 10, 2, storage);
    for (auto j = int64_t{0}; j < eo::len(tt.matches); j++) {
      auto id = uint64_t(j) + 1;
      if (id > 1) {
        co_await raft::applyConfChange(sm,
          pb::ConfChange::AsV2(New<pb::ConfChange>(
            pb::ConfChange{.Type = pb::ConfChangeType::Enum(pb::ConfChangeAddNode), .NodeId = New<uint64_t>(id)})));
      }
      auto pr = eo::map_get(sm->trk.Progress, id);
      std::tie(pr->Match, pr->Next) = std::tuple<uint64_t, uint64_t>{eo::at(tt.matches, j), eo::at(tt.matches, j) + 1};
    }
    co_await raft::maybeCommit(sm);
    assert::Equal(t, tt.w, sm->raftLog->committed, slice<any>::of({"#%d"s, i}));
  }
}

auto TestPastElectionTimeout(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    int64_t elapse{};
    double wprobability{};
    bool round{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{5, 0, false},
    _eo_struct_0{10, 0.1, true},
    _eo_struct_0{13, 0.4, true},
    _eo_struct_0{15, 0.6, true},
    _eo_struct_0{18, 0.9, true},
    _eo_struct_0{20, 1, false},
  });

  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
    auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto sm = co_await newTestRaft(1, 10, 1, _eo_call_1);
    sm->electionElapsed = tt.elapse;
    auto c = int64_t{0};
    for (auto j = int64_t{0}; j < 10000; j++) {
      raft::resetRandomizedElectionTimeout(sm);
      if (raft::pastElectionTimeout(sm)) {
        c++;
      }
    }
    auto got = double(c) / 10000.0;
    if (tt.round) {
      got = math::Floor(got * 10 + 0.5) / 10.0;
    }
    assert::Equal(t, tt.wprobability, got, slice<any>::of({"#%d"s, i}));
  }
}

// TestStepIgnoreOldTermMsg to ensure that the Step function ignores the message
// from old term and does not pass it to the actual stepX function.
auto TestStepIgnoreOldTermMsg(ptr<testing::T> t) -> func<> {
  auto called = New<bool>(false);
  auto fakeStep = [=](ptr<raft> _eo_arg_0, ptr<pb::Message> _eo_arg_1) mutable -> error {
    *called = true;
    return nullptr;
  };
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 10, 1, _eo_call_1);
  sm->step = fakeStep;
  sm->Term = 2;
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = pb::MessageType::Enum(pb::MsgApp), .Term = New<uint64_t>(sm->Term - 1)}));
  assert::False(t, *called, nullptr);
}

// TestHandleMsgApp ensures:
//  1. Reply false if log doesn’t contain an entry at prevLogIndex whose term matches prevLogTerm.
//  2. If an existing entry conflicts with a new one (same index but different terms),
//     delete the existing entry and all that follow it; append any new entries not already in the log.
//  3. If leaderCommit > commitIndex, set commitIndex = min(leaderCommit, index of last new entry).
auto TestHandleMsgApp(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    ptr<pb::Message> m{};
    uint64_t wIndex{};
    uint64_t wCommit{};
    bool wReject{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgApp);
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgApp);
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgApp);
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgApp);
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgApp);
  auto _eo_call_5 = pb::MessageType::Enum(pb::MsgApp);
  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgApp);
  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgApp);
  auto _eo_call_8 = pb::MessageType::Enum(pb::MsgApp);
  auto _eo_call_9 = pb::MessageType::Enum(pb::MsgApp);
  auto _eo_call_10 = pb::MessageType::Enum(pb::MsgApp);
  auto tests = slice<_eo_struct_0>::of({
    // Ensure 1
    _eo_struct_0{New<pb::Message>(pb::Message{.Type = _eo_call_0,
                   .Term = New<uint64_t>(uint64_t{2}),
                   .LogTerm = New<uint64_t>(uint64_t{3}),
                   .Index = New<uint64_t>(uint64_t{2}),
                   .Commit = New<uint64_t>(uint64_t{3})}),
      2,
      0,
      true}, // previous log mismatch
    _eo_struct_0{New<pb::Message>(pb::Message{.Type = _eo_call_1,
                   .Term = New<uint64_t>(uint64_t{2}),
                   .LogTerm = New<uint64_t>(uint64_t{3}),
                   .Index = New<uint64_t>(uint64_t{3}),
                   .Commit = New<uint64_t>(uint64_t{3})}),
      2,
      0,
      true}, // previous log non-exist

    // Ensure 2
    _eo_struct_0{New<pb::Message>(pb::Message{.Type = _eo_call_2,
                   .Term = New<uint64_t>(uint64_t{2}),
                   .LogTerm = New<uint64_t>(uint64_t{1}),
                   .Index = New<uint64_t>(uint64_t{1}),
                   .Commit = New<uint64_t>(uint64_t{1})}),
      2,
      1,
      false},
    _eo_struct_0{New<pb::Message>(pb::Message{.Type = _eo_call_3,
                   .Term = New<uint64_t>(uint64_t{2}),
                   .LogTerm = New<uint64_t>(uint64_t{0}),
                   .Index = New<uint64_t>(uint64_t{0}),
                   .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(
                     pb::Entry{.Term = New<uint64_t>(uint64_t{2}), .Index = New<uint64_t>(uint64_t{1})})}),
                   .Commit = New<uint64_t>(uint64_t{1})}),
      1,
      1,
      false},
    _eo_struct_0{New<pb::Message>(pb::Message{.Type = _eo_call_4,
                   .Term = New<uint64_t>(uint64_t{2}),
                   .LogTerm = New<uint64_t>(uint64_t{2}),
                   .Index = New<uint64_t>(uint64_t{2}),
                   .Entries = slice<ptr<pb::Entry>>::of({
                     New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{2}), .Index = New<uint64_t>(uint64_t{3})}),
                     New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{2}), .Index = New<uint64_t>(uint64_t{4})}),
                   }),
                   .Commit = New<uint64_t>(uint64_t{3})}),
      4,
      3,
      false},
    _eo_struct_0{New<pb::Message>(pb::Message{.Type = _eo_call_5,
                   .Term = New<uint64_t>(uint64_t{2}),
                   .LogTerm = New<uint64_t>(uint64_t{2}),
                   .Index = New<uint64_t>(uint64_t{2}),
                   .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(
                     pb::Entry{.Term = New<uint64_t>(uint64_t{2}), .Index = New<uint64_t>(uint64_t{3})})}),
                   .Commit = New<uint64_t>(uint64_t{4})}),
      3,
      3,
      false},
    _eo_struct_0{New<pb::Message>(pb::Message{.Type = _eo_call_6,
                   .Term = New<uint64_t>(uint64_t{2}),
                   .LogTerm = New<uint64_t>(uint64_t{1}),
                   .Index = New<uint64_t>(uint64_t{1}),
                   .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(
                     pb::Entry{.Term = New<uint64_t>(uint64_t{2}), .Index = New<uint64_t>(uint64_t{2})})}),
                   .Commit = New<uint64_t>(uint64_t{4})}),
      2,
      2,
      false},

    // Ensure 3
    _eo_struct_0{New<pb::Message>(pb::Message{.Type = _eo_call_7,
                   .Term = New<uint64_t>(uint64_t{1}),
                   .LogTerm = New<uint64_t>(uint64_t{1}),
                   .Index = New<uint64_t>(uint64_t{1}),
                   .Commit = New<uint64_t>(uint64_t{3})}),
      2,
      1,
      false}, // match entry 1, commit up to last new entry 1
    _eo_struct_0{New<pb::Message>(pb::Message{.Type = _eo_call_8,
                   .Term = New<uint64_t>(uint64_t{1}),
                   .LogTerm = New<uint64_t>(uint64_t{1}),
                   .Index = New<uint64_t>(uint64_t{1}),
                   .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(
                     pb::Entry{.Term = New<uint64_t>(uint64_t{2}), .Index = New<uint64_t>(uint64_t{2})})}),
                   .Commit = New<uint64_t>(uint64_t{3})}),
      2,
      2,
      false}, // match entry 1, commit up to last new entry 2
    _eo_struct_0{New<pb::Message>(pb::Message{.Type = _eo_call_9,
                   .Term = New<uint64_t>(uint64_t{2}),
                   .LogTerm = New<uint64_t>(uint64_t{2}),
                   .Index = New<uint64_t>(uint64_t{2}),
                   .Commit = New<uint64_t>(uint64_t{3})}),
      2,
      2,
      false}, // match entry 2, commit up to last new entry 2
    _eo_struct_0{New<pb::Message>(pb::Message{.Type = _eo_call_10,
                   .Term = New<uint64_t>(uint64_t{2}),
                   .LogTerm = New<uint64_t>(uint64_t{2}),
                   .Index = New<uint64_t>(uint64_t{2}),
                   .Commit = New<uint64_t>(uint64_t{4})}),
      2,
      2,
      false}, // commit up to log.last()
  });

  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_11 = withPeers(slice<uint64_t>::of({1}));
    auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_11}));
    auto _eo_list_0 = slice<uint64_t>::of({1, 2});
    require::NoError(t, co_await MemoryStorage::Append(storage, index::terms(index{1}, _eo_list_0)), nullptr);
    auto sm = co_await newTestRaft(1, 10, 1, storage);
    co_await raft::becomeFollower(sm, 2, None);

    co_await raft::handleAppendEntries(sm, tt.m);
    auto _eo_call_12 = co_await raftLog::lastIndex(sm->raftLog);
    assert::Equal(t, tt.wIndex, _eo_call_12, slice<any>::of({"#%d"s, i}));
    assert::Equal(t, tt.wCommit, sm->raftLog->committed, slice<any>::of({"#%d"s, i}));
    auto m = co_await raft::readMessages(sm);
    require::Len(t, m, 1, slice<any>::of({"#%d"s, i}));
    auto _eo_call_13 = pb::Message::GetReject(eo::at(m, 0));
    assert::Equal(t, tt.wReject, _eo_call_13, slice<any>::of({"#%d"s, i}));
  }
}

// TestHandleHeartbeat ensures that the follower commits to the commit in the message.
auto TestHandleHeartbeat(ptr<testing::T> t) -> func<> {
  auto commit = uint64_t{2};
  struct _eo_struct_0 {
    ptr<pb::Message> m{};
    uint64_t wCommit{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHeartbeat);
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgHeartbeat);
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{New<pb::Message>(pb::Message{.Type = _eo_call_0,
                   .To = New<uint64_t>(uint64_t{1}),
                   .From = New<uint64_t>(uint64_t{2}),
                   .Term = New<uint64_t>(uint64_t{2}),
                   .Commit = New<uint64_t>(commit + 1)}),
      commit + 1},
    _eo_struct_0{New<pb::Message>(pb::Message{.Type = _eo_call_1,
                   .To = New<uint64_t>(uint64_t{1}),
                   .From = New<uint64_t>(uint64_t{2}),
                   .Term = New<uint64_t>(uint64_t{2}),
                   .Commit = New<uint64_t>(commit - 1)}),
      commit}, // do not decrease commit
  });

  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2}));
    auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
    auto _eo_list_0 = slice<uint64_t>::of({1, 2, 3});
    require::NoError(t, co_await MemoryStorage::Append(storage, index::terms(index{1}, _eo_list_0)), nullptr);
    auto sm = co_await newTestRaft(1, 5, 1, storage);
    co_await raft::becomeFollower(sm, 2, 2);
    co_await raftLog::commitTo(sm->raftLog, commit);
    co_await raft::handleHeartbeat(sm, tt.m);
    assert::Equal(t, tt.wCommit, sm->raftLog->committed, slice<any>::of({"#%d"s, i}));
    auto m = co_await raft::readMessages(sm);
    require::Len(t, m, 1, slice<any>::of({"#%d"s, i}));
    auto _eo_call_3 = pb::Message::GetType(eo::at(m, 0));
    assert::Equal(t, pb::MsgHeartbeatResp, _eo_call_3, slice<any>::of({"#%d"s, i}));
  }
}

// TestHandleHeartbeatResp ensures that we re-send log entries when we get a heartbeat response.
auto TestHandleHeartbeatResp(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto _eo_list_0 = slice<uint64_t>::of({1, 2, 3});
  require::NoError(t, co_await MemoryStorage::Append(storage, index::terms(index{1}, _eo_list_0)), nullptr);
  auto sm = co_await newTestRaft(1, 5, 1, storage);
  co_await raft::becomeCandidate(sm);
  co_await raft::becomeLeader(sm);
  co_await raftLog::commitTo(sm->raftLog, co_await raftLog::lastIndex(sm->raftLog));

  // A heartbeat response from a node that is behind; re-send MsgApp
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgHeartbeatResp);
  co_await raft::Step(sm, New<pb::Message>(pb::Message{.Type = _eo_call_1, .From = New<uint64_t>(uint64_t{2})}));
  auto msgs = co_await raft::readMessages(sm);
  require::Len(t, msgs, 1, nullptr);
  assert::Equal(t, pb::MsgApp, pb::Message::GetType(eo::at(msgs, 0)), nullptr);

  // A second heartbeat response generates another MsgApp re-send
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgHeartbeatResp);
  co_await raft::Step(sm, New<pb::Message>(pb::Message{.Type = _eo_call_2, .From = New<uint64_t>(uint64_t{2})}));
  msgs = co_await raft::readMessages(sm);
  require::Len(t, msgs, 1, nullptr);
  assert::Equal(t, pb::MsgApp, pb::Message::GetType(eo::at(msgs, 0)), nullptr);

  // Once we have an MsgAppResp, heartbeats no longer send MsgApp.
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgAppResp);
  auto _eo_call_4 = pb::Message::GetIndex(eo::at(msgs, 0));
  auto _eo_call_5 = pb::Message::GetEntries(eo::at(msgs, 0));
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{
      .Type = _eo_call_3,
      .From = New<uint64_t>(uint64_t{2}),
      .Index = New<uint64_t>(_eo_call_4 + uint64_t(eo::len(_eo_call_5))),
    }));
  // Consume the message sent in response to MsgAppResp
  co_await raft::readMessages(sm);

  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHeartbeatResp);
  co_await raft::Step(sm, New<pb::Message>(pb::Message{.Type = _eo_call_6, .From = New<uint64_t>(uint64_t{2})}));
  msgs = co_await raft::readMessages(sm);
  require::Empty(t, msgs, nullptr);
}

// TestRaftFreesReadOnlyMem ensures raft will free read requests from
// readOnly unconfirmedReads once they are confirmed.
// related issue: https://github.com/etcd-io/etcd/issues/7571
auto TestRaftFreesReadOnlyMem(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 5, 1, _eo_call_1);
  co_await raft::becomeCandidate(sm);
  co_await raft::becomeLeader(sm);
  co_await raftLog::commitTo(sm->raftLog, co_await raftLog::lastIndex(sm->raftLog));

  auto reqCtx = eo::bytes_from_string("ctx"s);

  // leader starts linearizable read request.
  // more info: raft dissertation 6.4, step 2.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgReadIndex);
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = reqCtx})});
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_2, .From = New<uint64_t>(uint64_t{2}), .Entries = _eo_list_0}));
  auto msgs = co_await raft::readMessages(sm);
  require::Len(t, msgs, 1, nullptr);
  require::Equal(t, pb::MsgHeartbeat, pb::Message::GetType(eo::at(msgs, 0)), nullptr);
  require::Len(t, sm->readOnly->unconfirmedReads, 1, nullptr);

  // heartbeat responses from majority of followers (1 in this case)
  // acknowledge the authority of the leader.
  // more info: raft dissertation 6.4, step 3.
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgHeartbeatResp);
  auto _eo_call_4 = pb::Message::GetContext(eo::at(msgs, 0));
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_3, .From = New<uint64_t>(uint64_t{2}), .Context = _eo_call_4}));
  require::Empty(t, sm->readOnly->unconfirmedReads, nullptr);
}

// TestMsgAppRespWaitReset verifies the resume behavior of a leader
// MsgAppResp.
auto TestMsgAppRespWaitReset(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 5, 1, s);
  co_await raft::becomeCandidate(sm);
  co_await raft::becomeLeader(sm);

  // Run n1 which includes sending a message like the below
  // one to n2, but also appending to its own log.
  co_await nextEnts(sm, s);

  // Node 2 acks the first entry, making it committed.
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgAppResp);
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{
      .Type = _eo_call_1,
      .From = New<uint64_t>(uint64_t{2}),
      .Index = New<uint64_t>(uint64_t{1}),
    }));
  require::Equal(t, uint64_t{1}, sm->raftLog->committed, nullptr);

  // Also consume the MsgApp messages that update Commit on the followers.
  co_await raft::readMessages(sm);

  // A new command is now proposed on node 1.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})});
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{
      .Type = _eo_call_2,
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = _eo_list_0,
    }));

  // The command is broadcast to all nodes not in the wait state.
  // Node 2 left the wait state due to its MsgAppResp, but node 3 is still waiting.
  auto msgs = co_await raft::readMessages(sm);
  require::Len(t, msgs, 1, nullptr);
  assert::Equal(t, pb::MsgApp, pb::Message::GetType(eo::at(msgs, 0)), nullptr);
  assert::Equal(t, uint64_t{2}, pb::Message::GetTo(eo::at(msgs, 0)), nullptr);
  assert::Len(t, pb::Message::GetEntries(eo::at(msgs, 0)), 1, nullptr);
  auto _eo_call_3 = pb::Message::GetEntries(eo::at(msgs, 0));
  auto _eo_call_4 = pb::Entry::GetIndex(eo::at(_eo_call_3, 0));
  assert::Equal(t, uint64_t{2}, _eo_call_4, nullptr);

  // Now Node 3 acks the first entry. This releases the wait and entry 2 is sent.
  auto _eo_call_5 = pb::MessageType::Enum(pb::MsgAppResp);
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{
      .Type = _eo_call_5,
      .From = New<uint64_t>(uint64_t{3}),
      .Index = New<uint64_t>(uint64_t{1}),
    }));
  msgs = co_await raft::readMessages(sm);
  require::Len(t, msgs, 1, nullptr);
  assert::Equal(t, pb::MsgApp, pb::Message::GetType(eo::at(msgs, 0)), nullptr);
  assert::Equal(t, uint64_t{3}, pb::Message::GetTo(eo::at(msgs, 0)), nullptr);
  assert::Len(t, pb::Message::GetEntries(eo::at(msgs, 0)), 1, nullptr);
  auto _eo_call_6 = pb::Message::GetEntries(eo::at(msgs, 0));
  auto _eo_call_7 = pb::Entry::GetIndex(eo::at(_eo_call_6, 0));
  assert::Equal(t, uint64_t{2}, _eo_call_7, nullptr);
}

auto TestRecvMsgVote(ptr<testing::T> t) -> func<> {
  co_await testRecvMsgVote(t, pb::MsgVote);
}

auto TestRecvMsgPreVote(ptr<testing::T> t) -> func<> {
  co_await testRecvMsgVote(t, pb::MsgPreVote);
}

auto testRecvMsgVote(ptr<testing::T> t, pb::MessageType msgType) -> func<> {
  struct _eo_struct_0 {
    StateType state{};
    uint64_t index{}, logTerm{};
    uint64_t voteFor{};
    bool wreject{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{StateFollower, 0, 0, None, true},
    _eo_struct_0{StateFollower, 0, 1, None, true},
    _eo_struct_0{StateFollower, 0, 2, None, true},
    _eo_struct_0{StateFollower, 0, 3, None, false},

    _eo_struct_0{StateFollower, 1, 0, None, true},
    _eo_struct_0{StateFollower, 1, 1, None, true},
    _eo_struct_0{StateFollower, 1, 2, None, true},
    _eo_struct_0{StateFollower, 1, 3, None, false},

    _eo_struct_0{StateFollower, 2, 0, None, true},
    _eo_struct_0{StateFollower, 2, 1, None, true},
    _eo_struct_0{StateFollower, 2, 2, None, false},
    _eo_struct_0{StateFollower, 2, 3, None, false},

    _eo_struct_0{StateFollower, 3, 0, None, true},
    _eo_struct_0{StateFollower, 3, 1, None, true},
    _eo_struct_0{StateFollower, 3, 2, None, false},
    _eo_struct_0{StateFollower, 3, 3, None, false},

    _eo_struct_0{StateFollower, 3, 2, 2, false},
    _eo_struct_0{StateFollower, 3, 2, 1, true},

    _eo_struct_0{StateLeader, 3, 3, 1, true},
    _eo_struct_0{StatePreCandidate, 3, 3, 1, true},
    _eo_struct_0{StateCandidate, 3, 3, 1, true},
  });

  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
    auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto sm = co_await newTestRaft(1, 10, 1, _eo_call_1);
    sm->state = tt.state;
    if (auto _eo_switch = tt.state; _eo_switch == StateFollower) {
      sm->step = stepFollower;
    } else if (_eo_switch == StateCandidate || _eo_switch == StatePreCandidate) {
      sm->step = stepCandidate;
    } else if (_eo_switch == StateLeader) {
      sm->step = stepLeader;
    }
    sm->Vote = tt.voteFor;
    auto _eo_list_0 = slice<uint64_t>::of({0, 2, 2});
    sm->raftLog =
      co_await newLog(New<MemoryStorage>(MemoryStorage{.ents = index::terms(index{0}, _eo_list_0)}), nullptr);

    // raft.Term is greater than or equal to raft.raftLog.lastTerm. In this
    // test we're only testing MsgVote responses when the campaigning node
    // has a different raft log compared to the recipient node.
    // Additionally we're verifying behaviour when the recipient node has
    // already given out its vote for its current term. We're not testing
    // what the recipient node does when receiving a message with a
    // different term number, so we simply initialize both term numbers to
    // be the same.
    auto term = eo::max((co_await raftLog::lastEntryID(sm->raftLog)).term, tt.logTerm);
    sm->Term = term;
    auto _eo_call_2 = pb::MessageType::Enum(msgType);
    co_await raft::Step(sm,
      New<pb::Message>(pb::Message{.Type = _eo_call_2,
        .From = New<uint64_t>(uint64_t{2}),
        .Term = New<uint64_t>(term),
        .LogTerm = New<uint64_t>(tt.logTerm),
        .Index = New<uint64_t>(tt.index)}));

    auto msgs = co_await raft::readMessages(sm);
    require::Len(t, msgs, 1, slice<any>::of({"#%d"s, i}));
    auto _eo_call_3 = voteRespMsgType(msgType);
    auto _eo_call_4 = pb::Message::GetType(eo::at(msgs, 0));
    assert::Equal(t, _eo_call_3, _eo_call_4, slice<any>::of({"#%d"s, i}));
    auto _eo_call_5 = pb::Message::GetReject(eo::at(msgs, 0));
    assert::Equal(t, tt.wreject, _eo_call_5, slice<any>::of({"#%d"s, i}));
  }
}

//@L raft_test.go:1395
// slices.Concat(ss...): the Eo library's slices package has no Concat. This sums the lengths, grows a
// nil slice to the sum, and appends each slice in order, as Go's slices.Concat does.
static auto _eo_slices_Concat(slice<slice<ReadState>> ss) -> slice<ReadState> {
  auto size = int64_t{0};
  for (auto [_eo_range_key, s] : eo::range(ss)) {
    size += eo::len(s);
    if (size < 0) {
      panic("len out of range"s);
    }
  }
  auto newslice = slices::Grow(slice<ReadState>{}, size);
  for (auto [_eo_range_key, s] : eo::range(ss)) {
    newslice = eo::append_slice(newslice, s);
  }
  return newslice;
}

auto TestStateTransition(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    StateType from{};
    StateType to{};
    bool wallow{};
    uint64_t wterm{};
    uint64_t wlead{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{StateFollower, StateFollower, true, 1, None},
    _eo_struct_0{StateFollower, StatePreCandidate, true, 0, None},
    _eo_struct_0{StateFollower, StateCandidate, true, 1, None},
    _eo_struct_0{StateFollower, StateLeader, false, 0, None},

    _eo_struct_0{StatePreCandidate, StateFollower, true, 0, None},
    _eo_struct_0{StatePreCandidate, StatePreCandidate, true, 0, None},
    _eo_struct_0{StatePreCandidate, StateCandidate, true, 1, None},
    _eo_struct_0{StatePreCandidate, StateLeader, true, 0, 1},

    _eo_struct_0{StateCandidate, StateFollower, true, 0, None},
    _eo_struct_0{StateCandidate, StatePreCandidate, true, 0, None},
    _eo_struct_0{StateCandidate, StateCandidate, true, 1, None},
    _eo_struct_0{StateCandidate, StateLeader, true, 0, 1},

    _eo_struct_0{StateLeader, StateFollower, true, 1, None},
    _eo_struct_0{StateLeader, StatePreCandidate, false, 0, None},
    _eo_struct_0{StateLeader, StateCandidate, false, 1, None},
    _eo_struct_0{StateLeader, StateLeader, true, 0, 1},
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await [=]() mutable -> func<> {
      eo_defer_scope;
      try {
        eo_defer([&] {
          if (auto r = recover(); r != nullptr) {
            assert::False(t, tt.wallow, slice<any>::of({"#%d"s, i}));
          }
        });

        auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
        auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
        auto sm = co_await newTestRaft(1, 10, 1, _eo_call_1);
        sm->state = tt.from;

        if (auto _eo_switch = tt.to; _eo_switch == StateFollower) {
          co_await raft::becomeFollower(sm, tt.wterm, tt.wlead);
        } else if (_eo_switch == StatePreCandidate) {
          raft::becomePreCandidate(sm);
        } else if (_eo_switch == StateCandidate) {
          co_await raft::becomeCandidate(sm);
        } else if (_eo_switch == StateLeader) {
          co_await raft::becomeLeader(sm);
        }

        assert::Equal(t, tt.wterm, sm->Term, slice<any>::of({"#%d"s, i}));
        assert::Equal(t, tt.wlead, sm->lead, slice<any>::of({"#%d"s, i}));
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
      co_return;
    }();
  }
}

auto TestAllServerStepdown(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    StateType state{};

    StateType wstate{};
    uint64_t wterm{};
    uint64_t windex{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{StateFollower, StateFollower, 3, 0},
    _eo_struct_0{StatePreCandidate, StateFollower, 3, 0},
    _eo_struct_0{StateCandidate, StateFollower, 3, 0},
    _eo_struct_0{StateLeader, StateFollower, 3, 1},
  });

  auto tmsgTypes = std::array<pb::MessageType, 2>{pb::MsgVote, pb::MsgApp};
  auto tterm = uint64_t{3};

  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
    auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto sm = co_await newTestRaft(1, 10, 1, _eo_call_1);
    if (auto _eo_switch = tt.state; _eo_switch == StateFollower) {
      co_await raft::becomeFollower(sm, 1, None);
    } else if (_eo_switch == StatePreCandidate) {
      raft::becomePreCandidate(sm);
    } else if (_eo_switch == StateCandidate) {
      co_await raft::becomeCandidate(sm);
    } else if (_eo_switch == StateLeader) {
      co_await raft::becomeCandidate(sm);
      co_await raft::becomeLeader(sm);
    }

    for (auto [j, msgType] : eo::range(tmsgTypes)) {
      auto _eo_call_2 = pb::MessageType::Enum(msgType);
      co_await raft::Step(sm,
        New<pb::Message>(pb::Message{.Type = _eo_call_2,
          .From = New<uint64_t>(uint64_t{2}),
          .Term = New<uint64_t>(tterm),
          .LogTerm = New<uint64_t>(tterm)}));

      assert::Equal(t, tt.wstate, sm->state, slice<any>::of({"#%d.%d"s, i, j}));
      assert::Equal(t, tt.wterm, sm->Term, slice<any>::of({"#%d.%d"s, i, j}));
      auto _eo_call_3 = co_await raftLog::lastIndex(sm->raftLog);
      assert::Equal(t, tt.windex, _eo_call_3, slice<any>::of({"#%d.%d"s, i, j}));
      auto _eo_call_4 = co_await raftLog::allEntries(sm->raftLog);
      assert::Len(t, _eo_call_4, int64_t(tt.windex), slice<any>::of({"#%d.%d"s, i, j}));

      auto wlead = uint64_t{2};
      if (msgType == pb::MsgVote) {
        wlead = None;
      }
      assert::Equal(t, wlead, sm->lead, slice<any>::of({"#%d.%d"s, i, j}));
    }
  }
}

auto TestCandidateResetTermMsgHeartbeat(ptr<testing::T> t) -> func<> {
  co_await testCandidateResetTerm(t, pb::MsgHeartbeat);
}

auto TestCandidateResetTermMsgApp(ptr<testing::T> t) -> func<> {
  co_await testCandidateResetTerm(t, pb::MsgApp);
}

// testCandidateResetTerm tests when a candidate receives a
// MsgHeartbeat or MsgApp from leader, "Step" resets the term
// with leader's and reverts back to follower.
auto testCandidateResetTerm(ptr<testing::T> t, pb::MessageType mt) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto a = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto b = co_await newTestRaft(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto c = co_await newTestRaft(3, 10, 1, _eo_call_5);

  auto _eo_list_0 = slice<stateMachine>::of({a, b, c});
  auto nt = co_await newNetwork(_eo_list_0);

  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  assert::Equal(t, StateLeader, a->state, nullptr);
  assert::Equal(t, StateFollower, b->state, nullptr);
  assert::Equal(t, StateFollower, c->state, nullptr);

  // isolate 3 and increase term in rest
  network::isolate(nt, 3);

  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_7, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(nt, _eo_list_2);
  auto _eo_call_8 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_8, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_3);

  assert::Equal(t, StateLeader, a->state, nullptr);
  assert::Equal(t, StateFollower, b->state, nullptr);

  // trigger campaign in isolated c
  raft::resetRandomizedElectionTimeout(c);
  for (auto i = int64_t{0}; i < c->randomizedElectionTimeout; i++) {
    co_await c->tick();
  }
  co_await raft::advanceMessagesAfterAppend(c);

  assert::Equal(t, StateCandidate, c->state, nullptr);

  network::recover(nt);

  // leader sends to isolated candidate
  // and expects candidate to revert to follower
  auto _eo_call_9 = pb::MessageType::Enum(mt);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_9,
    .To = New<uint64_t>(uint64_t{3}),
    .From = New<uint64_t>(uint64_t{1}),
    .Term = New<uint64_t>(a->Term)})});
  co_await network::send(nt, _eo_list_4);

  assert::Equal(t, StateFollower, c->state, nullptr);
  // follower c term is reset with leader's
  assert::Equal(t, a->Term, c->Term, nullptr);
}

// The following three tests exercise the behavior of a (pre-)candidate when its
// own self-vote is delivered back to itself after the peer has already learned
// that it has lost the election. The self-vote should be ignored in these cases.

auto TestCandidateSelfVoteAfterLostElection(ptr<testing::T> t) -> func<> {
  co_await testCandidateSelfVoteAfterLostElection(t, false);
}

auto TestCandidateSelfVoteAfterLostElectionPreVote(ptr<testing::T> t) -> func<> {
  co_await testCandidateSelfVoteAfterLostElection(t, true);
}

auto testCandidateSelfVoteAfterLostElection(ptr<testing::T> t, bool preVote) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 5, 1, _eo_call_1);
  sm->preVote = preVote;

  // n1 calls an election.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgHup);
  co_await raft::Step(sm,
    New<pb::Message>(
      pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})}));
  auto steps = raft::takeMessagesAfterAppend(sm);

  // n1 hears that n2 already won the election before it has had a
  // change to sync its vote to disk and account for its self-vote.
  // Becomes a follower.
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgHeartbeat);
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_3,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{2}),
      .Term = New<uint64_t>(sm->Term)}));
  assert::Equal(t, StateFollower, sm->state, nullptr);

  // n1 remains a follower even after its self-vote is delivered.
  co_await raft::stepOrSend(sm, steps);
  assert::Equal(t, StateFollower, sm->state, nullptr);

  // Its self-vote does not make its way to its ProgressTracker.
  auto granted = std::get<0>(tracker::ProgressTracker::TallyVotes(ptr(sm, &sm->trk)));
  assert::Zero(t, granted, nullptr);
}

auto TestCandidateDeliversPreCandidateSelfVoteAfterBecomingCandidate(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 5, 1, _eo_call_1);
  sm->preVote = true;

  // n1 calls an election.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgHup);
  co_await raft::Step(sm,
    New<pb::Message>(
      pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})}));
  assert::Equal(t, StatePreCandidate, sm->state, nullptr);
  auto steps = raft::takeMessagesAfterAppend(sm);

  // n1 receives pre-candidate votes from both other peers before
  // voting for itself. n1 becomes a candidate.
  // NB: pre-vote messages carry the local term + 1.
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgPreVoteResp);
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_3,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{2}),
      .Term = New<uint64_t>(sm->Term + 1)}));
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgPreVoteResp);
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_4,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{3}),
      .Term = New<uint64_t>(sm->Term + 1)}));
  assert::Equal(t, StateCandidate, sm->state, nullptr);

  // n1 remains a candidate even after its delayed pre-vote self-vote is
  // delivered.
  co_await raft::stepOrSend(sm, steps);
  assert::Equal(t, StateCandidate, sm->state, nullptr);

  steps = raft::takeMessagesAfterAppend(sm);

  // Its pre-vote self-vote does not make its way to its ProgressTracker.
  auto granted = std::get<0>(tracker::ProgressTracker::TallyVotes(ptr(sm, &sm->trk)));
  assert::Zero(t, granted, nullptr);

  // A single vote from n2 does not move n1 to the leader.
  auto _eo_call_5 = pb::MessageType::Enum(pb::MsgVoteResp);
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_5,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{2}),
      .Term = New<uint64_t>(sm->Term)}));
  assert::Equal(t, StateCandidate, sm->state, nullptr);

  // n1 becomes the leader once its self-vote is received because now
  // quorum is reached.
  co_await raft::stepOrSend(sm, steps);
  assert::Equal(t, StateLeader, sm->state, nullptr);
}

auto TestLeaderMsgAppSelfAckAfterTermChange(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 5, 1, _eo_call_1);
  co_await raft::becomeCandidate(sm);
  co_await raft::becomeLeader(sm);

  // n1 proposes a write.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_2,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = _eo_list_0}));
  auto steps = raft::takeMessagesAfterAppend(sm);

  // n1 hears that n2 is the new leader.
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgHeartbeat);
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_3,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{2}),
      .Term = New<uint64_t>(sm->Term + 1)}));
  assert::Equal(t, StateFollower, sm->state, nullptr);

  // n1 advances, ignoring its earlier self-ack of its MsgApp. The
  // corresponding MsgAppResp is ignored because it carries an earlier term.
  co_await raft::stepOrSend(sm, steps);
  assert::Equal(t, StateFollower, sm->state, nullptr);
}

auto TestLeaderStepdownWhenQuorumActive(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 5, 1, _eo_call_1);

  sm->checkQuorum = true;

  co_await raft::becomeCandidate(sm);
  co_await raft::becomeLeader(sm);

  for (auto i = int64_t{0}; i < sm->electionTimeout + 1; i++) {
    auto _eo_call_2 = pb::MessageType::Enum(pb::MsgHeartbeatResp);
    co_await raft::Step(sm,
      New<pb::Message>(
        pb::Message{.Type = _eo_call_2, .From = New<uint64_t>(uint64_t{2}), .Term = New<uint64_t>(sm->Term)}));
    co_await sm->tick();
  }

  assert::Equal(t, StateLeader, sm->state, nullptr);
}

auto TestLeaderStepdownWhenQuorumLost(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 5, 1, _eo_call_1);

  sm->checkQuorum = true;

  co_await raft::becomeCandidate(sm);
  co_await raft::becomeLeader(sm);

  for (auto i = int64_t{0}; i < sm->electionTimeout + 1; i++) {
    co_await sm->tick();
  }

  assert::Equal(t, StateFollower, sm->state, nullptr);
}

auto TestLeaderSupersedingWithCheckQuorum(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto a = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto b = co_await newTestRaft(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto c = co_await newTestRaft(3, 10, 1, _eo_call_5);

  a->checkQuorum = true;
  b->checkQuorum = true;
  c->checkQuorum = true;

  auto _eo_list_0 = slice<stateMachine>::of({a, b, c});
  auto nt = co_await newNetwork(_eo_list_0);
  setRandomizedElectionTimeout(b, b->electionTimeout + 1);

  for (auto i = int64_t{0}; i < b->electionTimeout; i++) {
    co_await b->tick();
  }
  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  assert::Equal(t, StateLeader, a->state, nullptr);
  assert::Equal(t, StateFollower, c->state, nullptr);

  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_7, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);

  // Peer b rejected c's vote since its electionElapsed had not reached to electionTimeout
  assert::Equal(t, StateCandidate, c->state, nullptr);

  // Letting b's electionElapsed reach to electionTimeout
  for (auto i = int64_t{0}; i < b->electionTimeout; i++) {
    co_await b->tick();
  }
  auto _eo_call_8 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_8, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_3);

  assert::Equal(t, StateLeader, c->state, nullptr);
}

auto TestLeaderElectionWithCheckQuorum(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto a = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto b = co_await newTestRaft(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto c = co_await newTestRaft(3, 10, 1, _eo_call_5);

  a->checkQuorum = true;
  b->checkQuorum = true;
  c->checkQuorum = true;

  auto _eo_list_0 = slice<stateMachine>::of({a, b, c});
  auto nt = co_await newNetwork(_eo_list_0);
  setRandomizedElectionTimeout(a, a->electionTimeout + 1);
  setRandomizedElectionTimeout(b, b->electionTimeout + 2);

  // Immediately after creation, votes are cast regardless of the
  // election timeout.
  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  assert::Equal(t, StateLeader, a->state, nullptr);
  assert::Equal(t, StateFollower, c->state, nullptr);

  // need to reset randomizedElectionTimeout larger than electionTimeout again,
  // because the value might be reset to electionTimeout since the last state changes
  setRandomizedElectionTimeout(a, a->electionTimeout + 1);
  setRandomizedElectionTimeout(b, b->electionTimeout + 2);
  for (auto i = int64_t{0}; i < a->electionTimeout; i++) {
    co_await a->tick();
  }
  for (auto i = int64_t{0}; i < b->electionTimeout; i++) {
    co_await b->tick();
  }
  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_7, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);

  assert::Equal(t, StateFollower, a->state, nullptr);
  assert::Equal(t, StateLeader, c->state, nullptr);
}

// TestFreeStuckCandidateWithCheckQuorum ensures that a candidate with a higher term
// can disrupt the leader even if the leader still "officially" holds the lease, The
// leader is expected to step down and adopt the candidate's term
auto TestFreeStuckCandidateWithCheckQuorum(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto a = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto b = co_await newTestRaft(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto c = co_await newTestRaft(3, 10, 1, _eo_call_5);

  a->checkQuorum = true;
  b->checkQuorum = true;
  c->checkQuorum = true;

  auto _eo_list_0 = slice<stateMachine>::of({a, b, c});
  auto nt = co_await newNetwork(_eo_list_0);
  setRandomizedElectionTimeout(b, b->electionTimeout + 1);

  for (auto i = int64_t{0}; i < b->electionTimeout; i++) {
    co_await b->tick();
  }
  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  network::isolate(nt, 1);
  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_7, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);

  assert::Equal(t, StateFollower, b->state, nullptr);
  assert::Equal(t, StateCandidate, c->state, nullptr);
  assert::Equal(t, b->Term + 1, c->Term, nullptr);

  // Vote again for safety
  auto _eo_call_8 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_8, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_3);

  assert::Equal(t, StateFollower, b->state, nullptr);
  assert::Equal(t, StateCandidate, c->state, nullptr);
  assert::Equal(t, b->Term + 2, c->Term, nullptr);

  network::recover(nt);
  auto _eo_call_9 = pb::MessageType::Enum(pb::MsgHeartbeat);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_9,
    .To = New<uint64_t>(uint64_t{3}),
    .From = New<uint64_t>(uint64_t{1}),
    .Term = New<uint64_t>(a->Term)})});
  co_await network::send(nt, _eo_list_4);

  // Disrupt the leader so that the stuck peer is freed
  assert::Equal(t, StateFollower, a->state, nullptr);
  assert::Equal(t, a->Term, c->Term, nullptr);

  // Vote again, should become leader this time
  auto _eo_call_10 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_5 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_10, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_5);

  assert::Equal(t, StateLeader, c->state, nullptr);
}

auto TestNonPromotableVoterWithCheckQuorum(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto a = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto b = co_await newTestRaft(2, 10, 1, _eo_call_3);

  a->checkQuorum = true;
  b->checkQuorum = true;

  auto _eo_list_0 = slice<stateMachine>::of({a, b});
  auto nt = co_await newNetwork(_eo_list_0);
  setRandomizedElectionTimeout(b, b->electionTimeout + 1);
  // Need to remove 2 again to make it a non-promotable node since newNetwork overwritten some internal states
  co_await raft::applyConfChange(b,
    pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = pb::ConfChangeType::Enum(pb::ConfChangeRemoveNode),
      .NodeId = New<uint64_t>(uint64_t{2})})));

  require::False(t, raft::promotable(b), nullptr);

  for (auto i = int64_t{0}; i < b->electionTimeout; i++) {
    co_await b->tick();
  }
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_4, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  assert::Equal(t, StateLeader, a->state, nullptr);
  assert::Equal(t, StateFollower, b->state, nullptr);
  assert::Equal(t, uint64_t{1}, b->lead, nullptr);
}

// TestDisruptiveFollower tests isolated follower,
// with slow network incoming from leader, election times out
// to become a candidate with an increased term. Then, the
// candiate's response to late leader heartbeat forces the leader
// to step down.
auto TestDisruptiveFollower(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto n1 = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto n2 = co_await newTestRaft(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto n3 = co_await newTestRaft(3, 10, 1, _eo_call_5);

  n1->checkQuorum = true;
  n2->checkQuorum = true;
  n3->checkQuorum = true;

  co_await raft::becomeFollower(n1, 1, None);
  co_await raft::becomeFollower(n2, 1, None);
  co_await raft::becomeFollower(n3, 1, None);

  auto _eo_list_0 = slice<stateMachine>::of({n1, n2, n3});
  auto nt = co_await newNetwork(_eo_list_0);

  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  // check state
  require::Equal(t, StateLeader, n1->state, nullptr);
  require::Equal(t, StateFollower, n2->state, nullptr);
  require::Equal(t, StateFollower, n3->state, nullptr);

  // etcd server "advanceTicksForElection" on restart;
  // this is to expedite campaign trigger when given larger
  // election timeouts (e.g. multi-datacenter deploy)
  // Or leader messages are being delayed while ticks elapse
  setRandomizedElectionTimeout(n3, n3->electionTimeout + 2);
  for (auto i = int64_t{0}; i < n3->randomizedElectionTimeout - 1; i++) {
    co_await n3->tick();
  }

  // ideally, before last election tick elapses,
  // the follower n3 receives "pb.MsgApp" or "pb.MsgHeartbeat"
  // from leader n1, and then resets its "electionElapsed"
  // however, last tick may elapse before receiving any
  // messages from leader, thus triggering campaign
  co_await n3->tick();

  // n1 is still leader yet
  // while its heartbeat to candidate n3 is being delayed

  // check state
  require::Equal(t, StateLeader, n1->state, nullptr);
  require::Equal(t, StateFollower, n2->state, nullptr);
  require::Equal(t, StateCandidate, n3->state, nullptr);

  // check term
  require::Equal(t, uint64_t{2}, n1->Term, nullptr);
  require::Equal(t, uint64_t{2}, n2->Term, nullptr);
  require::Equal(t, uint64_t{3}, n3->Term, nullptr);

  // while outgoing vote requests are still queued in n3,
  // leader heartbeat finally arrives at candidate n3
  // however, due to delayed network from leader, leader
  // heartbeat was sent with lower term than candidate's
  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgHeartbeat);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_7,
    .To = New<uint64_t>(uint64_t{3}),
    .From = New<uint64_t>(uint64_t{1}),
    .Term = New<uint64_t>(n1->Term)})});
  co_await network::send(nt, _eo_list_2);

  // then candidate n3 responds with "pb.MsgAppResp" of higher term
  // and leader steps down from a message with higher term
  // this is to disrupt the current leader, so that candidate
  // with higher term can be freed with following election

  // check state
  require::Equal(t, StateFollower, n1->state, nullptr);
  require::Equal(t, StateFollower, n2->state, nullptr);
  require::Equal(t, StateCandidate, n3->state, nullptr);

  // check term
  require::Equal(t, uint64_t{3}, n1->Term, nullptr);
  require::Equal(t, uint64_t{2}, n2->Term, nullptr);
  require::Equal(t, uint64_t{3}, n3->Term, nullptr);
}

// TestDisruptiveFollowerPreVote tests isolated follower,
// with slow network incoming from leader, election times out
// to become a pre-candidate with less log than current leader.
// Then pre-vote phase prevents this isolated node from forcing
// current leader to step down, thus less disruptions.
auto TestDisruptiveFollowerPreVote(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto n1 = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto n2 = co_await newTestRaft(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto n3 = co_await newTestRaft(3, 10, 1, _eo_call_5);

  n1->checkQuorum = true;
  n2->checkQuorum = true;
  n3->checkQuorum = true;

  co_await raft::becomeFollower(n1, 1, None);
  co_await raft::becomeFollower(n2, 1, None);
  co_await raft::becomeFollower(n3, 1, None);

  auto _eo_list_0 = slice<stateMachine>::of({n1, n2, n3});
  auto nt = co_await newNetwork(_eo_list_0);

  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  // check state
  require::Equal(t, StateLeader, n1->state, nullptr);
  require::Equal(t, StateFollower, n2->state, nullptr);
  require::Equal(t, StateFollower, n3->state, nullptr);

  network::isolate(nt, 3);
  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_7,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})})})});
  co_await network::send(nt, _eo_list_2);
  auto _eo_call_8 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_8,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})})})});
  co_await network::send(nt, _eo_list_3);
  auto _eo_call_9 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_9,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})})})});
  co_await network::send(nt, _eo_list_4);
  n1->preVote = true;
  n2->preVote = true;
  n3->preVote = true;
  network::recover(nt);
  auto _eo_call_10 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_5 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_10, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_5);

  // check state
  require::Equal(t, StateLeader, n1->state, nullptr);
  require::Equal(t, StateFollower, n2->state, nullptr);
  require::Equal(t, StatePreCandidate, n3->state, nullptr);

  // check term
  require::Equal(t, uint64_t{2}, n1->Term, nullptr);
  require::Equal(t, uint64_t{2}, n2->Term, nullptr);
  require::Equal(t, uint64_t{2}, n3->Term, nullptr);

  // delayed leader heartbeat does not force current leader to step down
  auto _eo_call_11 = pb::MessageType::Enum(pb::MsgHeartbeat);
  auto _eo_list_6 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_11,
    .To = New<uint64_t>(uint64_t{3}),
    .From = New<uint64_t>(uint64_t{1}),
    .Term = New<uint64_t>(n1->Term)})});
  co_await network::send(nt, _eo_list_6);
  require::Equal(t, StateLeader, n1->state, nullptr);
}

auto TestReadOnlyOptionSafe(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto a = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto b = co_await newTestRaft(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto c = co_await newTestRaft(3, 10, 1, _eo_call_5);

  auto _eo_list_0 = slice<stateMachine>::of({a, b, c});
  auto nt = co_await newNetwork(_eo_list_0);
  setRandomizedElectionTimeout(b, b->electionTimeout + 1);

  for (auto i = int64_t{0}; i < b->electionTimeout; i++) {
    co_await b->tick();
  }
  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  require::Equal(t, StateLeader, a->state, nullptr);

  struct _eo_struct_0 {
    ptr<raft> sm{};
    int64_t proposals{};
    uint64_t wri{};
    slice<uint8_t> wctx{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{a, 10, 11, eo::bytes_from_string("ctx1"s)},
    _eo_struct_0{b, 10, 21, eo::bytes_from_string("ctx2"s)},
    _eo_struct_0{c, 10, 31, eo::bytes_from_string("ctx3"s)},
    _eo_struct_0{a, 10, 41, eo::bytes_from_string("ctx4"s)},
    _eo_struct_0{b, 10, 51, eo::bytes_from_string("ctx5"s)},
    _eo_struct_0{c, 10, 61, eo::bytes_from_string("ctx6"s)},
  });

  for (auto [i, tt] : eo::range(tests)) {
    for (auto j = int64_t{0}; j < tt.proposals; j++) {
      auto _eo_call_7 = pb::MessageType::Enum(pb::MsgProp);
      auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_7,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{1}),
        .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})})})});
      co_await network::send(nt, _eo_list_2);
    }

    auto _eo_call_8 = pb::MessageType::Enum(pb::MsgReadIndex);
    auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_8,
      .To = New<uint64_t>(tt.sm->id),
      .From = New<uint64_t>(tt.sm->id),
      .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = tt.wctx})})})});
    co_await network::send(nt, _eo_list_3);

    auto r = tt.sm;
    assert::NotEmpty(t, r->readStates, slice<any>::of({"#%d"s, i}));
    auto rs = eo::at(r->readStates, 0);
    assert::Equal(t, tt.wri, rs.Index, slice<any>::of({"#%d"s, i}));
    assert::Equal(t, tt.wctx, rs.RequestCtx, slice<any>::of({"#%d"s, i}));
    r->readStates = nullptr;
  }
}

auto TestReadOnlyWithLearner(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = withLearners(slice<uint64_t>::of({2}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0, _eo_call_1}));
  auto a = co_await newTestLearnerRaft(1, 10, 1, s);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_3 = withLearners(slice<uint64_t>::of({2}));
  auto _eo_call_4 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2, _eo_call_3}));
  auto b = co_await newTestLearnerRaft(2, 10, 1, _eo_call_4);

  auto _eo_list_0 = slice<stateMachine>::of({a, b});
  auto nt = co_await newNetwork(_eo_list_0);
  setRandomizedElectionTimeout(b, b->electionTimeout + 1);

  for (auto i = int64_t{0}; i < b->electionTimeout; i++) {
    co_await b->tick();
  }
  auto _eo_call_5 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_5, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  require::Equal(t, StateLeader, a->state, nullptr);

  struct _eo_struct_0 {
    ptr<raft> sm{};
    int64_t proposals{};
    uint64_t wri{};
    slice<uint8_t> wctx{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{a, 10, 11, eo::bytes_from_string("ctx1"s)},
    _eo_struct_0{b, 10, 21, eo::bytes_from_string("ctx2"s)},
    _eo_struct_0{a, 10, 31, eo::bytes_from_string("ctx3"s)},
    _eo_struct_0{b, 10, 41, eo::bytes_from_string("ctx4"s)},
  });

  for (auto [i, tt] : eo::range(tests)) {
    for (auto j = int64_t{0}; j < tt.proposals; j++) {
      auto _eo_call_6 = pb::MessageType::Enum(pb::MsgProp);
      auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_6,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{1}),
        .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})})})});
      co_await network::send(nt, _eo_list_2);
      co_await nextEnts(a, s); // append the entries on the leader
    }

    auto _eo_call_7 = pb::MessageType::Enum(pb::MsgReadIndex);
    auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_7,
      .To = New<uint64_t>(tt.sm->id),
      .From = New<uint64_t>(tt.sm->id),
      .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = tt.wctx})})})});
    co_await network::send(nt, _eo_list_3);

    auto r = tt.sm;
    require::NotEmpty(t, r->readStates, slice<any>::of({"#%d"s, i}));
    auto rs = eo::at(r->readStates, 0);
    assert::Equal(t, tt.wri, rs.Index, slice<any>::of({"#%d"s, i}));
    assert::Equal(t, tt.wctx, rs.RequestCtx, slice<any>::of({"#%d"s, i}));
    r->readStates = nullptr;
  }
}

auto TestReadOnlyOptionLease(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto a = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto b = co_await newTestRaft(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto c = co_await newTestRaft(3, 10, 1, _eo_call_5);
  a->readOnly->option = ReadOnlyLeaseBased;
  b->readOnly->option = ReadOnlyLeaseBased;
  c->readOnly->option = ReadOnlyLeaseBased;
  a->checkQuorum = true;
  b->checkQuorum = true;
  c->checkQuorum = true;

  auto _eo_list_0 = slice<stateMachine>::of({a, b, c});
  auto nt = co_await newNetwork(_eo_list_0);
  setRandomizedElectionTimeout(b, b->electionTimeout + 1);

  for (auto i = int64_t{0}; i < b->electionTimeout; i++) {
    co_await b->tick();
  }
  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  require::Equal(t, StateLeader, a->state, nullptr);

  struct _eo_struct_0 {
    ptr<raft> sm{};
    int64_t proposals{};
    uint64_t wri{};
    slice<uint8_t> wctx{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{a, 10, 11, eo::bytes_from_string("ctx1"s)},
    _eo_struct_0{b, 10, 21, eo::bytes_from_string("ctx2"s)},
    _eo_struct_0{c, 10, 31, eo::bytes_from_string("ctx3"s)},
    _eo_struct_0{a, 10, 41, eo::bytes_from_string("ctx4"s)},
    _eo_struct_0{b, 10, 51, eo::bytes_from_string("ctx5"s)},
    _eo_struct_0{c, 10, 61, eo::bytes_from_string("ctx6"s)},
  });

  for (auto [i, tt] : eo::range(tests)) {
    for (auto j = int64_t{0}; j < tt.proposals; j++) {
      auto _eo_call_7 = pb::MessageType::Enum(pb::MsgProp);
      auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_7,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{1}),
        .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})})})});
      co_await network::send(nt, _eo_list_2);
    }

    auto _eo_call_8 = pb::MessageType::Enum(pb::MsgReadIndex);
    auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_8,
      .To = New<uint64_t>(tt.sm->id),
      .From = New<uint64_t>(tt.sm->id),
      .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = tt.wctx})})})});
    co_await network::send(nt, _eo_list_3);

    auto r = tt.sm;
    auto rs = eo::at(r->readStates, 0);
    assert::Equal(t, tt.wri, rs.Index, slice<any>::of({"#%d"s, i}));
    assert::Equal(t, tt.wctx, rs.RequestCtx, slice<any>::of({"#%d"s, i}));
    r->readStates = nullptr;
  }
}

// TestReadOnlyForNewLeader ensures that a leader only accepts MsgReadIndex message
// when it commits at least one log entry at it term.
auto TestReadOnlyForNewLeader(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    uint64_t id{};
    uint64_t committed{};
    uint64_t applied{};
    uint64_t compactIndex{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto nodeConfigs = slice<_eo_struct_0>::of({
    _eo_struct_0{1, 1, 1, 0},
    _eo_struct_0{2, 2, 2, 2},
    _eo_struct_0{3, 2, 2, 2},
  });
  auto peers = eo::make_slice<stateMachine>(0);
  for (auto [_eo_range_key, c] : eo::range(nodeConfigs)) {
    auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
    auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto _eo_list_0 = slice<uint64_t>::of({1, 1});
    require::NoError(t, co_await MemoryStorage::Append(storage, index::terms(index{1}, _eo_list_0)), nullptr);
    co_await MemoryStorage::SetHardState(storage,
      New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(uint64_t{1}), .Commit = New<uint64_t>(c.committed)}));
    if (c.compactIndex != 0) {
      co_await MemoryStorage::Compact(storage, c.compactIndex);
    }
    auto cfg = newTestConfig(c.id, 10, 1, storage);
    cfg->Applied = c.applied;
    auto raft = co_await newRaft(cfg);
    peers = eo::append(peers, {raft});
  }
  auto nt = co_await newNetwork(peers);

  // Drop MsgApp to forbid peer a to commit any log entry at its term after it becomes leader.
  network::ignore(nt, pb::MsgApp);
  // Force peer a to become leader.
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  auto sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));
  require::Equal(t, StateLeader, sm->state, nullptr);

  // Ensure peer a drops read only request.
  uint64_t windex = 4;
  auto wctx = eo::bytes_from_string("ctx"s);
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgReadIndex);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_2,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = wctx})})})});
  co_await network::send(nt, _eo_list_2);
  require::Empty(t, sm->readStates, nullptr);

  network::recover(nt);

  // Force peer a to commit a log entry at its term
  for (auto i = int64_t{0}; i < sm->heartbeatTimeout; i++) {
    co_await sm->tick();
  }
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_3,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})})})});
  co_await network::send(nt, _eo_list_3);
  require::Equal(t, uint64_t{4}, sm->raftLog->committed, nullptr);
  auto lastLogTerm =
    std::apply([&](uint64_t _eo_arg_0,
                 error _eo_arg_1) { return raftLog::zeroTermOnOutOfBounds(sm->raftLog, _eo_arg_0, _eo_arg_1); },
      co_await raftLog::term(sm->raftLog, sm->raftLog->committed));
  require::Equal(t, sm->Term, lastLogTerm, nullptr);

  // Ensure peer a processed postponed read only request after it committed an entry at its term.
  require::Len(t, sm->readStates, 1, nullptr);
  auto rs = eo::at(sm->readStates, 0);
  require::Equal(t, windex, rs.Index, nullptr);
  require::Equal(t, wctx, rs.RequestCtx, nullptr);

  // Ensure peer a accepts read only request after it committed an entry at its term.
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgReadIndex);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_4,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = wctx})})})});
  co_await network::send(nt, _eo_list_4);
  require::Len(t, sm->readStates, 2, nullptr);
  rs = eo::at(sm->readStates, 1);
  require::Equal(t, windex, rs.Index, nullptr);
  require::Equal(t, wctx, rs.RequestCtx, nullptr);
}

// TestReadOnlyDuplicateRequest ensures that sending multiple ReadIndex requests
// with the same RequestCtx does not cause invalid readStates to be returned.
auto TestReadOnlyDuplicateRequest(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r1 = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto r2 = co_await newTestRaft(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto r3 = co_await newTestRaft(3, 10, 1, _eo_call_5);
  auto _eo_list_0 = slice<stateMachine>::of({r1, r2, r3});
  auto net = co_await newNetwork(_eo_list_0);

  // These will be delayed until a new leader gets elected and commits a new entry
  auto delayedMsgs = New<slice<ptr<pb::Message>>>();

  // net hook that delays (but doesn't duplicate) only heartbeat responses
  auto delayHeartbeatResps = [=](ptr<pb::Message> m) mutable -> bool {
    if (pb::Message::GetType(m) == pb::MsgHeartbeatResp) {
      *delayedMsgs = eo::append(*delayedMsgs, {m});
      return false;
    }
    return true;
  };

  // elect r1 as leader
  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(net, _eo_list_1);

  // Create readIndexMsgA; its eventual readIndex must be least readIndexMinimumA
  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgReadIndex);
  auto readIndexMsgA = New<pb::Message>(pb::Message{.Type = _eo_call_7,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{2}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("A"s)})})});
  auto readIndexMinimumA = r1->raftLog->committed;

  // Explicitly duplicate readIndexMsgA for later; this would be done either by
  // the network itself, or by users of the raft library retrying `ReadIndex()`.
  *delayedMsgs = eo::append(*delayedMsgs, {readIndexMsgA});

  // Process readIndex request, but delay heartbeats until the end of this test
  net->msgHook = delayHeartbeatResps;
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({readIndexMsgA});
  co_await network::send(net, _eo_list_2);
  net->msgHook = nullptr; // stop delaying

  // tick and send whatever raft wants to send; this will finish processing readIndexA
  co_await r1->tick();
  co_await raft::advanceMessagesAfterAppend(r1);
  auto msgs = r1->msgs;
  r1->msgs = nullptr;
  co_await network::send(net, msgs);

  network::isolate(net, r1->id);

  // elect r2 as leader, and commit a new entry
  auto _eo_call_8 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_8, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(net, _eo_list_3);
  auto _eo_call_9 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_9,
    .To = New<uint64_t>(uint64_t{2}),
    .From = New<uint64_t>(uint64_t{2}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("someOp"s)})})})});
  co_await network::send(net, _eo_list_4);

  // Try reading from the disconnected and stale leader r1
  // Create readIndexMsgB; its eventual readIndex must be least readIndexMinimumB
  auto _eo_call_10 = pb::MessageType::Enum(pb::MsgReadIndex);
  auto readIndexMsgB = New<pb::Message>(pb::Message{.Type = _eo_call_10,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("B"s)})})});
  auto readIndexMinimumB = r2->raftLog->committed;

  auto _eo_list_5 = slice<ptr<pb::Message>>::of({readIndexMsgB});
  co_await network::send(net, _eo_list_5);
  network::recover(net);
  // First send the delayed readIndexMsgA, then the delayed heartbeats. This
  // should not cause B to be confirmed.
  co_await network::send(net, *delayedMsgs);

  // make sure the readIndexes aren't too small (which would violate linearizability)
  for (auto [_eo_range_key, rd] :
    eo::range(_eo_slices_Concat(slice<slice<ReadState>>::of({r1->readStates, r2->readStates, r3->readStates})))) {
    if (eo::string_from_bytes(rd.RequestCtx) == "A"s) {
      assert::True(t,
        rd.Index >= readIndexMinimumA,
        slice<any>::of({"readIndex for A is %v (should be >= %v)"s, rd.Index, readIndexMinimumA}));
    } else if (eo::string_from_bytes(rd.RequestCtx) == "B"s) {
      assert::True(t,
        rd.Index >= readIndexMinimumB,
        slice<any>::of({"readIndex for B is %v (should be >= %v)"s, rd.Index, readIndexMinimumB}));
    }
  }
}

auto TestLeaderAppResp(ptr<testing::T> t) -> func<> {
  // initial progress: match = 0; next = 3
  struct _eo_struct_0 {
    uint64_t index{};
    bool reject{};
    // progress
    uint64_t wmatch{};
    uint64_t wnext{};
    // message
    int64_t wmsgNum{};
    uint64_t windex{};
    uint64_t wcommitted{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{3, true, 0, 3, 0, 0, 0}, // stale resp; no replies
    _eo_struct_0{2, true, 0, 2, 1, 1, 0}, // denied resp; leader does not commit; decrease next and send probing msg
    _eo_struct_0{2, false, 2, 4, 2, 2, 2}, // accept resp; leader commits; broadcast with commit index
    // Follower is StateProbing at 0, it sends MsgAppResp for 0 (which
    // matches the pr.Match) so it is moved to StateReplicate and as many
    // entries as possible are sent to it (1, 2, and 3). Correspondingly the
    // Next is then 4 (an Entry at 4 does not exist, indicating the follower
    // will be up to date should it process the emitted MsgApp).
    _eo_struct_0{0, false, 0, 4, 1, 0, 0},
  });

  for (auto [_eo_range_key, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, ""s, [=](ptr<testing::T> t) mutable -> func<> {
      // sm term is 1 after it becomes the leader.
      // thus the last log term must be 1 to be committed.
      auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
      auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
      auto sm = co_await newTestRaft(1, 10, 1, _eo_call_1);
      auto _eo_list_0 = slice<uint64_t>::of({0, 1, 1});
      sm->raftLog =
        co_await newLog(New<MemoryStorage>(MemoryStorage{.ents = index::terms(index{0}, _eo_list_0)}), nullptr);
      co_await raft::becomeCandidate(sm);
      co_await raft::becomeLeader(sm);
      co_await raft::readMessages(sm);
      auto _eo_call_2 = pb::MessageType::Enum(pb::MsgAppResp);
      require::NoError(t,
        co_await raft::Step(sm,
          New<pb::Message>(pb::Message{
            .Type = _eo_call_2,
            .From = New<uint64_t>(uint64_t{2}),
            .Term = New<uint64_t>(sm->Term),
            .Index = New<uint64_t>(tt.index),
            .Reject = New<bool>(tt.reject),
            .RejectHint = New<uint64_t>(tt.index),
          })),
        nullptr);

      auto p = eo::map_get(sm->trk.Progress, 2);
      require::Equal(t, tt.wmatch, p->Match, nullptr);
      require::Equal(t, tt.wnext, p->Next, nullptr);

      auto msgs = co_await raft::readMessages(sm);

      require::Len(t, msgs, tt.wmsgNum, nullptr);
      for (auto [_eo_range_key, msg] : eo::range(msgs)) {
        auto _eo_call_3 = pb::Message::GetIndex(msg);
        auto _eo_call_4 = DescribeMessage(msg, nullptr);
        require::Equal(t, tt.windex, _eo_call_3, slice<any>::of({"%v"s, _eo_call_4}));
        auto _eo_call_5 = pb::Message::GetCommit(msg);
        auto _eo_call_6 = DescribeMessage(msg, nullptr);
        require::Equal(t, tt.wcommitted, _eo_call_5, slice<any>::of({"%v"s, _eo_call_6}));
      }
      co_return;
    });
  }
}

// TestBcastBeat is when the leader receives a heartbeat tick, it should
// send a MsgHeartbeat with m.Index = 0, m.LogTerm=0 and empty entries.
auto TestBcastBeat(ptr<testing::T> t) -> func<> {
  auto offset = uint64_t{1000};
  // make a state machine with log.offset = 1000
  auto s = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
      .ConfState = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2, 3})}),
      .Index = New<uint64_t>(offset),
      .Term = New<uint64_t>(uint64_t{1}),
    }),
  });
  auto storage = NewMemoryStorage();
  co_await MemoryStorage::ApplySnapshot(storage, s);
  auto sm = co_await newTestRaft(1, 10, 1, storage);
  sm->Term = 1;

  co_await raft::becomeCandidate(sm);
  co_await raft::becomeLeader(sm);
  for (auto i = int64_t{0}; i < 10; i++) {
    auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Index = New<uint64_t>(uint64_t(i) + 1)})});
    co_await mustAppendEntry(sm, _eo_list_0);
  }
  co_await raft::advanceMessagesAfterAppend(sm);

  // slow follower
  std::tie(eo::map_get(sm->trk.Progress, 2)->Match, eo::map_get(sm->trk.Progress, 2)->Next) =
    std::tuple<uint64_t, uint64_t>{5, 6};
  // normal follower
  auto _eo_call_0 = co_await raftLog::lastIndex(sm->raftLog);
  auto _eo_call_1 = co_await raftLog::lastIndex(sm->raftLog);
  std::tie(eo::map_get(sm->trk.Progress, 3)->Match, eo::map_get(sm->trk.Progress, 3)->Next) =
    std::tuple<uint64_t, uint64_t>{_eo_call_0, _eo_call_1 + 1};

  co_await raft::Step(sm, New<pb::Message>(pb::Message{.Type = pb::MessageType::Enum(pb::MsgBeat)}));
  auto msgs = co_await raft::readMessages(sm);
  require::Len(t, msgs, 2, nullptr);

  auto wantCommitMap = map<uint64_t, uint64_t>::of({
    {2, eo::min(sm->raftLog->committed, eo::map_get(sm->trk.Progress, 2)->Match)},
    {3, eo::min(sm->raftLog->committed, eo::map_get(sm->trk.Progress, 3)->Match)},
  });
  for (auto [i, m] : eo::range(msgs)) {
    auto _eo_call_2 = pb::Message::GetType(m);
    require::Equal(t, pb::MsgHeartbeat, _eo_call_2, slice<any>::of({"#%d"s, i}));
    auto _eo_call_3 = pb::Message::GetIndex(m);
    require::Zero(t, _eo_call_3, slice<any>::of({"#%d"s, i}));
    auto _eo_call_4 = pb::Message::GetLogTerm(m);
    require::Zero(t, _eo_call_4, slice<any>::of({"#%d"s, i}));

    auto _eo_call_5 = pb::Message::GetTo(m);
    auto [commit, ok] = eo::map_get_ok(wantCommitMap, _eo_call_5);
    require::True(t, ok, slice<any>::of({"#%d"s, i}));
    auto _eo_call_6 = pb::Message::GetCommit(m);
    require::Equal(t, commit, _eo_call_6, slice<any>::of({"#%d"s, i}));
    auto _eo_call_7 = pb::Message::GetTo(m);
    eo::delete_(wantCommitMap, _eo_call_7);

    auto _eo_call_8 = pb::Message::GetEntries(m);
    require::Empty(t, _eo_call_8, slice<any>::of({"#%d"s, i}));
  }
}

// TestRecvMsgBeat tests the output of the state machine when receiving MsgBeat
auto TestRecvMsgBeat(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    StateType state{};
    int64_t wMsg{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{StateLeader, 2},
    // candidate and follower should ignore MsgBeat
    _eo_struct_0{StateCandidate, 0},
    _eo_struct_0{StateFollower, 0},
  });

  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
    auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto sm = co_await newTestRaft(1, 10, 1, _eo_call_1);
    auto _eo_list_0 = slice<uint64_t>::of({0, 1, 1});
    sm->raftLog =
      co_await newLog(New<MemoryStorage>(MemoryStorage{.ents = index::terms(index{0}, _eo_list_0)}), nullptr);
    sm->Term = 1;
    sm->state = tt.state;
    if (auto _eo_switch = tt.state; _eo_switch == StateFollower) {
      sm->step = stepFollower;
    } else if (_eo_switch == StateCandidate) {
      sm->step = stepCandidate;
    } else if (_eo_switch == StateLeader) {
      sm->step = stepLeader;
    }
    auto _eo_call_2 = pb::MessageType::Enum(pb::MsgBeat);
    co_await raft::Step(sm,
      New<pb::Message>(
        pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})}));

    auto msgs = co_await raft::readMessages(sm);
    assert::Len(t, msgs, tt.wMsg, slice<any>::of({"#%d"s, i}));
    for (auto [_eo_range_key, m] : eo::range(msgs)) {
      auto _eo_call_3 = pb::Message::GetType(m);
      assert::Equal(t, pb::MsgHeartbeat, _eo_call_3, slice<any>::of({"#%d"s, i}));
    }
  }
}

auto TestLeaderIncreaseNext(ptr<testing::T> t) -> func<> {
  auto previousEnts = index::terms(index{1}, slice<uint64_t>::of({1, 2, 3}));
  struct _eo_struct_0 {
    // progress
    tracker::StateType state{};
    uint64_t next{};

    uint64_t wnext{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    // state replicate, optimistically increase next
    // previous entries + noop entry + propose + 1
    _eo_struct_0{tracker::StateReplicate, 2, uint64_t(eo::len(previousEnts) + 1 + 1 + 1)},
    // state probe, not optimistically increase next
    _eo_struct_0{tracker::StateProbe, 2, 2},
  });

  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
    auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto sm = co_await newTestRaft(1, 10, 1, _eo_call_1);
    co_await raftLog::append(sm->raftLog, previousEnts);
    co_await raft::becomeCandidate(sm);
    co_await raft::becomeLeader(sm);
    eo::map_get(sm->trk.Progress, 2)->State = tt.state;
    eo::map_get(sm->trk.Progress, 2)->Next = tt.next;
    auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_0 =
      slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
    co_await raft::Step(sm,
      New<pb::Message>(pb::Message{.Type = _eo_call_2,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{1}),
        .Entries = _eo_list_0}));

    auto p = eo::map_get(sm->trk.Progress, 2);
    assert::Equal(t, tt.wnext, p->Next, slice<any>::of({"#%d"s, i}));
  }
}

auto TestSendAppendForProgressProbe(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);
  co_await raft::readMessages(r);
  tracker::Progress::BecomeProbe(eo::map_get(r->trk.Progress, 2));

  // each round is a heartbeat
  for (auto i = int64_t{0}; i < 3; i++) {
    if (i == 0) {
      // we expect that raft will only send out one msgAPP on the first
      // loop. After that, the follower is paused until a heartbeat response is
      // received.
      auto _eo_list_0 =
        slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
      co_await mustAppendEntry(r, _eo_list_0);
      co_await raft::sendAppend(r, 2);
      auto msg = co_await raft::readMessages(r);
      assert::Len(t, msg, 1, nullptr);
      assert::Zero(t, pb::Message::GetIndex(eo::at(msg, 0)), nullptr);
    }

    assert::True(t, eo::map_get(r->trk.Progress, 2)->MsgAppFlowPaused, nullptr);
    for (auto j = int64_t{0}; j < 10; j++) {
      auto _eo_list_1 =
        slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
      co_await mustAppendEntry(r, _eo_list_1);
      co_await raft::sendAppend(r, 2);
      assert::Empty(t, co_await raft::readMessages(r), nullptr);
    }

    // do a heartbeat
    for (auto j = int64_t{0}; j < r->heartbeatTimeout; j++) {
      auto _eo_call_2 = pb::MessageType::Enum(pb::MsgBeat);
      co_await raft::Step(r,
        New<pb::Message>(
          pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})}));
    }
    assert::True(t, eo::map_get(r->trk.Progress, 2)->MsgAppFlowPaused, nullptr);

    // consume the heartbeat
    auto msg = co_await raft::readMessages(r);
    assert::Len(t, msg, 1, nullptr);
    assert::Equal(t, pb::MsgHeartbeat, pb::Message::GetType(eo::at(msg, 0)), nullptr);
  }

  // a heartbeat response will allow another message to be sent
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgHeartbeatResp);
  co_await raft::Step(r,
    New<pb::Message>(
      pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{2})}));
  auto msg = co_await raft::readMessages(r);
  assert::Len(t, msg, 1, nullptr);
  assert::Zero(t, pb::Message::GetIndex(eo::at(msg, 0)), nullptr);
  assert::True(t, eo::map_get(r->trk.Progress, 2)->MsgAppFlowPaused, nullptr);
}

auto TestSendAppendForProgressReplicate(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);
  co_await raft::readMessages(r);
  tracker::Progress::BecomeReplicate(eo::map_get(r->trk.Progress, 2));

  for (auto i = int64_t{0}; i < 10; i++) {
    auto _eo_list_0 =
      slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
    co_await mustAppendEntry(r, _eo_list_0);
    co_await raft::sendAppend(r, 2);
    auto msgs = co_await raft::readMessages(r);
    assert::Len(t, msgs, 1, slice<any>::of({"#%d"s, i}));
  }
}

auto TestSendAppendForProgressSnapshot(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);
  co_await raft::readMessages(r);
  tracker::Progress::BecomeSnapshot(eo::map_get(r->trk.Progress, 2), 10);

  for (auto i = int64_t{0}; i < 10; i++) {
    auto _eo_list_0 =
      slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
    co_await mustAppendEntry(r, _eo_list_0);
    co_await raft::sendAppend(r, 2);
    auto msgs = co_await raft::readMessages(r);
    assert::Empty(t, msgs, slice<any>::of({"#%d"s, i}));
  }
}

auto TestRecvMsgUnreachable(ptr<testing::T> t) -> func<> {
  auto previousEnts = index::terms(index{1}, slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  co_await MemoryStorage::Append(s, previousEnts);
  auto r = co_await newTestRaft(1, 10, 1, s);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);
  co_await raft::readMessages(r);
  // set node 2 to state replicate
  eo::map_get(r->trk.Progress, 2)->Match = 3;
  tracker::Progress::BecomeReplicate(eo::map_get(r->trk.Progress, 2));
  eo::map_get(r->trk.Progress, 2)->Next = 6;

  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgUnreachable);
  co_await raft::Step(r,
    New<pb::Message>(
      pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{2})}));

  assert::Equal(t, tracker::StateProbe, eo::map_get(r->trk.Progress, 2)->State, nullptr);
  auto wnext = eo::map_get(r->trk.Progress, 2)->Match + 1;
  assert::Equal(t, wnext, eo::map_get(r->trk.Progress, 2)->Next, nullptr);
}

auto TestRestore(ptr<testing::T> t) -> func<> {
  auto s = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
      .ConfState = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2, 3})}),
      .Index = New<uint64_t>(uint64_t{11}), // magic number
      .Term = New<uint64_t>(uint64_t{11}), // magic number
    }),
  });

  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 10, 1, storage);
  require::True(t, co_await raft::restore(sm, s), nullptr);

  auto _eo_call_1 = pb::Snapshot::GetMetadata(s);
  auto _eo_call_2 = pb::SnapshotMetadata::GetIndex(_eo_call_1);
  auto _eo_call_3 = co_await raftLog::lastIndex(sm->raftLog);
  assert::Equal(t, _eo_call_2, _eo_call_3, nullptr);
  auto _eo_call_4 = pb::Snapshot::GetMetadata(s);
  auto _eo_call_5 = pb::SnapshotMetadata::GetTerm(_eo_call_4);
  auto _eo_call_6 = pb::Snapshot::GetMetadata(s);
  auto _eo_call_7 = pb::SnapshotMetadata::GetIndex(_eo_call_6);
  auto _eo_call_8 = co_await raftLog::term(sm->raftLog, _eo_call_7);
  auto _eo_call_9 = std::apply(mustTerm, _eo_call_8);
  assert::Equal(t, _eo_call_5, _eo_call_9, nullptr);
  auto _eo_call_10 = pb::Snapshot::GetMetadata(s);
  auto _eo_call_11 = pb::SnapshotMetadata::GetConfState(_eo_call_10);
  auto _eo_call_12 = tracker::ProgressTracker::VoterNodes(ptr(sm, &sm->trk));
  assert::Equal(t, _eo_call_11->Voters, _eo_call_12, nullptr);

  require::False(t, co_await raft::restore(sm, s), nullptr);
  for (auto i = int64_t{0}; i < sm->randomizedElectionTimeout; i++) {
    co_await sm->tick();
  }
  assert::Equal(t, StateFollower, sm->state, nullptr);
}

// TestRestoreWithLearner restores a snapshot which contains learners.
auto TestRestoreWithLearner(ptr<testing::T> t) -> func<> {
  auto s = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
      .ConfState =
        New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2}), .Learners = slice<uint64_t>::of({3})}),
      .Index = New<uint64_t>(uint64_t{11}), // magic number
      .Term = New<uint64_t>(uint64_t{11}), // magic number
    }),
  });

  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = withLearners(slice<uint64_t>::of({3}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0, _eo_call_1}));
  auto sm = co_await newTestLearnerRaft(3, 8, 2, storage);
  assert::True(t, co_await raft::restore(sm, s), nullptr);

  auto _eo_call_2 = pb::Snapshot::GetMetadata(s);
  auto _eo_call_3 = pb::SnapshotMetadata::GetIndex(_eo_call_2);
  auto _eo_call_4 = co_await raftLog::lastIndex(sm->raftLog);
  assert::Equal(t, _eo_call_3, _eo_call_4, nullptr);
  auto _eo_call_5 = pb::Snapshot::GetMetadata(s);
  auto _eo_call_6 = pb::SnapshotMetadata::GetTerm(_eo_call_5);
  auto _eo_call_7 = pb::Snapshot::GetMetadata(s);
  auto _eo_call_8 = pb::SnapshotMetadata::GetIndex(_eo_call_7);
  auto _eo_call_9 = co_await raftLog::term(sm->raftLog, _eo_call_8);
  auto _eo_call_10 = std::apply(mustTerm, _eo_call_9);
  assert::Equal(t, _eo_call_6, _eo_call_10, nullptr);

  auto sg = tracker::ProgressTracker::VoterNodes(ptr(sm, &sm->trk));
  assert::Len(t, sg, eo::len(pb::SnapshotMetadata::GetConfState(pb::Snapshot::GetMetadata(s))->Voters), nullptr);

  auto lns = tracker::ProgressTracker::LearnerNodes(ptr(sm, &sm->trk));
  assert::Len(t, lns, eo::len(pb::SnapshotMetadata::GetConfState(pb::Snapshot::GetMetadata(s))->Learners), nullptr);

  for (auto [_eo_range_key, n] : eo::range(pb::SnapshotMetadata::GetConfState(pb::Snapshot::GetMetadata(s))->Voters)) {
    assert::False(t, eo::map_get(sm->trk.Progress, n)->IsLearner, nullptr);
  }
  for (auto [_eo_range_key, n] :
    eo::range(pb::SnapshotMetadata::GetConfState(pb::Snapshot::GetMetadata(s))->Learners)) {
    assert::True(t, eo::map_get(sm->trk.Progress, n)->IsLearner, nullptr);
  }

  assert::False(t, co_await raft::restore(sm, s), nullptr);
}

// TestRestoreWithVotersOutgoing tests if outgoing voter can receive and apply snapshot correctly.
auto TestRestoreWithVotersOutgoing(ptr<testing::T> t) -> func<> {
  auto s = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
      .ConfState = New<pb::ConfState>(
        pb::ConfState{.Voters = slice<uint64_t>::of({2, 3, 4}), .VotersOutgoing = slice<uint64_t>::of({1, 2, 3})}),
      .Index = New<uint64_t>(uint64_t{11}), // magic number
      .Term = New<uint64_t>(uint64_t{11}), // magic number
    }),
  });

  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 10, 1, storage);
  require::True(t, co_await raft::restore(sm, s), nullptr);

  auto _eo_call_1 = pb::Snapshot::GetMetadata(s);
  auto _eo_call_2 = pb::SnapshotMetadata::GetIndex(_eo_call_1);
  auto _eo_call_3 = co_await raftLog::lastIndex(sm->raftLog);
  assert::Equal(t, _eo_call_2, _eo_call_3, nullptr);
  auto _eo_call_4 = pb::Snapshot::GetMetadata(s);
  auto _eo_call_5 = pb::SnapshotMetadata::GetIndex(_eo_call_4);
  auto _eo_call_6 = co_await raftLog::term(sm->raftLog, _eo_call_5);
  auto _eo_call_7 = std::apply(mustTerm, _eo_call_6);
  auto _eo_call_8 = pb::Snapshot::GetMetadata(s);
  auto _eo_call_9 = pb::SnapshotMetadata::GetTerm(_eo_call_8);
  assert::Equal(t, _eo_call_7, _eo_call_9, nullptr);

  auto sg = tracker::ProgressTracker::VoterNodes(ptr(sm, &sm->trk));
  assert::Equal(t, slice<uint64_t>::of({1, 2, 3, 4}), sg, nullptr);

  require::False(t, co_await raft::restore(sm, s), nullptr);

  // It should not campaign before actually applying data.
  for (auto i = int64_t{0}; i < sm->randomizedElectionTimeout; i++) {
    co_await sm->tick();
  }
  assert::Equal(t, StateFollower, sm->state, nullptr);
}

// TestRestoreVoterToLearner verifies that a normal peer can be downgraded to a
// learner through a snapshot. At the time of writing, we don't allow
// configuration changes to do this directly, but note that the snapshot may
// compress multiple changes to the configuration into one: the voter could have
// been removed, then readded as a learner and the snapshot reflects both
// changes. In that case, a voter receives a snapshot telling it that it is now
// a learner. In fact, the node has to accept that snapshot, or it is
// permanently cut off from the Raft log.
auto TestRestoreVoterToLearner(ptr<testing::T> t) -> func<> {
  auto s = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
      .ConfState =
        New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2}), .Learners = slice<uint64_t>::of({3})}),
      .Index = New<uint64_t>(uint64_t{11}), // magic number
      .Term = New<uint64_t>(uint64_t{11}), // magic number
    }),
  });

  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(3, 10, 1, storage);

  assert::False(t, sm->isLearner, nullptr);
  assert::True(t, co_await raft::restore(sm, s), nullptr);
}

// TestRestoreLearnerPromotion checks that a learner can become to a follower after
// restoring snapshot.
auto TestRestoreLearnerPromotion(ptr<testing::T> t) -> func<> {
  auto s = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
      .ConfState = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2, 3})}),
      .Index = New<uint64_t>(uint64_t{11}), // magic number
      .Term = New<uint64_t>(uint64_t{11}), // magic number
    }),
  });

  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = withLearners(slice<uint64_t>::of({3}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0, _eo_call_1}));
  auto sm = co_await newTestLearnerRaft(3, 10, 1, storage);

  assert::True(t, sm->isLearner, nullptr);
  assert::True(t, co_await raft::restore(sm, s), nullptr);
  assert::False(t, sm->isLearner, nullptr);
}

// TestLearnerReceiveSnapshot tests that a learner can receive a snpahost from leader
auto TestLearnerReceiveSnapshot(ptr<testing::T> t) -> func<> {
  // restore the state machine from a snapshot so it has a compacted log and a snapshot
  auto s = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
      .ConfState =
        New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1}), .Learners = slice<uint64_t>::of({2})}),
      .Index = New<uint64_t>(uint64_t{11}), // magic number
      .Term = New<uint64_t>(uint64_t{11}), // magic number
    }),
  });

  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = withLearners(slice<uint64_t>::of({2}));
  auto store = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0, _eo_call_1}));
  auto n1 = co_await newTestLearnerRaft(1, 10, 1, store);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_3 = withLearners(slice<uint64_t>::of({2}));
  auto _eo_call_4 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2, _eo_call_3}));
  auto n2 = co_await newTestLearnerRaft(2, 10, 1, _eo_call_4);

  co_await raft::restore(n1, s);
  auto snap = raftLog::nextUnstableSnapshot(n1->raftLog);
  co_await MemoryStorage::ApplySnapshot(store, snap);
  co_await raft::appliedSnap(n1, snap);

  auto _eo_list_0 = slice<stateMachine>::of({n1, n2});
  auto nt = co_await newNetwork(_eo_list_0);

  setRandomizedElectionTimeout(n1, n1->electionTimeout);
  for (auto i = int64_t{0}; i < n1->electionTimeout; i++) {
    co_await n1->tick();
  }

  auto _eo_call_5 = pb::MessageType::Enum(pb::MsgBeat);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_5, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  assert::Equal(t, n1->raftLog->committed, n2->raftLog->committed, nullptr);
}

auto TestRestoreIgnoreSnapshot(ptr<testing::T> t) -> func<> {
  auto previousEnts = index::terms(index{1}, slice<uint64_t>::of({1, 1, 1}));
  auto commit = uint64_t{1};
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 10, 1, storage);
  co_await raftLog::append(sm->raftLog, previousEnts);
  co_await raftLog::commitTo(sm->raftLog, commit);

  auto s = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
      .ConfState = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2})}),
      .Index = New<uint64_t>(commit),
      .Term = New<uint64_t>(uint64_t{1}),
    }),
  });

  // ignore snapshot
  assert::False(t, co_await raft::restore(sm, s), nullptr);
  assert::Equal(t, sm->raftLog->committed, commit, nullptr);

  // ignore snapshot and fast forward commit
  s->Metadata->Index = New<uint64_t>(commit + 1);
  assert::False(t, co_await raft::restore(sm, s), nullptr);
  assert::Equal(t, sm->raftLog->committed, commit + 1, nullptr);
}

//@L raft_test.go:2686
auto TestProvideSnap(ptr<testing::T> t) -> func<> {
  // restore the state machine from a snapshot so it has a compacted log and a snapshot
  auto s = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
      .ConfState = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2})}),
      .Index = New<uint64_t>(uint64_t{11}), // magic number
      .Term = New<uint64_t>(uint64_t{11}), // magic number
    }),
  });
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 10, 1, storage);
  co_await raft::restore(sm, s);

  co_await raft::becomeCandidate(sm);
  co_await raft::becomeLeader(sm);

  // force set the next of node 2, so that node 2 needs a snapshot
  auto _eo_call_1 = co_await raftLog::firstIndex(sm->raftLog);
  eo::map_get(sm->trk.Progress, 2)->Next = _eo_call_1;
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgAppResp);
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_2,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{2}),
      .Index = New<uint64_t>(eo::map_get(sm->trk.Progress, 2)->Next - 1),
      .Reject = New<bool>(true)}));

  auto msgs = co_await raft::readMessages(sm);
  require::Len(t, msgs, 1, nullptr);
  auto m = eo::at(msgs, 0);
  assert::Equal(t, pb::Message::GetType(m), pb::MsgSnap, nullptr);
}

auto TestIgnoreProvidingSnap(ptr<testing::T> t) -> func<> {
  // restore the state machine from a snapshot so it has a compacted log and a snapshot
  auto s = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
      .ConfState = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2})}),
      .Index = New<uint64_t>(uint64_t{11}), // magic number
      .Term = New<uint64_t>(uint64_t{11}), // magic number
    }),
  });
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 10, 1, storage);
  co_await raft::restore(sm, s);

  co_await raft::becomeCandidate(sm);
  co_await raft::becomeLeader(sm);

  // force set the next of node 2, so that node 2 needs a snapshot
  // change node 2 to be inactive, expect node 1 ignore sending snapshot to 2
  auto _eo_call_1 = co_await raftLog::firstIndex(sm->raftLog);
  eo::map_get(sm->trk.Progress, 2)->Next = _eo_call_1 - 1;
  eo::map_get(sm->trk.Progress, 2)->RecentActive = false;

  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_2,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = _eo_list_0}));

  auto msgs = co_await raft::readMessages(sm);
  assert::Empty(t, msgs, nullptr);
}

auto TestRestoreFromSnapMsg(ptr<testing::T> t) -> func<> {
  auto s = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
      .ConfState = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2})}),
      .Index = New<uint64_t>(uint64_t{11}), // magic number
      .Term = New<uint64_t>(uint64_t{11}), // magic number
    }),
  });
  auto m = New<pb::Message>(pb::Message{.Type = pb::MessageType::Enum(pb::MsgSnap),
    .From = New<uint64_t>(uint64_t{1}),
    .Term = New<uint64_t>(uint64_t{2}),
    .Snapshot = s});

  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(2, 10, 1, _eo_call_1);
  co_await raft::Step(sm, m);

  assert::Equal(t, uint64_t{1}, sm->lead, nullptr);
  // TODO(bdarnell): what should this test?
}

auto TestSlowNodeRestore(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  network::isolate(nt, 3);
  for (auto j = int64_t{0}; j <= 100; j++) {
    auto _eo_call_1 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_1,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})})})});
    co_await network::send(nt, _eo_list_2);
  }
  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));
  co_await nextEnts(lead, eo::map_get(nt->storage, 1));
  auto _eo_call_2 = tracker::ProgressTracker::VoterNodes(ptr(lead, &lead->trk));
  co_await MemoryStorage::CreateSnapshot(eo::map_get(nt->storage, 1),
    lead->raftLog->applied,
    New<pb::ConfState>(pb::ConfState{.Voters = _eo_call_2}),
    nullptr);
  co_await MemoryStorage::Compact(eo::map_get(nt->storage, 1), lead->raftLog->applied);

  network::recover(nt);
  // send heartbeats so that the leader can learn everyone is active.
  // node 3 will only be considered as active when node 1 receives a reply from it.
  for (;;) {
    auto _eo_call_3 = pb::MessageType::Enum(pb::MsgBeat);
    auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
      pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
    co_await network::send(nt, _eo_list_3);
    if (eo::map_get(lead->trk.Progress, 3)->RecentActive) {
      break;
    }
  }

  // trigger a snapshot
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_4,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})})})});
  co_await network::send(nt, _eo_list_4);

  auto follower = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));

  // trigger a commit
  auto _eo_call_5 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_5 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_5,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})})})});
  co_await network::send(nt, _eo_list_5);
  assert::Equal(t, lead->raftLog->committed, follower->raftLog->committed, nullptr);
}

// TestStepConfig tests that when raft step msgProp in EntryConfChange type,
// it appends the entry to log and sets pendingConf to be true.
auto TestStepConfig(ptr<testing::T> t) -> func<> {
  // a raft that cannot make progress
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);
  auto index = co_await raftLog::lastIndex(r->raftLog);
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_call_3 = pb::EntryType::Enum(pb::EntryConfChange);
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Type = _eo_call_3})});
  co_await raft::Step(r,
    New<pb::Message>(pb::Message{.Type = _eo_call_2,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = _eo_list_0}));
  assert::Equal(t, index + 1, co_await raftLog::lastIndex(r->raftLog), nullptr);
  assert::Equal(t, index + 1, r->pendingConfIndex, nullptr);
}

// TestStepIgnoreConfig tests that if raft step the second msgProp in
// EntryConfChange type when the first one is uncommitted, the node will set
// the proposal to noop and keep its original state.
auto TestStepIgnoreConfig(ptr<testing::T> t) -> func<> {
  // a raft that cannot make progress
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_call_3 = pb::EntryType::Enum(pb::EntryConfChange);
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Type = _eo_call_3})});
  co_await raft::Step(r,
    New<pb::Message>(pb::Message{.Type = _eo_call_2,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = _eo_list_0}));
  auto index = co_await raftLog::lastIndex(r->raftLog);
  auto pendingConfIndex = r->pendingConfIndex;
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_call_5 = pb::EntryType::Enum(pb::EntryConfChange);
  auto _eo_list_1 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Type = _eo_call_5})});
  co_await raft::Step(r,
    New<pb::Message>(pb::Message{.Type = _eo_call_4,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = _eo_list_1}));
  auto _eo_call_6 = pb::EntryType::Enum(pb::EntryNormal);
  auto wents = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
    .Index = New<uint64_t>(uint64_t{3}),
    .Type = _eo_call_6,
    .Data = nullptr})});
  auto [ents, err] = co_await raftLog::entries(r->raftLog, index + 1, entryEncodingSize{18446744073709551615u});
  require::NoError(t, err, nullptr);
  requireEqualEntries(t, wents, ents, nullptr);
  assert::Equal(t, pendingConfIndex, r->pendingConfIndex, nullptr);
}

// TestNewLeaderPendingConfig tests that new leader sets its pendingConfigIndex
// based on uncommitted entries.
auto TestNewLeaderPendingConfig(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    bool addEntry{};
    uint64_t wpendingIndex{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{false, 0},
    _eo_struct_0{true, 1},
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
    auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
    if (tt.addEntry) {
      auto _eo_call_2 = pb::EntryType::Enum(pb::EntryNormal);
      auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Type = _eo_call_2})});
      co_await mustAppendEntry(r, _eo_list_0);
    }
    co_await raft::becomeCandidate(r);
    co_await raft::becomeLeader(r);
    assert::Equal(t, tt.wpendingIndex, r->pendingConfIndex, slice<any>::of({"#%d"s, i}));
  }
}

// TestAddNode tests that addNode could update nodes correctly.
auto TestAddNode(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = pb::ConfChangeType::Enum(pb::ConfChangeAddNode);
  auto _eo_call_3 =
    pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_2, .NodeId = New<uint64_t>(uint64_t{2})}));
  co_await raft::applyConfChange(r, _eo_call_3);
  auto nodes = tracker::ProgressTracker::VoterNodes(ptr(r, &r->trk));
  assert::Equal(t, slice<uint64_t>::of({1, 2}), nodes, nullptr);
}

// TestAddLearner tests that addLearner could update nodes correctly.
auto TestAddLearner(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
  // Add new learner peer.
  auto _eo_call_2 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_call_3 =
    pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_2, .NodeId = New<uint64_t>(uint64_t{2})}));
  co_await raft::applyConfChange(r, _eo_call_3);
  require::False(t, r->isLearner, nullptr);
  auto nodes = tracker::ProgressTracker::LearnerNodes(ptr(r, &r->trk));
  assert::Equal(t, slice<uint64_t>::of({2}), nodes, nullptr);
  require::True(t, eo::map_get(r->trk.Progress, 2)->IsLearner, nullptr);

  // Promote peer to voter.
  auto _eo_call_4 = pb::ConfChangeType::Enum(pb::ConfChangeAddNode);
  auto _eo_call_5 =
    pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_4, .NodeId = New<uint64_t>(uint64_t{2})}));
  co_await raft::applyConfChange(r, _eo_call_5);
  require::False(t, eo::map_get(r->trk.Progress, 2)->IsLearner, nullptr);

  // Demote r.
  auto _eo_call_6 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_call_7 =
    pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_6, .NodeId = New<uint64_t>(uint64_t{1})}));
  co_await raft::applyConfChange(r, _eo_call_7);
  require::True(t, eo::map_get(r->trk.Progress, 1)->IsLearner, nullptr);
  require::True(t, r->isLearner, nullptr);

  // Promote r again.
  auto _eo_call_8 = pb::ConfChangeType::Enum(pb::ConfChangeAddNode);
  auto _eo_call_9 =
    pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_8, .NodeId = New<uint64_t>(uint64_t{1})}));
  co_await raft::applyConfChange(r, _eo_call_9);
  require::False(t, eo::map_get(r->trk.Progress, 1)->IsLearner, nullptr);
  require::False(t, r->isLearner, nullptr);
}

// TestAddNodeCheckQuorum tests that addNode does not trigger a leader election
// immediately when checkQuorum is set.
auto TestAddNodeCheckQuorum(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
  r->checkQuorum = true;

  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);

  for (auto i = int64_t{0}; i < r->electionTimeout - 1; i++) {
    co_await r->tick();
  }

  auto _eo_call_2 = pb::ConfChangeType::Enum(pb::ConfChangeAddNode);
  auto _eo_call_3 =
    pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_2, .NodeId = New<uint64_t>(uint64_t{2})}));
  co_await raft::applyConfChange(r, _eo_call_3);

  // This tick will reach electionTimeout, which triggers a quorum check.
  co_await r->tick();

  // Node 1 should still be the leader after a single tick.
  assert::Equal(t, StateLeader, r->state, nullptr);

  // After another electionTimeout ticks without hearing from node 2,
  // node 1 should step down.
  for (auto i = int64_t{0}; i < r->electionTimeout; i++) {
    co_await r->tick();
  }

  assert::Equal(t, StateFollower, r->state, nullptr);
}

// TestRemoveNode tests that removeNode could update nodes and
// removed list correctly.
auto TestRemoveNode(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = pb::ConfChangeType::Enum(pb::ConfChangeRemoveNode);
  auto _eo_call_3 =
    pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_2, .NodeId = New<uint64_t>(uint64_t{2})}));
  co_await raft::applyConfChange(r, _eo_call_3);
  auto w = slice<uint64_t>::of({1});
  assert::Equal(t, w, tracker::ProgressTracker::VoterNodes(ptr(r, &r->trk)), nullptr);

  // Removing the remaining voter will panic.
  try {
    eo_defer([&] {
      auto _eo_call_4 = recover();
      assert::NotNil(t, _eo_call_4, slice<any>::of({"did not panic"s}));
    });
    auto _eo_call_5 = pb::ConfChangeType::Enum(pb::ConfChangeRemoveNode);
    auto _eo_call_6 = pb::ConfChange::AsV2(
      New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_5, .NodeId = New<uint64_t>(uint64_t{1})}));
    co_await raft::applyConfChange(r, _eo_call_6);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

// TestRemoveLearner tests that removeNode could update nodes and
// removed list correctly.
auto TestRemoveLearner(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = withLearners(slice<uint64_t>::of({2}));
  auto _eo_call_2 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0, _eo_call_1}));
  auto r = co_await newTestLearnerRaft(1, 10, 1, _eo_call_2);
  auto _eo_call_3 = pb::ConfChangeType::Enum(pb::ConfChangeRemoveNode);
  auto _eo_call_4 =
    pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_3, .NodeId = New<uint64_t>(uint64_t{2})}));
  co_await raft::applyConfChange(r, _eo_call_4);
  auto w = slice<uint64_t>::of({1});
  assert::Equal(t, w, tracker::ProgressTracker::VoterNodes(ptr(r, &r->trk)), nullptr);

  w = nullptr;
  assert::Equal(t, w, tracker::ProgressTracker::LearnerNodes(ptr(r, &r->trk)), nullptr);

  // Removing the remaining voter will panic.
  try {
    eo_defer([&] {
      auto _eo_call_5 = recover();
      assert::NotNil(t, _eo_call_5, slice<any>::of({"did not panic"s}));
    });
    auto _eo_call_6 = pb::ConfChangeType::Enum(pb::ConfChangeRemoveNode);
    auto _eo_call_7 = pb::ConfChange::AsV2(
      New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_6, .NodeId = New<uint64_t>(uint64_t{1})}));
    co_await raft::applyConfChange(r, _eo_call_7);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

auto TestPromotable(ptr<testing::T> t) -> func<> {
  auto id = uint64_t{1};
  struct _eo_struct_0 {
    slice<uint64_t> peers{};
    bool wp{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{slice<uint64_t>::of({1}), true},
    _eo_struct_0{slice<uint64_t>::of({1, 2, 3}), true},
    _eo_struct_0{slice<uint64_t>::of({}), false},
    _eo_struct_0{slice<uint64_t>::of({2, 3}), false},
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = withPeers(tt.peers);
    auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto r = co_await newTestRaft(id, 5, 1, _eo_call_1);
    auto _eo_call_2 = raft::promotable(r);
    assert::Equal(t, tt.wp, _eo_call_2, slice<any>::of({"#%d"s, i}));
  }
}

auto TestRaftNodes(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    slice<uint64_t> ids{};
    slice<uint64_t> wids{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{
      slice<uint64_t>::of({1, 2, 3}),
      slice<uint64_t>::of({1, 2, 3}),
    },
    _eo_struct_0{
      slice<uint64_t>::of({3, 2, 1}),
      slice<uint64_t>::of({1, 2, 3}),
    },
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = withPeers(tt.ids);
    auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
    auto _eo_call_2 = tracker::ProgressTracker::VoterNodes(ptr(r, &r->trk));
    assert::Equal(t, tt.wids, _eo_call_2, slice<any>::of({"#%d"s, i}));
  }
}

auto TestCampaignWhileLeader(ptr<testing::T> t) -> func<> {
  co_await testCampaignWhileLeader(t, false);
}

auto TestPreCampaignWhileLeader(ptr<testing::T> t) -> func<> {
  co_await testCampaignWhileLeader(t, true);
}

auto testCampaignWhileLeader(ptr<testing::T> t, bool preVote) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto cfg = newTestConfig(1, 5, 1, _eo_call_1);
  cfg->PreVote = preVote;
  auto r = co_await newRaft(cfg);
  assert::Equal(t, StateFollower, r->state, nullptr);
  // We don't call campaign() directly because it comes after the check
  // for our current state.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgHup);
  co_await raft::Step(r,
    New<pb::Message>(
      pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})}));
  co_await raft::advanceMessagesAfterAppend(r);
  assert::Equal(t, StateLeader, r->state, nullptr);

  auto term = r->Term;
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgHup);
  co_await raft::Step(r,
    New<pb::Message>(
      pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})}));
  co_await raft::advanceMessagesAfterAppend(r);
  assert::Equal(t, StateLeader, r->state, nullptr);
  assert::Equal(t, term, r->Term, nullptr);
}

// TestCommitAfterRemoveNode verifies that pending commands can become
// committed when a config change reduces the quorum requirements.
auto TestCommitAfterRemoveNode(ptr<testing::T> t) -> func<> {
  // Create a cluster with two nodes.
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 5, 1, s);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);

  // Begin to remove the second node.
  auto cc = New<pb::ConfChange>(pb::ConfChange{
    .Type = pb::ConfChangeType::Enum(pb::ConfChangeRemoveNode),
    .NodeId = New<uint64_t>(uint64_t{2}),
  });
  auto [ccData, err] = proto::Marshal(cc);
  require::NoError(t, err, nullptr);
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_call_2 = pb::EntryType::Enum(pb::EntryConfChange);
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Type = _eo_call_2, .Data = ccData})});
  co_await raft::Step(r,
    New<pb::Message>(pb::Message{
      .Type = _eo_call_1,
      .Entries = _eo_list_0,
    }));

  // Stabilize the log and make sure nothing is committed yet.
  require::Empty(t, co_await nextEnts(r, s), nullptr);
  auto ccIndex = co_await raftLog::lastIndex(r->raftLog);

  // While the config change is pending, make another proposal.
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_call_4 = pb::EntryType::Enum(pb::EntryNormal);
  auto _eo_list_1 =
    slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Type = _eo_call_4, .Data = eo::bytes_from_string("hello"s)})});
  co_await raft::Step(r,
    New<pb::Message>(pb::Message{
      .Type = _eo_call_3,
      .Entries = _eo_list_1,
    }));

  // Node 2 acknowledges the config change, committing it.
  co_await raft::Step(r,
    New<pb::Message>(pb::Message{
      .Type = pb::MessageType::Enum(pb::MsgAppResp),
      .From = New<uint64_t>(uint64_t{2}),
      .Index = New<uint64_t>(ccIndex),
    }));
  auto ents = co_await nextEnts(r, s);
  require::Len(t, ents, 2, nullptr);
  require::Equal(t, pb::EntryNormal, pb::Entry::GetType(eo::at(ents, 0)), nullptr);
  require::Nil(t, pb::Entry::GetData(eo::at(ents, 0)), nullptr);
  require::Equal(t, pb::EntryConfChange, pb::Entry::GetType(eo::at(ents, 1)), nullptr);

  // Apply the config change. This reduces quorum requirements so the
  // pending command can now commit.
  co_await raft::applyConfChange(r, pb::ConfChange::AsV2(cc));
  ents = co_await nextEnts(r, s);
  require::Len(t, ents, 1, nullptr);
  require::Equal(t, pb::EntryNormal, pb::Entry::GetType(eo::at(ents, 0)), nullptr);
  auto _eo_call_5 = pb::Entry::GetData(eo::at(ents, 0));
  require::Equal(t, eo::bytes_from_string("hello"s), _eo_call_5, nullptr);
}

// TestLeaderTransferToUpToDateNode verifies transferring should succeed
// if the transferee has the most up-to-date log entries when transfer starts.
auto TestLeaderTransferToUpToDateNode(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));

  require::Equal(t, uint64_t{1}, lead->lead, nullptr);

  // Transfer leadership to 2.
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(nt, _eo_list_2);

  checkLeaderTransferState(t, lead, StateFollower, 2);

  // After some log replication, transfer leadership back to 1.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_2,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})})})});
  co_await network::send(nt, _eo_list_3);

  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_4);

  checkLeaderTransferState(t, lead, StateLeader, 1);
}

// TestLeaderTransferToUpToDateNodeFromFollower verifies transferring should succeed
// if the transferee has the most up-to-date log entries when transfer starts.
// Not like TestLeaderTransferToUpToDateNode, where the leader transfer message
// is sent to the leader, in this test case every leader transfer message is sent
// to the follower.
auto TestLeaderTransferToUpToDateNodeFromFollower(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));

  require::Equal(t, uint64_t{1}, lead->lead, nullptr);

  // Transfer leadership to 2.
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(nt, _eo_list_2);

  checkLeaderTransferState(t, lead, StateFollower, 2);

  // After some log replication, transfer leadership back to 1.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_2,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})})})});
  co_await network::send(nt, _eo_list_3);

  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_4);

  checkLeaderTransferState(t, lead, StateLeader, 1);
}

// TestLeaderTransferWithCheckQuorum ensures transferring leader still works
// even the current leader is still under its leader lease
auto TestLeaderTransferWithCheckQuorum(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  for (auto i = int64_t{1}; i < 4; i++) {
    auto r = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, uint64_t(i)));
    r->checkQuorum = true;
    setRandomizedElectionTimeout(r, r->electionTimeout + i);
  }

  // Letting peer 2 electionElapsed reach to timeout so that it can vote for peer 1
  auto f = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 2));
  for (auto i = int64_t{0}; i < f->electionTimeout; i++) {
    co_await f->tick();
  }

  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));

  require::Equal(t, StateLeader, lead->state, nullptr);

  // Transfer leadership to 2.
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(nt, _eo_list_2);

  checkLeaderTransferState(t, lead, StateFollower, 2);

  // After some log replication, transfer leadership back to 1.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_2,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})})})});
  co_await network::send(nt, _eo_list_3);

  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_4);

  checkLeaderTransferState(t, lead, StateLeader, 1);
}

auto TestLeaderTransferToSlowFollower(ptr<testing::T> t) -> func<> {
  DefaultLogger::EnableDebug(defaultLogger);
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  network::isolate(nt, 3);
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_1,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})})})});
  co_await network::send(nt, _eo_list_2);

  network::recover(nt);
  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));
  require::Equal(t, uint64_t{1}, eo::map_get(lead->trk.Progress, 3)->Match, nullptr);

  // Transfer leadership to 3 when node 3 is lack of log.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_3);

  checkLeaderTransferState(t, lead, StateFollower, 3);
}

auto TestLeaderTransferAfterSnapshot(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  network::isolate(nt, 3);

  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_1,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})})})});
  co_await network::send(nt, _eo_list_2);
  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));
  co_await nextEnts(lead, eo::map_get(nt->storage, 1));
  auto _eo_call_2 = tracker::ProgressTracker::VoterNodes(ptr(lead, &lead->trk));
  co_await MemoryStorage::CreateSnapshot(eo::map_get(nt->storage, 1),
    lead->raftLog->applied,
    New<pb::ConfState>(pb::ConfState{.Voters = _eo_call_2}),
    nullptr);
  co_await MemoryStorage::Compact(eo::map_get(nt->storage, 1), lead->raftLog->applied);

  network::recover(nt);
  require::Equal(t, uint64_t{1}, eo::map_get(lead->trk.Progress, 3)->Match, nullptr);

  auto filtered = New<ptr<pb::Message>>(New<pb::Message>(pb::Message{}));
  // Snapshot needs to be applied before sending MsgAppResp
  nt->msgHook = [=](ptr<pb::Message> m) mutable -> bool {
    if (pb::Message::GetType(m) != pb::MsgAppResp || pb::Message::GetFrom(m) != 3 || pb::Message::GetReject(m)) {
      return true;
    }
    *filtered = m;
    return false;
  };
  // Transfer leadership to 3 when node 3 is lack of snapshot.
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_3);
  require::Equal(t, StateLeader, lead->state, nullptr);
  require::NotEqual(t, New<pb::Message>(pb::Message{}), *filtered, nullptr);

  // Apply snapshot and resume progress
  auto follower = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));
  auto snap = raftLog::nextUnstableSnapshot(follower->raftLog);
  co_await MemoryStorage::ApplySnapshot(eo::map_get(nt->storage, 3), snap);
  co_await raft::appliedSnap(follower, snap);
  nt->msgHook = nullptr;
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({*filtered});
  co_await network::send(nt, _eo_list_4);

  checkLeaderTransferState(t, lead, StateFollower, 3);
}

auto TestLeaderTransferToSelf(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));

  // Transfer leadership to self, there will be noop.
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_2);
  checkLeaderTransferState(t, lead, StateLeader, 1);
}

auto TestLeaderTransferToNonExistingNode(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));
  // Transfer leadership to non-existing node, there will be noop.
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{4})})});
  co_await network::send(nt, _eo_list_2);
  checkLeaderTransferState(t, lead, StateLeader, 1);
}

auto TestLeaderTransferTimeout(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  network::isolate(nt, 3);

  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));

  // Transfer leadership to isolated node, wait for timeout.
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);
  require::Equal(t, uint64_t{3}, lead->leadTransferee, nullptr);

  for (auto i = int64_t{0}; i < lead->heartbeatTimeout; i++) {
    co_await lead->tick();
  }
  require::Equal(t, uint64_t{3}, lead->leadTransferee, nullptr);

  for (auto i = int64_t{0}; i < lead->electionTimeout - lead->heartbeatTimeout; i++) {
    co_await lead->tick();
  }

  checkLeaderTransferState(t, lead, StateLeader, 1);
}

auto TestLeaderTransferIgnoreProposal(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, s);
  auto _eo_list_0 = slice<stateMachine>::of({r, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  network::isolate(nt, 3);

  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));

  co_await nextEnts(r, s); // handle empty entry

  // Transfer leadership to isolated node to let transfer pending, then send proposal.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);
  require::Equal(t, uint64_t{3}, lead->leadTransferee, nullptr);

  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_3,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})})})});
  co_await network::send(nt, _eo_list_3);
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_4 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})});
  auto err = co_await raft::Step(lead,
    New<pb::Message>(pb::Message{.Type = _eo_call_4,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = _eo_list_4}));
  require::Equal(t, ErrProposalDropped, err, nullptr);

  require::Equal(t, uint64_t{1}, eo::map_get(lead->trk.Progress, 1)->Match, nullptr);
}

auto TestLeaderTransferReceiveHigherTermVote(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  network::isolate(nt, 3);

  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));

  // Transfer leadership to isolated node to let transfer pending.
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);
  require::Equal(t, uint64_t{3}, lead->leadTransferee, nullptr);

  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_2,
    .To = New<uint64_t>(uint64_t{2}),
    .From = New<uint64_t>(uint64_t{2}),
    .Term = New<uint64_t>(uint64_t{2}),
    .Index = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_3);

  checkLeaderTransferState(t, lead, StateFollower, 2);
}

auto TestLeaderTransferRemoveNode(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  network::ignore(nt, pb::MsgTimeoutNow);

  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));

  // The leadTransferee is removed when leadship transferring.
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);
  require::Equal(t, uint64_t{3}, lead->leadTransferee, nullptr);

  auto _eo_call_2 = pb::ConfChangeType::Enum(pb::ConfChangeRemoveNode);
  auto _eo_call_3 =
    pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_2, .NodeId = New<uint64_t>(uint64_t{3})}));
  co_await raft::applyConfChange(lead, _eo_call_3);

  checkLeaderTransferState(t, lead, StateLeader, 1);
}

auto TestLeaderTransferDemoteNode(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  network::ignore(nt, pb::MsgTimeoutNow);

  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));

  // The leadTransferee is demoted when leadship transferring.
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);
  require::Equal(t, uint64_t{3}, lead->leadTransferee, nullptr);

  auto _eo_call_2 = pb::ConfChangeType::Enum(pb::ConfChangeRemoveNode);
  auto _eo_call_3 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_list_3 = slice<ptr<pb::ConfChangeSingle>>::of({
    New<pb::ConfChangeSingle>(pb::ConfChangeSingle{
      .Type = _eo_call_2,
      .NodeId = New<uint64_t>(uint64_t{3}),
    }),
    New<pb::ConfChangeSingle>(pb::ConfChangeSingle{
      .Type = _eo_call_3,
      .NodeId = New<uint64_t>(uint64_t{3}),
    }),
  });
  co_await raft::applyConfChange(lead,
    New<pb::ConfChangeV2>(pb::ConfChangeV2{
      .Changes = _eo_list_3,
    }));

  // Make the Raft group commit the LeaveJoint entry.
  co_await raft::applyConfChange(lead, New<pb::ConfChangeV2>(pb::ConfChangeV2{}));
  checkLeaderTransferState(t, lead, StateLeader, 1);
}

// TestLeaderTransferBack verifies leadership can transfer back to self when last transfer is pending.
auto TestLeaderTransferBack(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  network::isolate(nt, 3);

  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));

  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);
  require::Equal(t, uint64_t{3}, lead->leadTransferee, nullptr);

  // Transfer leadership back to self.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_3);

  checkLeaderTransferState(t, lead, StateLeader, 1);
}

// TestLeaderTransferSecondTransferToAnotherNode verifies leader can transfer to another node
// when last transfer is pending.
auto TestLeaderTransferSecondTransferToAnotherNode(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  network::isolate(nt, 3);

  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));

  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);
  require::Equal(t, uint64_t{3}, lead->leadTransferee, nullptr);

  // Transfer leadership to another node.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(nt, _eo_list_3);

  checkLeaderTransferState(t, lead, StateFollower, 2);
}

// TestLeaderTransferSecondTransferToSameNode verifies second transfer leader request
// to the same node should not extend the timeout while the first one is pending.
auto TestLeaderTransferSecondTransferToSameNode(ptr<testing::T> t) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  network::isolate(nt, 3);

  auto lead = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));

  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);
  require::Equal(t, uint64_t{3}, lead->leadTransferee, nullptr);

  for (auto i = int64_t{0}; i < lead->heartbeatTimeout; i++) {
    co_await lead->tick();
  }
  // Second transfer leadership request to the same node.
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_3);

  for (auto i = int64_t{0}; i < lead->electionTimeout - lead->heartbeatTimeout; i++) {
    co_await lead->tick();
  }

  checkLeaderTransferState(t, lead, StateLeader, 1);
}

void checkLeaderTransferState(ptr<testing::T> t, ptr<raft> r, StateType state, uint64_t lead) {
  require::Equal(t, state, r->state, nullptr);
  require::Equal(t, lead, r->lead, nullptr);
  require::Equal(t, None, r->leadTransferee, nullptr);
}

// TestTransferNonMember verifies that when a MsgTimeoutNow arrives at
// a node that has been removed from the group, nothing happens.
// (previously, if the node also got votes, it would panic as it
// transitioned to StateLeader)
auto TestTransferNonMember(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({2, 3, 4}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 5, 1, _eo_call_1);
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgTimeoutNow);
  co_await raft::Step(r,
    New<pb::Message>(
      pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{2})}));

  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgVoteResp);
  co_await raft::Step(r,
    New<pb::Message>(
      pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{2})}));
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgVoteResp);
  co_await raft::Step(r,
    New<pb::Message>(
      pb::Message{.Type = _eo_call_4, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{3})}));
  require::Equal(t, StateFollower, r->state, nullptr);
}

// TestNodeWithSmallerTermCanCompleteElection tests the scenario where a node
// that has been partitioned away (and fallen behind) rejoins the cluster at
// about the same time the leader node gets partitioned away.
// Previously the cluster would come to a standstill when run with PreVote
// enabled.
auto TestNodeWithSmallerTermCanCompleteElection(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto n1 = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto n2 = co_await newTestRaft(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto n3 = co_await newTestRaft(3, 10, 1, _eo_call_5);

  co_await raft::becomeFollower(n1, 1, None);
  co_await raft::becomeFollower(n2, 1, None);
  co_await raft::becomeFollower(n3, 1, None);

  n1->preVote = true;
  n2->preVote = true;
  n3->preVote = true;

  // cause a network partition to isolate node 3
  auto _eo_list_0 = slice<stateMachine>::of({n1, n2, n3});
  auto nt = co_await newNetwork(_eo_list_0);
  network::cut(nt, 1, 3);
  network::cut(nt, 2, 3);

  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  auto sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));
  assert::Equal(t, StateLeader, sm->state, nullptr);

  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 2));
  assert::Equal(t, StateFollower, sm->state, nullptr);

  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_7, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));
  assert::Equal(t, StatePreCandidate, sm->state, nullptr);

  auto _eo_call_8 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_8, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(nt, _eo_list_3);

  // check whether the term values are expected
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));
  assert::Equal(t, uint64_t{3}, sm->Term, nullptr);
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 2));
  assert::Equal(t, uint64_t{3}, sm->Term, nullptr);
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));
  assert::Equal(t, uint64_t{1}, sm->Term, nullptr);

  // check state
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));
  assert::Equal(t, StateFollower, sm->state, nullptr);
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 2));
  assert::Equal(t, StateLeader, sm->state, nullptr);
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));
  assert::Equal(t, StatePreCandidate, sm->state, nullptr);

  sm->logger.Infof("going to bring back peer 3 and kill peer 2"s, nullptr);
  // recover the network then immediately isolate b which is currently
  // the leader, this is to emulate the crash of b.
  network::recover(nt);
  network::cut(nt, 2, 1);
  network::cut(nt, 2, 3);

  // call for election
  auto _eo_call_9 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_9, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_4);
  auto _eo_call_10 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_5 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_10, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_5);

  // do we have a leader?
  auto sma = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));
  auto smb = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));
  assert::True(t, sma->state == StateLeader || smb->state == StateLeader, nullptr);
}

// TestPreVoteWithSplitVote verifies that after split vote, cluster can complete
// election in next round.
auto TestPreVoteWithSplitVote(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto n1 = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto n2 = co_await newTestRaft(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto n3 = co_await newTestRaft(3, 10, 1, _eo_call_5);

  co_await raft::becomeFollower(n1, 1, None);
  co_await raft::becomeFollower(n2, 1, None);
  co_await raft::becomeFollower(n3, 1, None);

  n1->preVote = true;
  n2->preVote = true;
  n3->preVote = true;

  auto _eo_list_0 = slice<stateMachine>::of({n1, n2, n3});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  // simulate leader down. followers start split vote.
  network::isolate(nt, 1);
  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_call_8 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({
    New<pb::Message>(
      pb::Message{.Type = _eo_call_7, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})}),
    New<pb::Message>(
      pb::Message{.Type = _eo_call_8, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})}),
  });
  co_await network::send(nt, _eo_list_2);

  // check whether the term values are expected
  auto sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 2));
  assert::Equal(t, uint64_t{3}, sm->Term, nullptr);
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));
  assert::Equal(t, uint64_t{3}, sm->Term, nullptr);

  // check state
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 2));
  assert::Equal(t, StateCandidate, sm->state, nullptr);
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));
  assert::Equal(t, StateCandidate, sm->state, nullptr);

  // node 2 election timeout first
  auto _eo_call_9 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_9, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(nt, _eo_list_3);

  // check whether the term values are expected
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 2));
  assert::Equal(t, uint64_t{4}, sm->Term, nullptr);
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));
  assert::Equal(t, uint64_t{4}, sm->Term, nullptr);

  // check state
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 2));
  assert::Equal(t, StateLeader, sm->state, nullptr);
  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));
  assert::Equal(t, StateFollower, sm->state, nullptr);
}

// TestPreVoteWithCheckQuorum ensures that after a node become pre-candidate,
// it will checkQuorum correctly.
auto TestPreVoteWithCheckQuorum(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto n1 = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto n2 = co_await newTestRaft(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto n3 = co_await newTestRaft(3, 10, 1, _eo_call_5);

  co_await raft::becomeFollower(n1, 1, None);
  co_await raft::becomeFollower(n2, 1, None);
  co_await raft::becomeFollower(n3, 1, None);

  n1->preVote = true;
  n2->preVote = true;
  n3->preVote = true;

  n1->checkQuorum = true;
  n2->checkQuorum = true;
  n3->checkQuorum = true;

  auto _eo_list_0 = slice<stateMachine>::of({n1, n2, n3});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  // isolate node 1. node 2 and node 3 have leader info
  network::isolate(nt, 1);

  // check state
  auto sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));
  require::Equal(t, StateLeader, sm->state, nullptr);

  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 2));
  require::Equal(t, StateFollower, sm->state, nullptr);

  sm = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));
  require::Equal(t, StateFollower, sm->state, nullptr);

  // node 2 will ignore node 3's PreVote
  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_7, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);
  auto _eo_call_8 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_8, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(nt, _eo_list_3);

  // Do we have a leader?
  assert::True(t, n2->state == StateLeader || n3->state == StateFollower, nullptr);
}

// TestLearnerCampaign verifies that a learner won't campaign even if it receives
// a MsgHup or MsgTimeoutNow.
auto TestLearnerCampaign(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto n1 = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_call_3 =
    pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_2, .NodeId = New<uint64_t>(uint64_t{2})}));
  co_await raft::applyConfChange(n1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto n2 = co_await newTestRaft(2, 10, 1, _eo_call_5);
  auto _eo_call_6 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_call_7 =
    pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_6, .NodeId = New<uint64_t>(uint64_t{2})}));
  co_await raft::applyConfChange(n2, _eo_call_7);
  auto _eo_list_0 = slice<stateMachine>::of({n1, n2});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_8 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_8, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(nt, _eo_list_1);

  require::True(t, n2->isLearner, nullptr);

  require::Equal(t, StateFollower, n2->state, nullptr);

  auto _eo_call_9 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_9, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_2);
  require::True(t, n1->state == StateLeader && n1->lead == 1, nullptr);

  // NB: TransferLeader already checks that the recipient is not a learner, but
  // the check could have happened by the time the recipient becomes a learner,
  // in which case it will receive MsgTimeoutNow as in this test case and we
  // verify that it's ignored.
  auto _eo_call_10 = pb::MessageType::Enum(pb::MsgTimeoutNow);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_10, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_3);
  require::Equal(t, StateFollower, n2->state, nullptr);
}

// simulate rolling update a cluster for Pre-Vote. cluster has 3 nodes [n1, n2, n3].
// n1 is leader with term 2
// n2 is follower with term 2
// n3 is partitioned, with term 4 and less log, state is candidate
auto newPreVoteMigrationCluster(ptr<testing::T> t) -> func<ptr<network>> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto n1 = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto n2 = co_await newTestRaft(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto n3 = co_await newTestRaft(3, 10, 1, _eo_call_5);

  co_await raft::becomeFollower(n1, 1, None);
  co_await raft::becomeFollower(n2, 1, None);
  co_await raft::becomeFollower(n3, 1, None);

  n1->preVote = true;
  n2->preVote = true;
  // We intentionally do not enable PreVote for n3, this is done so in order
  // to simulate a rolling restart process where it's possible to have a mixed
  // version cluster with replicas with PreVote enabled, and replicas without.

  auto _eo_list_0 = slice<stateMachine>::of({n1, n2, n3});
  auto nt = co_await newNetwork(_eo_list_0);
  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  // Cause a network partition to isolate n3.
  network::isolate(nt, 3);
  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_7,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("some data"s)})})})});
  co_await network::send(nt, _eo_list_2);
  auto _eo_call_8 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_8, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_3);
  auto _eo_call_9 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_9, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_4);

  // check state
  require::Equal(t, StateLeader, n1->state, nullptr);
  require::Equal(t, StateFollower, n2->state, nullptr);
  require::Equal(t, StateCandidate, n3->state, nullptr);

  // check term
  require::Equal(t, uint64_t{2}, n1->Term, nullptr);
  require::Equal(t, uint64_t{2}, n2->Term, nullptr);
  require::Equal(t, uint64_t{4}, n3->Term, nullptr);

  // Enable prevote on n3, then recover the network
  n3->preVote = true;
  network::recover(nt);

  co_return nt;
}

auto TestPreVoteMigrationCanCompleteElection(ptr<testing::T> t) -> func<> {
  auto nt = co_await newPreVoteMigrationCluster(t);

  // n1 is leader with term 2
  // n2 is follower with term 2
  // n3 is pre-candidate with term 4, and less log
  auto n2 = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 2));
  auto n3 = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));

  // simulate leader down
  network::isolate(nt, 1);

  // Call for elections from both n2 and n3.
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_0 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_0);
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(nt, _eo_list_1);

  // check state
  assert::Equal(t, StateFollower, n2->state, nullptr);
  assert::Equal(t, StatePreCandidate, n3->state, nullptr);

  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_2, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(nt, _eo_list_3);

  // Do we have a leader?
  assert::True(t, n2->state == StateLeader || n3->state == StateFollower, nullptr);
}

auto TestPreVoteMigrationWithFreeStuckPreCandidate(ptr<testing::T> t) -> func<> {
  auto nt = co_await newPreVoteMigrationCluster(t);

  // n1 is leader with term 2
  // n2 is follower with term 2
  // n3 is pre-candidate with term 4, and less log
  auto n1 = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));
  auto n2 = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 2));
  auto n3 = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 3));

  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_0 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_0);

  assert::Equal(t, StateLeader, n1->state, nullptr);
  assert::Equal(t, StateFollower, n2->state, nullptr);
  assert::Equal(t, StatePreCandidate, n3->state, nullptr);

  // Pre-Vote again for safety
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_1, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_1);

  assert::Equal(t, StateLeader, n1->state, nullptr);
  assert::Equal(t, StateFollower, n2->state, nullptr);
  assert::Equal(t, StatePreCandidate, n3->state, nullptr);

  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgHeartbeat);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_2,
    .To = New<uint64_t>(uint64_t{3}),
    .From = New<uint64_t>(uint64_t{1}),
    .Term = New<uint64_t>(n1->Term)})});
  co_await network::send(nt, _eo_list_2);

  // Disrupt the leader so that the stuck peer is freed
  assert::Equal(t, StateFollower, n1->state, nullptr);
  assert::Equal(t, n1->Term, n3->Term, nullptr);
}

auto testConfChangeCheckBeforeCampaign(ptr<testing::T> t, bool v2) -> func<> {
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto nt = co_await newNetwork(_eo_list_0);
  auto n1 = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 1));
  auto n2 = eo::type_assert<ptr<raft>>(eo::map_get(nt->peers, 2));
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);
  assert::Equal(t, StateLeader, n1->state, nullptr);

  // Begin to remove the third node.
  auto cc = New<pb::ConfChange>(pb::ConfChange{
    .Type = pb::ConfChangeType::Enum(pb::ConfChangeRemoveNode),
    .NodeId = New<uint64_t>(uint64_t{2}),
  });
  slice<uint8_t> ccData;
  error err{};
  pb::EntryType ty{};
  if (v2) {
    auto ccv2 = pb::ConfChange::AsV2(cc);
    std::tie(ccData, err) = proto::Marshal(ccv2);
    ty = pb::EntryConfChangeV2;
  } else {
    std::tie(ccData, err) = proto::Marshal(cc);
    ty = pb::EntryConfChange;
  }
  require::NoError(t, err, nullptr);
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_call_2 = pb::EntryType::Enum(ty);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{
    .Type = _eo_call_1,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{1}),
    .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Type = _eo_call_2, .Data = ccData})}),
  })});
  co_await network::send(nt, _eo_list_2);

  // Trigger campaign in node 2
  for (auto i = int64_t{0}; i < n2->randomizedElectionTimeout; i++) {
    co_await n2->tick();
  }
  // It's still follower because committed conf change is not applied.
  assert::Equal(t, StateFollower, n2->state, nullptr);

  // Transfer leadership to peer 2.
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(nt, _eo_list_3);
  assert::Equal(t, StateLeader, n1->state, nullptr);
  // It's still follower because committed conf change is not applied.
  assert::Equal(t, StateFollower, n2->state, nullptr);

  // Abort transfer leader
  for (auto i = int64_t{0}; i < n1->electionTimeout; i++) {
    co_await n1->tick();
  }

  // Advance apply
  co_await nextEnts(n2, eo::map_get(nt->storage, 2));

  // Transfer leadership to peer 2 again.
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_list_4 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_4, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{2})})});
  co_await network::send(nt, _eo_list_4);
  assert::Equal(t, StateFollower, n1->state, nullptr);
  assert::Equal(t, StateLeader, n2->state, nullptr);

  co_await nextEnts(n1, eo::map_get(nt->storage, 1));
  // Trigger campaign in node 2
  for (auto i = int64_t{0}; i < n1->randomizedElectionTimeout; i++) {
    co_await n1->tick();
  }
  assert::Equal(t, StateCandidate, n1->state, nullptr);
}

// TestConfChangeCheckBeforeCampaign tests if unapplied ConfChange is checked before campaign.
auto TestConfChangeCheckBeforeCampaign(ptr<testing::T> t) -> func<> {
  co_await testConfChangeCheckBeforeCampaign(t, false);
}

// TestConfChangeV2CheckBeforeCampaign tests if unapplied ConfChangeV2 is checked before campaign.
auto TestConfChangeV2CheckBeforeCampaign(ptr<testing::T> t) -> func<> {
  co_await testConfChangeCheckBeforeCampaign(t, true);
}

auto TestFastLogRejection(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> leaderLog{}; // Logs on the leader
    slice<ptr<pb::Entry>> followerLog{}; // Logs on the follower
    uint64_t followerCompact{}; // Index at which the follower log is compacted.
    uint64_t rejectHintTerm{}; // Expected term included in rejected MsgAppResp.
    uint64_t rejectHintIndex{}; // Expected index included in rejected MsgAppResp.
    uint64_t nextAppendTerm{}; // Expected term when leader appends after rejected.
    uint64_t nextAppendIndex{}; // Expected index when leader appends after rejected.

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{1}, slice<uint64_t>::of({1, 2, 2, 4, 4, 4, 4}));
  auto _eo_call_1 = index::terms(index{1}, slice<uint64_t>::of({1, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3}));
  auto _eo_call_2 = index::terms(index{1}, slice<uint64_t>::of({1, 2, 2, 3, 4, 4, 4, 5}));
  auto _eo_call_3 = index::terms(index{1}, slice<uint64_t>::of({1, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3}));
  auto _eo_call_4 = index::terms(index{1}, slice<uint64_t>::of({1, 1, 1, 1}));
  auto _eo_call_5 = index::terms(index{1}, slice<uint64_t>::of({1, 2, 2, 4}));
  auto _eo_call_6 = index::terms(index{1}, slice<uint64_t>::of({1, 1, 1, 1, 1, 1}));
  auto _eo_call_7 = index::terms(index{1}, slice<uint64_t>::of({1, 2, 2, 4}));
  auto _eo_call_8 = index::terms(index{1}, slice<uint64_t>::of({1, 1, 1, 1}));
  auto _eo_call_9 = index::terms(index{1}, slice<uint64_t>::of({1, 2, 2, 4, 4, 4}));
  auto _eo_call_10 = index::terms(index{1}, slice<uint64_t>::of({1, 1, 1, 4, 5}));
  auto _eo_call_11 = index::terms(index{1}, slice<uint64_t>::of({1, 1, 1, 4}));
  auto _eo_call_12 = index::terms(index{1}, slice<uint64_t>::of({2, 5, 5, 5, 5, 5, 5, 5, 5}));
  auto _eo_call_13 = index::terms(index{1}, slice<uint64_t>::of({2, 4, 4, 4, 4, 4}));
  auto _eo_call_14 = index::terms(index{1}, slice<uint64_t>::of({2, 2, 2, 2, 2}));
  auto _eo_call_15 = index::terms(index{1}, slice<uint64_t>::of({2, 4, 4, 4, 4, 4, 4, 4}));
  auto _eo_call_16 = index::terms(index{1}, slice<uint64_t>::of({1, 1, 3}));
  auto _eo_call_17 = index::terms(index{1}, slice<uint64_t>::of({1, 1, 3, 3, 3}));
  auto tests = slice<_eo_struct_0>::of({
    // This case tests that leader can find the conflict index quickly.
    // Firstly leader appends (type=MsgApp,index=7,logTerm=4, entries=...);
    // After rejected leader appends (type=MsgApp,index=3,logTerm=2).
    _eo_struct_0{
      .leaderLog = _eo_call_0,
      .followerLog = _eo_call_1,
      .rejectHintTerm = 3,
      .rejectHintIndex = 7,
      .nextAppendTerm = 2,
      .nextAppendIndex = 3,
    },
    // This case tests that leader can find the conflict index quickly.
    // Firstly leader appends (type=MsgApp,index=8,logTerm=5, entries=...);
    // After rejected leader appends (type=MsgApp,index=4,logTerm=3).
    _eo_struct_0{
      .leaderLog = _eo_call_2,
      .followerLog = _eo_call_3,
      .rejectHintTerm = 3,
      .rejectHintIndex = 8,
      .nextAppendTerm = 3,
      .nextAppendIndex = 4,
    },
    // This case tests that follower can find the conflict index quickly.
    // Firstly leader appends (type=MsgApp,index=4,logTerm=1, entries=...);
    // After rejected leader appends (type=MsgApp,index=1,logTerm=1).
    _eo_struct_0{
      .leaderLog = _eo_call_4,
      .followerLog = _eo_call_5,
      .rejectHintTerm = 1,
      .rejectHintIndex = 1,
      .nextAppendTerm = 1,
      .nextAppendIndex = 1,
    },
    // This case is similar to the previous case. However, this time, the
    // leader has a longer uncommitted log tail than the follower.
    // Firstly leader appends (type=MsgApp,index=6,logTerm=1, entries=...);
    // After rejected leader appends (type=MsgApp,index=1,logTerm=1).
    _eo_struct_0{
      .leaderLog = _eo_call_6,
      .followerLog = _eo_call_7,
      .rejectHintTerm = 1,
      .rejectHintIndex = 1,
      .nextAppendTerm = 1,
      .nextAppendIndex = 1,
    },
    // This case is similar to the previous case. However, this time, the
    // follower has a longer uncommitted log tail than the leader.
    // Firstly leader appends (type=MsgApp,index=4,logTerm=1, entries=...);
    // After rejected leader appends (type=MsgApp,index=1,logTerm=1).
    _eo_struct_0{
      .leaderLog = _eo_call_8,
      .followerLog = _eo_call_9,
      .rejectHintTerm = 1,
      .rejectHintIndex = 1,
      .nextAppendTerm = 1,
      .nextAppendIndex = 1,
    },
    // An normal case that there are no log conflicts.
    // Firstly leader appends (type=MsgApp,index=5,logTerm=5, entries=...);
    // After rejected leader appends (type=MsgApp,index=4,logTerm=4).
    _eo_struct_0{
      .leaderLog = _eo_call_10,
      .followerLog = _eo_call_11,
      .rejectHintTerm = 4,
      .rejectHintIndex = 4,
      .nextAppendTerm = 4,
      .nextAppendIndex = 4,
    },
    // Test case from example comment in stepLeader (on leader).
    _eo_struct_0{
      .leaderLog = _eo_call_12,
      .followerLog = _eo_call_13,
      .rejectHintTerm = 4,
      .rejectHintIndex = 6,
      .nextAppendTerm = 2,
      .nextAppendIndex = 1,
    },
    // Test case from example comment in handleAppendEntries (on follower).
    _eo_struct_0{
      .leaderLog = _eo_call_14,
      .followerLog = _eo_call_15,
      .rejectHintTerm = 2,
      .rejectHintIndex = 1,
      .nextAppendTerm = 2,
      .nextAppendIndex = 1,
    },
    // A case when a stale MsgApp from leader arrives after the corresponding
    // log index got compacted.
    // A stale (type=MsgApp,index=3,logTerm=3,entries=[(term=3,index=4)]) is
    // delivered to a follower who has already compacted beyond log index 3. The
    // MsgAppResp rejection will return same index=3, with logTerm=0. The leader
    // will rollback by one entry, and send MsgApp with index=2,logTerm=1.
    _eo_struct_0{
      .leaderLog = _eo_call_16,
      .followerLog = _eo_call_17,
      .followerCompact = 5, // entries <= index 5 are compacted
      .rejectHintTerm = 0,
      .rejectHintIndex = 3,
      .nextAppendTerm = 1,
      .nextAppendIndex = 2,
    },
  });

  for (auto [_eo_range_key, test] : eo::range(tests)) {
    co_await testing::T::Run(t, ""s, [=](ptr<testing::T> t) mutable -> func<> {
      auto s1 = NewMemoryStorage();
      s1->snapshot->Metadata->ConfState = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2, 3})});
      co_await MemoryStorage::Append(s1, test.leaderLog);
      auto last = eo::at(test.leaderLog, eo::len(test.leaderLog) - 1);
      co_await MemoryStorage::SetHardState(s1,
        New<pb::HardState>(pb::HardState{
          .Term = New<uint64_t>(pb::Entry::GetTerm(last) - 1),
          .Commit = New<uint64_t>(pb::Entry::GetIndex(last)),
        }));
      auto n1 = co_await newTestRaft(1, 10, 1, s1);
      co_await raft::becomeCandidate(n1); // bumps Term to last.GetTerm()
      co_await raft::becomeLeader(n1);

      auto s2 = NewMemoryStorage();
      s2->snapshot->Metadata->ConfState = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2, 3})});
      co_await MemoryStorage::Append(s2, test.followerLog);
      co_await MemoryStorage::SetHardState(s2,
        New<pb::HardState>(pb::HardState{
          .Term = New<uint64_t>(pb::Entry::GetTerm(last)),
          .Vote = New<uint64_t>(uint64_t{1}),
          .Commit = New<uint64_t>(uint64_t{0}),
        }));
      auto n2 = co_await newTestRaft(2, 10, 1, s2);
      if (test.followerCompact != 0) {
        co_await MemoryStorage::Compact(s2, test.followerCompact);
        // NB: the state of n2 after this compaction isn't realistic because the
        // commit index is still at 0. We do this to exercise a "doesn't happen"
        // edge case behaviour, in case it still does happen in some other way.
      }

      auto _eo_call_18 = pb::MessageType::Enum(pb::MsgHeartbeat);
      auto _eo_call_19 = co_await raft::Step(n2,
        New<pb::Message>(
          pb::Message{.Type = _eo_call_18, .To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{1})}));
      require::NoError(t, _eo_call_19, nullptr);
      auto msgs = co_await raft::readMessages(n2);
      require::Len(t, msgs, 1, slice<any>::of({"can't read 1 message from peer 2"s}));
      require::Equal(t, pb::MsgHeartbeatResp, pb::Message::GetType(eo::at(msgs, 0)), nullptr);

      require::NoError(t, co_await raft::Step(n1, eo::at(msgs, 0)), nullptr);
      msgs = co_await raft::readMessages(n1);
      require::Len(t, msgs, 1, slice<any>::of({"can't read 1 message from peer 1"s}));
      require::Equal(t, pb::MsgApp, pb::Message::GetType(eo::at(msgs, 0)), nullptr);

      auto _eo_call_20 = co_await raft::Step(n2, eo::at(msgs, 0));
      require::NoError(t, _eo_call_20, slice<any>::of({"peer 2 step append fail"s}));
      msgs = co_await raft::readMessages(n2);
      require::Len(t, msgs, 1, slice<any>::of({"can't read 1 message from peer 2"s}));
      require::Equal(t, pb::MsgAppResp, pb::Message::GetType(eo::at(msgs, 0)), nullptr);
      auto _eo_call_21 = pb::Message::GetReject(eo::at(msgs, 0));
      require::True(t, _eo_call_21, slice<any>::of({"expected rejected append response from peer 2"s}));
      auto _eo_call_22 = pb::Message::GetLogTerm(eo::at(msgs, 0));
      require::Equal(t, test.rejectHintTerm, _eo_call_22, slice<any>::of({"hint log term mismatch"s}));
      auto _eo_call_23 = pb::Message::GetRejectHint(eo::at(msgs, 0));
      require::Equal(t, test.rejectHintIndex, _eo_call_23, slice<any>::of({"hint log index mismatch"s}));

      auto _eo_call_24 = co_await raft::Step(n1, eo::at(msgs, 0));
      require::NoError(t, _eo_call_24, slice<any>::of({"peer 1 step append fail"s}));
      msgs = co_await raft::readMessages(n1);
      require::Equal(t, test.nextAppendTerm, pb::Message::GetLogTerm(eo::at(msgs, 0)), nullptr);
      require::Equal(t, test.nextAppendIndex, pb::Message::GetIndex(eo::at(msgs, 0)), nullptr);
      co_return;
    });
  }
}

//@L raft_test.go:3947
auto entsWithConfig(fn<void(ptr<Config>)> configFunc, slice<uint64_t> terms) -> func<ptr<raft>> {
  auto storage = NewMemoryStorage();
  for (auto [i, term] : eo::range(terms)) {
    auto _eo_list_0 = slice<ptr<pb::Entry>>::of(
      {New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(term), .Index = New<uint64_t>(uint64_t(i + 1))})});
    co_await MemoryStorage::Append(storage, _eo_list_0);
  }
  auto cfg = newTestConfig(1, 5, 1, storage);
  if (configFunc != nullptr) {
    configFunc(cfg);
  }
  auto sm = co_await newRaft(cfg);
  co_await raft::reset(sm, eo::at(terms, eo::len(terms) - 1));
  co_return sm;
}

// votedWithConfig creates a raft state machine with Vote and Term set
// to the given value but no log entries (indicating that it voted in
// the given term but has not received any logs).
auto votedWithConfig(fn<void(ptr<Config>)> configFunc, uint64_t vote, uint64_t term) -> func<ptr<raft>> {
  auto storage = NewMemoryStorage();
  co_await MemoryStorage::SetHardState(storage,
    New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(term), .Vote = New<uint64_t>(vote)}));
  auto cfg = newTestConfig(1, 5, 1, storage);
  if (configFunc != nullptr) {
    configFunc(cfg);
  }
  auto sm = co_await newRaft(cfg);
  co_await raft::reset(sm, term);
  co_return sm;
}

//@L raft_test.go:3976
auto TestLogReplicationWithReorderedMessage(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r1 = co_await newTestRaft(1, 10, 1, _eo_call_1);
  co_await raft::becomeCandidate(r1);
  co_await raft::becomeLeader(r1);
  co_await raft::readMessages(r1);
  tracker::Progress::BecomeReplicate(eo::map_get(r1->trk.Progress, 2));

  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto r2 = co_await newTestRaft(2, 10, 1, _eo_call_3);

  // r1 sends 2 MsgApp messages to r2.
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
  co_await mustAppendEntry(r1, _eo_list_0);
  co_await raft::sendAppend(r1, 2);
  auto req1 = co_await expectOneMessage(t, r1);
  auto _eo_list_1 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
  co_await mustAppendEntry(r1, _eo_list_1);
  co_await raft::sendAppend(r1, 2);
  auto req2 = co_await expectOneMessage(t, r1);

  // r2 receives the second MsgApp first due to reordering.
  co_await raft::Step(r2, req2);
  auto resp2 = co_await expectOneMessage(t, r2);
  // r2 rejects req2
  require::True(t, pb::Message::GetReject(resp2), nullptr);
  require::Zero(t, pb::Message::GetRejectHint(resp2), nullptr);
  require::Equal(t, uint64_t{2}, pb::Message::GetIndex(resp2), nullptr);

  // r2 handles the first MsgApp and responses to r1.
  // And r1 updates match index accordingly.
  co_await raft::Step(r2, req1);
  auto m = co_await expectOneMessage(t, r2);
  require::False(t, pb::Message::GetReject(m), nullptr);
  require::Equal(t, uint64_t{2}, pb::Message::GetIndex(m), nullptr);
  co_await raft::Step(r1, m);
  co_await expectOneMessage(t, r1);
  require::Equal(t, uint64_t{2}, eo::map_get(r1->trk.Progress, 2)->Match, nullptr);

  // r1 observes a transient network issue to r2, hence transits to probe state.
  auto _eo_call_4 = pb::MessageType::Enum(pb::MsgUnreachable);
  co_await raft::Step(r1,
    New<pb::Message>(
      pb::Message{.Type = _eo_call_4, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{2})}));
  require::Equal(t, tracker::StateProbe, eo::map_get(r1->trk.Progress, 2)->State, nullptr);

  // now r1 receives the delayed resp2.
  co_await raft::Step(r1, resp2);
  m = co_await expectOneMessage(t, r1);
  // r1 shall re-send MsgApp from match index even if resp2's reject hint is less than matching index.
  auto _eo_call_5 = pb::Message::GetIndex(m);
  require::Equal(t, eo::map_get(r1->trk.Progress, 2)->Match, _eo_call_5, nullptr);
}

//@L raft_test.go:4022
auto expectOneMessage(ptr<testing::T> t, ptr<raft> r) -> func<ptr<pb::Message>> {
  auto msgs = co_await raft::readMessages(r);
  require::Len(t, msgs, 1, slice<any>::of({"expect one message"s}));
  co_return eo::at(msgs, 0);
}

// newNetwork initializes a network from peers.
// A nil node will be replaced with a new *stateMachine.
// A *stateMachine will get its k, id.
// When using stateMachine, the address list is always [1, n].
auto newNetwork(slice<stateMachine> peers) -> func<ptr<network>> {
  co_return co_await newNetworkWithConfig(nullptr, peers);
}

// newNetworkWithConfig is like newNetwork but calls the given func to
// modify the configuration of any state machines it creates.
auto newNetworkWithConfig(fn<void(ptr<Config>)> configFunc, slice<stateMachine> peers) -> func<ptr<network>> {
  auto size = eo::len(peers);
  auto peerAddrs = idsBySize(size);

  auto npeers = eo::make_map<uint64_t, stateMachine>(size);
  auto nstorage = eo::make_map<uint64_t, ptr<MemoryStorage>>(size);

  for (auto [j, p] : eo::range(peers)) {
    auto id = eo::at(peerAddrs, j);
    if (auto _eo_type_switch = p; _eo_type_switch == nullptr) {
      auto _eo_call_0 = withPeers(peerAddrs);
      auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
      eo::map_entry(nstorage, id) = _eo_call_1;
      auto cfg = newTestConfig(id, 10, 1, eo::map_get(nstorage, id));
      if (configFunc != nullptr) {
        configFunc(cfg);
      }
      auto sm = co_await newRaft(cfg);
      eo::map_entry(npeers, id) = sm;
    } else if (eo::holds<ptr<raft>>(_eo_type_switch)) {
      auto v = eo::type_assert<ptr<raft>>(_eo_type_switch);
      // TODO(tbg): this is all pretty confused. Clean this up.
      auto learners = eo::make_map<uint64_t, bool>(eo::len(v->trk.Config.Learners));
      for (auto [i, _eo_range_value] : eo::range(v->trk.Config.Learners)) {
        eo::map_entry(learners, i) = true;
      }
      v->id = id;
      v->trk = tracker::MakeProgressTracker(v->trk.MaxInflight, v->trk.MaxInflightBytes);
      if (eo::len(learners) > 0) {
        v->trk.Config.Learners = map<uint64_t, eo::empty_struct>::of({});
      }
      for (auto i = int64_t{0}; i < size; i++) {
        auto pr = New<tracker::Progress>(tracker::Progress{});
        if (auto ok = eo::map_get_ok(learners, eo::at(peerAddrs, i)).second; ok) {
          pr->IsLearner = true;
          eo::map_entry(v->trk.Config.Learners, eo::at(peerAddrs, i)) = eo::empty_struct{};
        } else {
          eo::map_entry(eo::at(v->trk.Config.Voters, 0), eo::at(peerAddrs, i)) = eo::empty_struct{};
        }
        eo::map_entry(v->trk.Progress, eo::at(peerAddrs, i)) = pr;
      }
      co_await raft::reset(v, v->Term);
      eo::map_entry(npeers, id) = v;
    } else if (eo::holds<ptr<blackHole>>(_eo_type_switch)) {
      auto v = eo::type_assert<ptr<blackHole>>(_eo_type_switch);
      eo::map_entry(npeers, id) = v;
    } else {
      panic(fmt::Sprintf("unexpected state machine type: %T"s, p));
    }
  }
  co_return New<network>(network{
    .peers = npeers,
    .storage = nstorage,
    .dropm = eo::make_map<connem, double>(),
    .ignorem = eo::make_map<pb::MessageType, bool>(),
  });
}

void preVoteConfig(ptr<Config> c) {
  c->PreVote = true;
}

auto network::send(ptr<network> nw, slice<ptr<pb::Message>> msgs) -> func<> {
  while (eo::len(msgs) > 0) {
    auto m = eo::at(msgs, 0);
    auto _eo_call_0 = pb::Message::GetTo(m);
    auto p = eo::map_get(nw->peers, _eo_call_0);
    if (nw->t != nullptr) {
      testing::T::Log(nw->t, slice<any>::of({DescribeMessage(m, nullptr)}));
    }
    co_await p.Step(m);
    co_await p.advanceMessagesAfterAppend();
    auto _eo_call_1 = network::filter(nw, co_await p.readMessages());
    msgs = eo::append_slice(eo::subslice(msgs, 1), _eo_call_1);
  }
}

void network::drop(ptr<network> nw, uint64_t from, uint64_t to, double perc) {
  eo::map_entry(nw->dropm, connem{from, to}) = perc;
}

void network::cut(ptr<network> nw, uint64_t one, uint64_t other) {
  network::drop(nw, one, other, 2.0); // always drop
  network::drop(nw, other, one, 2.0); // always drop
}

void network::isolate(ptr<network> nw, uint64_t id) {
  for (auto i = int64_t{0}; i < eo::len(nw->peers); i++) {
    auto nid = uint64_t(i) + 1;
    if (nid != id) {
      network::drop(nw, id, nid, 1.0); // always drop
      network::drop(nw, nid, id, 1.0); // always drop
    }
  }
}

void network::ignore(ptr<network> nw, pb::MessageType t) {
  eo::map_entry(nw->ignorem, t) = true;
}

void network::recover(ptr<network> nw) {
  nw->dropm = eo::make_map<connem, double>();
  nw->ignorem = eo::make_map<pb::MessageType, bool>();
}

auto network::filter(ptr<network> nw, slice<ptr<pb::Message>> msgs) -> slice<ptr<pb::Message>> {
  slice<ptr<pb::Message>> mm{};
  for (auto [_eo_range_key, m] : eo::range(msgs)) {
    auto _eo_call_0 = pb::Message::GetType(m);
    if (eo::map_get(nw->ignorem, _eo_call_0)) {
      continue;
    }
    if (auto _eo_switch = pb::Message::GetType(m); _eo_switch == pb::MsgHup) {
      // hups never go over the network, so don't drop them but panic
      panic("unexpected msgHup"s);
    } else {
      auto _eo_call_1 = pb::Message::GetFrom(m);
      auto _eo_call_2 = pb::Message::GetTo(m);
      auto perc = eo::map_get(nw->dropm, connem{_eo_call_1, _eo_call_2});
      if (auto n = math::rand::Float64(); n < perc) {
        continue;
      }
    }
    if (nw->msgHook != nullptr) {
      if (!nw->msgHook(m)) {
        continue;
      }
    }
    mm = eo::append(mm, {m});
  }
  return mm;
}

auto blackHole::Step(blackHole _eo_receiver, ptr<pb::Message> _eo_arg_0) -> func<error> {
  co_return nullptr;
}

auto blackHole::readMessages(blackHole _eo_receiver) -> func<slice<ptr<pb::Message>>> {
  co_return nullptr;
}

auto blackHole::advanceMessagesAfterAppend(blackHole _eo_receiver) -> func<> {
  co_return;
}

auto idsBySize(int64_t size) -> slice<uint64_t> {
  auto ids = eo::make_slice<uint64_t>(size);
  for (auto i = int64_t{0}; i < size; i++) {
    eo::at(ids, i) = 1 + uint64_t(i);
  }
  return ids;
}

// setRandomizedElectionTimeout set up the value by caller instead of choosing
// by system, in some test scenario we need to fill in some expected value to
// ensure the certainty
void setRandomizedElectionTimeout(ptr<raft> r, int64_t v) {
  r->randomizedElectionTimeout = v;
}

// SetRandomizedElectionTimeout is like setRandomizedElectionTimeout, but
// exported for use by tests that are not in the raft package, using RawNode.
void SetRandomizedElectionTimeout(ptr<RawNode> r, int64_t v) {
  setRandomizedElectionTimeout(r->raft, v);
}

auto newTestConfig(uint64_t id, int64_t election, int64_t heartbeat, Storage storage) -> ptr<Config> {
  return New<Config>(Config{
    .ID = id,
    .ElectionTick = election,
    .HeartbeatTick = heartbeat,
    .Storage = storage,
    .MaxSizePerMsg = 18446744073709551615u,
    .MaxInflightMsgs = 256,
  });
}

auto withPeers(slice<uint64_t> peers) -> testMemoryStorageOptions {
  return [=](ptr<MemoryStorage> ms) mutable { ms->snapshot->Metadata->ConfState->Voters = peers; };
}

auto withLearners(slice<uint64_t> learners) -> testMemoryStorageOptions {
  return [=](ptr<MemoryStorage> ms) mutable { ms->snapshot->Metadata->ConfState->Learners = learners; };
}

auto newTestMemoryStorage(slice<testMemoryStorageOptions> opts) -> ptr<MemoryStorage> {
  auto ms = NewMemoryStorage();
  for (auto [_eo_range_key, o] : eo::range(opts)) {
    o(ms);
  }
  return ms;
}

auto newTestRaft(uint64_t id, int64_t election, int64_t heartbeat, Storage storage) -> func<ptr<raft>> {
  co_return co_await newRaft(newTestConfig(id, election, heartbeat, storage));
}

auto newTestLearnerRaft(uint64_t id, int64_t election, int64_t heartbeat, Storage storage) -> func<ptr<raft>> {
  auto cfg = newTestConfig(id, election, heartbeat, storage);
  co_return co_await newRaft(cfg);
}

// newTestRawNode sets up a RawNode with the given peers. The configuration will
// not be reflected in the Storage.
auto newTestRawNode(uint64_t id, int64_t election, int64_t heartbeat, Storage storage) -> func<ptr<RawNode>> {
  auto cfg = newTestConfig(id, election, heartbeat, storage);
  auto [rn, err] = co_await NewRawNode(cfg);
  if (err != nullptr) {
    panic(err);
  }
  co_return rn;
}

} // namespace go_etcd_io_raft_v3
