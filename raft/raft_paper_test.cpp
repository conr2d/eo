//@L raft_paper_test.go:1

/*
This file contains tests which verify that the scenarios described
in the raft paper (https://raft.github.io/raft.pdf) are
handled by the raft implementation correctly. Each test focuses on
several sentences written in the paper. This could help us to prevent
most implementation bugs.

Each test is composed of three parts: init, test and check.
Init part uses simple and understandable way to simulate the init state.
Test part uses Step function to generate the scenario. Check part checks
outgoing messages and state.
*/

#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

// sort.Sort(data): the Eo library has no sort package. Go's sort.Sort sorts a slice of at most 12
// elements by insertion sort, through the methods of data, which this does in the same steps. Every
// call in this file sorts at most 4 elements.
static void _eo_sort_Sort(messageSlice data) {
  auto n = messageSlice::Len(data);
  if (n > 12) {
    panic("_eo_sort_Sort: more than 12 elements"s);
  }
  for (auto i = int64_t{1}; i < n; i++) {
    for (auto j = i; j > 0 && messageSlice::Less(data, j, j - 1); j--) {
      messageSlice::Swap(data, j, j - 1);
    }
  }
}

auto TestFollowerUpdateTermFromMessage(ptr<testing::T> t) -> func<> {
  co_await testUpdateTermFromMessage(t, StateFollower);
}
auto TestCandidateUpdateTermFromMessage(ptr<testing::T> t) -> func<> {
  co_await testUpdateTermFromMessage(t, StateCandidate);
}
auto TestLeaderUpdateTermFromMessage(ptr<testing::T> t) -> func<> {
  co_await testUpdateTermFromMessage(t, StateLeader);
}

// testUpdateTermFromMessage tests that if one server’s current term is
// smaller than the other’s, then it updates its current term to the larger
// value. If a candidate or leader discovers that its term is out of date,
// it immediately reverts to follower state.
// Reference: section 5.1
auto testUpdateTermFromMessage(ptr<testing::T> t, StateType state) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
  if (auto _eo_switch = state; _eo_switch == StateFollower) {
    co_await raft::becomeFollower(r, 1, 2);
  } else if (_eo_switch == StateCandidate) {
    co_await raft::becomeCandidate(r);
  } else if (_eo_switch == StateLeader) {
    co_await raft::becomeCandidate(r);
    co_await raft::becomeLeader(r);
  }

  co_await raft::Step(r,
    New<pb::Message>(pb::Message{.Type = pb::MessageType::Enum(pb::MsgApp), .Term = New<uint64_t>(uint64_t{2})}));

  assert::Equal(t, uint64_t{2}, r->Term, nullptr);
  assert::Equal(t, StateFollower, r->state, nullptr);
}

// TestRejectStaleTermMessage tests that if a server receives a request with
// a stale term number, it rejects the request.
// Our implementation ignores the request instead.
// Reference: section 5.1
auto TestRejectStaleTermMessage(ptr<testing::T> t) -> func<> {
  auto called = New<bool>(false);
  auto fakeStep = [=](ptr<raft> _eo_arg_0, ptr<pb::Message> _eo_arg_1) mutable -> error {
    *called = true;
    return nullptr;
  };
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
  r->step = fakeStep;
  co_await raft::loadState(r, New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(uint64_t{2})}));

  co_await raft::Step(r,
    New<pb::Message>(pb::Message{.Type = pb::MessageType::Enum(pb::MsgApp), .Term = New<uint64_t>(r->Term - 1)}));

  assert::False(t, *called, nullptr);
}

// TestStartAsFollower tests that when servers start up, they begin as followers.
// Reference: section 5.2
auto TestStartAsFollower(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
  assert::Equal(t, StateFollower, r->state, nullptr);
}

// TestLeaderBcastBeat tests that if the leader receives a heartbeat tick,
// it will send a MsgHeartbeat with m.Index = 0, m.LogTerm=0 and empty entries
// as heartbeat to all followers.
// Reference: section 5.2
auto TestLeaderBcastBeat(ptr<testing::T> t) -> func<> {
  // heartbeat interval
  auto hi = int64_t{1};
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, hi, _eo_call_1);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);
  for (auto i = int64_t{0}; i < 10; i++) {
    auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Index = New<uint64_t>(uint64_t(i) + 1)})});
    co_await mustAppendEntry(r, _eo_list_0);
  }

  for (auto i = int64_t{0}; i < hi; i++) {
    co_await r->tick();
  }

  auto msgs = co_await raft::readMessages(r);
  _eo_sort_Sort(messageSlice(msgs));
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgHeartbeat);
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgHeartbeat);
  assert::Equal(t,
    slice<ptr<pb::Message>>::of({
      New<pb::Message>(pb::Message{.Type = _eo_call_2,
        .To = New<uint64_t>(uint64_t{2}),
        .From = New<uint64_t>(uint64_t{1}),
        .Term = New<uint64_t>(uint64_t{1}),
        .Commit = New<uint64_t>(uint64_t{0})}),
      New<pb::Message>(pb::Message{.Type = _eo_call_3,
        .To = New<uint64_t>(uint64_t{3}),
        .From = New<uint64_t>(uint64_t{1}),
        .Term = New<uint64_t>(uint64_t{1}),
        .Commit = New<uint64_t>(uint64_t{0})}),
    }),
    msgs,
    nullptr);
}

auto TestFollowerStartElection(ptr<testing::T> t) -> func<> {
  co_await testNonleaderStartElection(t, StateFollower);
}
auto TestCandidateStartNewElection(ptr<testing::T> t) -> func<> {
  co_await testNonleaderStartElection(t, StateCandidate);
}

// testNonleaderStartElection tests that if a follower receives no communication
// over election timeout, it begins an election to choose a new leader. It
// increments its current term and transitions to candidate state. It then
// votes for itself and issues RequestVote RPCs in parallel to each of the
// other servers in the cluster.
// Reference: section 5.2
// Also if a candidate fails to obtain a majority, it will time out and
// start a new election by incrementing its term and initiating another
// round of RequestVote RPCs.
// Reference: section 5.2
auto testNonleaderStartElection(ptr<testing::T> t, StateType state) -> func<> {
  // election timeout
  auto et = int64_t{10};
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, et, 1, _eo_call_1);
  if (auto _eo_switch = state; _eo_switch == StateFollower) {
    co_await raft::becomeFollower(r, 1, 2);
  } else if (_eo_switch == StateCandidate) {
    co_await raft::becomeCandidate(r);
  }

  for (auto i = int64_t{1}; i < 2 * et; i++) {
    co_await r->tick();
  }
  co_await raft::advanceMessagesAfterAppend(r);

  assert::Equal(t, uint64_t{2}, r->Term, nullptr);
  assert::Equal(t, StateCandidate, r->state, nullptr);
  assert::True(t, eo::map_get(r->trk.Votes, r->id), nullptr);

  auto msgs = co_await raft::readMessages(r);
  _eo_sort_Sort(messageSlice(msgs));
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgVote);
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgVote);
  assert::Equal(t,
    slice<ptr<pb::Message>>::of({
      New<pb::Message>(pb::Message{.Type = _eo_call_2,
        .To = New<uint64_t>(uint64_t{2}),
        .From = New<uint64_t>(uint64_t{1}),
        .Term = New<uint64_t>(uint64_t{2}),
        .LogTerm = New<uint64_t>(uint64_t{0}),
        .Index = New<uint64_t>(uint64_t{0})}),
      New<pb::Message>(pb::Message{.Type = _eo_call_3,
        .To = New<uint64_t>(uint64_t{3}),
        .From = New<uint64_t>(uint64_t{1}),
        .Term = New<uint64_t>(uint64_t{2}),
        .LogTerm = New<uint64_t>(uint64_t{0}),
        .Index = New<uint64_t>(uint64_t{0})}),
    }),
    msgs,
    nullptr);
}

// TestLeaderElectionInOneRoundRPC tests all cases that may happen in
// leader election during one round of RequestVote RPC:
// a) it wins the election
// b) it loses the election
// c) it is unclear about the result
// Reference: section 5.2
auto TestLeaderElectionInOneRoundRPC(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    int64_t size{};
    map<uint64_t, bool> votes{};
    StateType state{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    // win the election when receiving votes from a majority of the servers
    _eo_struct_0{1, map<uint64_t, bool>::of({}), StateLeader},
    _eo_struct_0{3, map<uint64_t, bool>::of({{2, true}, {3, true}}), StateLeader},
    _eo_struct_0{3, map<uint64_t, bool>::of({{2, true}}), StateLeader},
    _eo_struct_0{5, map<uint64_t, bool>::of({{2, true}, {3, true}, {4, true}, {5, true}}), StateLeader},
    _eo_struct_0{5, map<uint64_t, bool>::of({{2, true}, {3, true}, {4, true}}), StateLeader},
    _eo_struct_0{5, map<uint64_t, bool>::of({{2, true}, {3, true}}), StateLeader},

    // return to follower state if it receives vote denial from a majority
    _eo_struct_0{3, map<uint64_t, bool>::of({{2, false}, {3, false}}), StateFollower},
    _eo_struct_0{5, map<uint64_t, bool>::of({{2, false}, {3, false}, {4, false}, {5, false}}), StateFollower},
    _eo_struct_0{5, map<uint64_t, bool>::of({{2, true}, {3, false}, {4, false}, {5, false}}), StateFollower},

    // stay in candidate if it does not obtain the majority
    _eo_struct_0{3, map<uint64_t, bool>::of({}), StateCandidate},
    _eo_struct_0{5, map<uint64_t, bool>::of({{2, true}}), StateCandidate},
    _eo_struct_0{5, map<uint64_t, bool>::of({{2, false}, {3, false}}), StateCandidate},
    _eo_struct_0{5, map<uint64_t, bool>::of({}), StateCandidate},
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = idsBySize(tt.size);
    auto _eo_call_1 = withPeers(_eo_call_0);
    auto _eo_call_2 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_1}));
    auto r = co_await newTestRaft(1, 10, 1, _eo_call_2);

    auto _eo_call_3 = pb::MessageType::Enum(pb::MsgHup);
    co_await raft::Step(r,
      New<pb::Message>(
        pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})}));
    co_await raft::advanceMessagesAfterAppend(r);
    for (auto [id, vote] : eo::range(tt.votes)) {
      auto _eo_call_4 = pb::MessageType::Enum(pb::MsgVoteResp);
      co_await raft::Step(r,
        New<pb::Message>(pb::Message{.Type = _eo_call_4,
          .To = New<uint64_t>(uint64_t{1}),
          .From = New<uint64_t>(id),
          .Term = New<uint64_t>(r->Term),
          .Reject = New<bool>(!vote)}));
    }

    assert::Equal(t, tt.state, r->state, slice<any>::of({"#%d"s, i}));
    assert::Equal(t, uint64_t{1}, r->Term, slice<any>::of({"#%d"s, i}));
  }
}

// TestFollowerVote tests that each follower will vote for at most one
// candidate in a given term, on a first-come-first-served basis.
// Reference: section 5.2
auto TestFollowerVote(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    uint64_t vote{};
    uint64_t nvote{};
    bool wreject{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{None, 2, false},
    _eo_struct_0{None, 3, false},
    _eo_struct_0{2, 2, false},
    _eo_struct_0{3, 3, false},
    _eo_struct_0{2, 3, true},
    _eo_struct_0{3, 2, true},
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
    auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
    co_await raft::loadState(r,
      New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(uint64_t{1}), .Vote = New<uint64_t>(tt.vote)}));

    auto _eo_call_2 = pb::MessageType::Enum(pb::MsgVote);
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_2,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(tt.nvote),
        .Term = New<uint64_t>(uint64_t{1})}));

    auto _eo_call_3 = pb::MessageType::Enum(pb::MessageType_MsgVoteResp);
    auto expected = New<pb::Message>(pb::Message{.Type = _eo_call_3,
      .To = New<uint64_t>(tt.nvote),
      .From = New<uint64_t>(uint64_t{1}),
      .Term = New<uint64_t>(uint64_t{1})});
    if (tt.wreject) {
      expected->Reject = New<bool>(true);
    }
    assert::Equal(t, slice<ptr<pb::Message>>::of({expected}), r->msgsAfterAppend, slice<any>::of({"#%d"s, i}));
  }
}

// TestCandidateFallback tests that while waiting for votes,
// if a candidate receives an AppendEntries RPC from another server claiming
// to be leader whose term is at least as large as the candidate's current term,
// it recognizes the leader as legitimate and returns to follower state.
// Reference: section 5.2
auto TestCandidateFallback(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgApp);
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgApp);
  auto tests = slice<ptr<pb::Message>>::of({
    New<pb::Message>(pb::Message{.Type = _eo_call_0,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{2}),
      .Term = New<uint64_t>(uint64_t{1})}),
    New<pb::Message>(pb::Message{.Type = _eo_call_1,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{2}),
      .Term = New<uint64_t>(uint64_t{2})}),
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
    auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
    auto r = co_await newTestRaft(1, 10, 1, _eo_call_3);
    auto _eo_call_4 = pb::MessageType::Enum(pb::MsgHup);
    co_await raft::Step(r,
      New<pb::Message>(
        pb::Message{.Type = _eo_call_4, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})}));
    require::Equal(t, StateCandidate, r->state, slice<any>::of({"#%d"s, i}));

    co_await raft::Step(r, tt);

    assert::Equal(t, StateFollower, r->state, slice<any>::of({"#%d"s, i}));
    auto _eo_call_5 = pb::Message::GetTerm(tt);
    assert::Equal(t, _eo_call_5, r->Term, slice<any>::of({"#%d"s, i}));
  }
}

auto TestFollowerElectionTimeoutRandomized(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  SetLogger(discardLogger);
  try {
    auto _eo_defer_arg_0_0 = defaultLogger;
    eo_defer([=] { SetLogger(_eo_defer_arg_0_0); });
    co_await testNonleaderElectionTimeoutRandomized(t, StateFollower);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}
auto TestCandidateElectionTimeoutRandomized(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  SetLogger(discardLogger);
  try {
    auto _eo_defer_arg_0_0 = defaultLogger;
    eo_defer([=] { SetLogger(_eo_defer_arg_0_0); });
    co_await testNonleaderElectionTimeoutRandomized(t, StateCandidate);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

// testNonleaderElectionTimeoutRandomized tests that election timeout for
// follower or candidate is randomized.
// Reference: section 5.2
auto testNonleaderElectionTimeoutRandomized(ptr<testing::T> t, StateType state) -> func<> {
  auto et = int64_t{10};
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, et, 1, _eo_call_1);
  auto timeouts = eo::make_map<int64_t, bool>();
  for (auto round = int64_t{0}; round < 50 * et; round++) {
    if (auto _eo_switch = state; _eo_switch == StateFollower) {
      co_await raft::becomeFollower(r, r->Term + 1, 2);
    } else if (_eo_switch == StateCandidate) {
      co_await raft::becomeCandidate(r);
    }

    auto time = int64_t{0};
    for (;;) {
      auto _eo_call_2 = co_await raft::readMessages(r);
      if (!(eo::len(_eo_call_2) == 0)) {
        break;
      }
      co_await r->tick();
      time++;
    }
    eo::map_entry(timeouts, time) = true;
  }

  for (auto d = et; d < 2 * et; d++) {
    assert::True(t, eo::map_get(timeouts, d), slice<any>::of({"timeout in %d ticks should happen"s, d}));
  }
}

auto TestFollowersElectionTimeoutNonconflict(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  SetLogger(discardLogger);
  try {
    auto _eo_defer_arg_0_0 = defaultLogger;
    eo_defer([=] { SetLogger(_eo_defer_arg_0_0); });
    co_await testNonleadersElectionTimeoutNonconflict(t, StateFollower);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}
auto TestCandidatesElectionTimeoutNonconflict(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  SetLogger(discardLogger);
  try {
    auto _eo_defer_arg_0_0 = defaultLogger;
    eo_defer([=] { SetLogger(_eo_defer_arg_0_0); });
    co_await testNonleadersElectionTimeoutNonconflict(t, StateCandidate);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

// testNonleadersElectionTimeoutNonconflict tests that in most cases only a
// single server(follower or candidate) will time out, which reduces the
// likelihood of split vote in the new election.
// Reference: section 5.2
auto testNonleadersElectionTimeoutNonconflict(ptr<testing::T> t, StateType state) -> func<> {
  auto et = int64_t{10};
  auto size = int64_t{5};
  auto rs = eo::make_slice<ptr<raft>>(size);
  auto ids = idsBySize(size);
  for (auto k : eo::range(eo::len(rs))) {
    auto _eo_call_0 = withPeers(ids);
    auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    eo::at(rs, k) = co_await newTestRaft(eo::at(ids, k), et, 1, _eo_call_1);
  }
  auto conflicts = int64_t{0};
  for (auto round = int64_t{0}; round < 1000; round++) {
    for (auto [_eo_range_key, r] : eo::range(rs)) {
      if (auto _eo_switch = state; _eo_switch == StateFollower) {
        co_await raft::becomeFollower(r, r->Term + 1, None);
      } else if (_eo_switch == StateCandidate) {
        co_await raft::becomeCandidate(r);
      }
    }

    auto timeoutNum = int64_t{0};
    while (timeoutNum == 0) {
      for (auto [_eo_range_key, r] : eo::range(rs)) {
        co_await r->tick();
        auto _eo_call_2 = co_await raft::readMessages(r);
        if (eo::len(_eo_call_2) > 0) {
          timeoutNum++;
        }
      }
    }
    // several rafts time out at the same tick
    if (timeoutNum > 1) {
      conflicts++;
    }
  }

  assert::LessOrEqual(t, double(conflicts) / 1000, double{0.3}, nullptr);
}

// TestLeaderStartReplication tests that when receiving client proposals,
// the leader appends the proposal to its log as a new entry, then issues
// AppendEntries RPCs in parallel to each of the other servers to replicate
// the entry. Also, when sending an AppendEntries RPC, the leader includes
// the index and term of the entry in its log that immediately precedes
// the new entries.
// Also, it writes the new entry into stable storage.
// Reference: section 5.3
auto TestLeaderStartReplication(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, s);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);
  co_await commitNoopEntry(r, s);
  auto li = co_await raftLog::lastIndex(r->raftLog);

  auto ents = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("some data"s)})});
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgProp);
  co_await raft::Step(r,
    New<pb::Message>(pb::Message{.Type = _eo_call_1,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = ents}));

  assert::Equal(t, li + 1, co_await raftLog::lastIndex(r->raftLog), nullptr);
  assert::Equal(t, li, r->raftLog->committed, nullptr);
  auto msgs = co_await raft::readMessages(r);
  _eo_sort_Sort(messageSlice(msgs));
  auto wents = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
    .Index = New<uint64_t>(li + 1),
    .Data = eo::bytes_from_string("some data"s)})});
  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgApp);
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgApp);
  assertEqualMessages(t,
    slice<ptr<pb::Message>>::of({
      New<pb::Message>(pb::Message{.Type = _eo_call_2,
        .To = New<uint64_t>(uint64_t{2}),
        .From = New<uint64_t>(uint64_t{1}),
        .Term = New<uint64_t>(uint64_t{1}),
        .LogTerm = New<uint64_t>(uint64_t{1}),
        .Index = New<uint64_t>(li),
        .Entries = wents,
        .Commit = New<uint64_t>(li)}),
      New<pb::Message>(pb::Message{.Type = _eo_call_3,
        .To = New<uint64_t>(uint64_t{3}),
        .From = New<uint64_t>(uint64_t{1}),
        .Term = New<uint64_t>(uint64_t{1}),
        .LogTerm = New<uint64_t>(uint64_t{1}),
        .Index = New<uint64_t>(li),
        .Entries = wents,
        .Commit = New<uint64_t>(li)}),
    }),
    msgs,
    nullptr);
  auto _eo_call_4 = raftLog::nextUnstableEnts(r->raftLog);
  requireEqualEntries(t,
    slice<ptr<pb::Entry>>::of({
      New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
        .Index = New<uint64_t>(li + 1),
        .Data = eo::bytes_from_string("some data"s)}),
    }),
    _eo_call_4,
    nullptr);
}

// TestLeaderCommitEntry tests that when the entry has been safely replicated,
// the leader gives out the applied entries, which can be applied to its state
// machine.
// Also, the leader keeps track of the highest index it knows to be committed,
// and it includes that index in future AppendEntries RPCs so that the other
// servers eventually find out.
// Reference: section 5.3
auto TestLeaderCommitEntry(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 10, 1, s);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);
  co_await commitNoopEntry(r, s);
  auto li = co_await raftLog::lastIndex(r->raftLog);
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("some data"s)})});
  co_await raft::Step(r,
    New<pb::Message>(pb::Message{.Type = _eo_call_1,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = _eo_list_0}));

  for (auto [_eo_range_key, m] : eo::range(co_await raft::readMessages(r))) {
    co_await raft::Step(r, acceptAndReply(m));
  }

  assert::Equal(t, li + 1, r->raftLog->committed, nullptr);
  auto _eo_call_2 = co_await raftLog::nextCommittedEnts(r->raftLog, true);
  requireEqualEntries(t,
    slice<ptr<pb::Entry>>::of({
      New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
        .Index = New<uint64_t>(li + 1),
        .Data = eo::bytes_from_string("some data"s)}),
    }),
    _eo_call_2,
    nullptr);
  auto msgs = co_await raft::readMessages(r);
  _eo_sort_Sort(messageSlice(msgs));
  for (auto [i, m] : eo::range(msgs)) {
    assert::Equal(t, uint64_t(i + 2), pb::Message::GetTo(m), nullptr);
    assert::Equal(t, pb::MsgApp, pb::Message::GetType(m), nullptr);
    assert::Equal(t, li + 1, pb::Message::GetCommit(m), nullptr);
  }
}

// TestLeaderAcknowledgeCommit tests that a log entry is committed once the
// leader that created the entry has replicated it on a majority of the servers.
// Reference: section 5.3
auto TestLeaderAcknowledgeCommit(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    int64_t size{};
    map<uint64_t, bool> nonLeaderAcceptors{};
    bool wack{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{1, nullptr, true},
    _eo_struct_0{3, nullptr, false},
    _eo_struct_0{3, map<uint64_t, bool>::of({{2, true}}), true},
    _eo_struct_0{3, map<uint64_t, bool>::of({{2, true}, {3, true}}), true},
    _eo_struct_0{5, nullptr, false},
    _eo_struct_0{5, map<uint64_t, bool>::of({{2, true}}), false},
    _eo_struct_0{5, map<uint64_t, bool>::of({{2, true}, {3, true}}), true},
    _eo_struct_0{5, map<uint64_t, bool>::of({{2, true}, {3, true}, {4, true}}), true},
    _eo_struct_0{5, map<uint64_t, bool>::of({{2, true}, {3, true}, {4, true}, {5, true}}), true},
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = idsBySize(tt.size);
    auto _eo_call_1 = withPeers(_eo_call_0);
    auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_1}));
    auto r = co_await newTestRaft(1, 10, 1, s);
    co_await raft::becomeCandidate(r);
    co_await raft::becomeLeader(r);
    co_await commitNoopEntry(r, s);
    auto li = co_await raftLog::lastIndex(r->raftLog);
    auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_0 =
      slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("some data"s)})});
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_2,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{1}),
        .Entries = _eo_list_0}));
    co_await raft::advanceMessagesAfterAppend(r);
    for (auto [_eo_range_key, m] : eo::range(r->msgs)) {
      auto _eo_call_3 = pb::Message::GetTo(m);
      if (eo::map_get(tt.nonLeaderAcceptors, _eo_call_3)) {
        co_await raft::Step(r, acceptAndReply(m));
      }
    }

    assert::Equal(t, tt.wack, r->raftLog->committed > li, slice<any>::of({"#%d"s, i}));
  }
}

// TestLeaderCommitPrecedingEntries tests that when leader commits a log entry,
// it also commits all preceding entries in the leader’s log, including
// entries created by previous leaders.
// Also, it applies the entry to its local state machine (in log order).
// Reference: section 5.3
auto TestLeaderCommitPrecedingEntries(ptr<testing::T> t) -> func<> {
  auto tests = slice<slice<ptr<pb::Entry>>>::of({
    slice<ptr<pb::Entry>>::of({}),
    slice<ptr<pb::Entry>>::of(
      {New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{2}), .Index = New<uint64_t>(uint64_t{1})})}),
    slice<ptr<pb::Entry>>::of(
      {New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{1})}),
        New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{2}), .Index = New<uint64_t>(uint64_t{2})})}),
    slice<ptr<pb::Entry>>::of(
      {New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{1})})}),
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
    auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    co_await MemoryStorage::Append(storage, tt);
    auto r = co_await newTestRaft(1, 10, 1, storage);
    co_await raft::loadState(r, New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(uint64_t{2})}));
    co_await raft::becomeCandidate(r);
    co_await raft::becomeLeader(r);
    auto _eo_call_1 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_0 =
      slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("some data"s)})});
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_1,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{1}),
        .Entries = _eo_list_0}));

    for (auto [_eo_range_key, m] : eo::range(co_await raft::readMessages(r))) {
      co_await raft::Step(r, acceptAndReply(m));
    }

    auto li = uint64_t(eo::len(tt));
    auto _eo_call_2 = co_await raftLog::nextCommittedEnts(r->raftLog, true);
    requireEqualEntries(t,
      eo::append(tt,
        {
          New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{3}), .Index = New<uint64_t>(li + 1)}),
          New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{3}),
            .Index = New<uint64_t>(li + 2),
            .Data = eo::bytes_from_string("some data"s)}),
        }),
      _eo_call_2,
      slice<any>::of({"#%d"s, i}));
  }
}

// TestFollowerCommitEntry tests that once a follower learns that a log entry
// is committed, it applies the entry to its local state machine (in log order).
// Reference: section 5.3
auto TestFollowerCommitEntry(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> ents{};
    uint64_t commit{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({
        New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
          .Index = New<uint64_t>(uint64_t{1}),
          .Data = eo::bytes_from_string("some data"s)}),
      }),
      1,
    },
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({
        New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
          .Index = New<uint64_t>(uint64_t{1}),
          .Data = eo::bytes_from_string("some data"s)}),
        New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
          .Index = New<uint64_t>(uint64_t{2}),
          .Data = eo::bytes_from_string("some data2"s)}),
      }),
      2,
    },
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({
        New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
          .Index = New<uint64_t>(uint64_t{1}),
          .Data = eo::bytes_from_string("some data2"s)}),
        New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
          .Index = New<uint64_t>(uint64_t{2}),
          .Data = eo::bytes_from_string("some data"s)}),
      }),
      2,
    },
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({
        New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
          .Index = New<uint64_t>(uint64_t{1}),
          .Data = eo::bytes_from_string("some data"s)}),
        New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
          .Index = New<uint64_t>(uint64_t{2}),
          .Data = eo::bytes_from_string("some data2"s)}),
      }),
      1,
    },
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
    auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto r = co_await newTestRaft(1, 10, 1, _eo_call_1);
    co_await raft::becomeFollower(r, 1, 2);

    auto _eo_call_2 = pb::MessageType::Enum(pb::MsgApp);
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_2,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{2}),
        .Term = New<uint64_t>(uint64_t{1}),
        .Entries = tt.ents,
        .Commit = New<uint64_t>(tt.commit)}));

    assert::Equal(t, tt.commit, r->raftLog->committed, slice<any>::of({"#%d"s, i}));
    auto _eo_call_3 = co_await raftLog::nextCommittedEnts(r->raftLog, true);
    assert::Equal(t, eo::subslice(tt.ents, 0, int64_t(tt.commit)), _eo_call_3, slice<any>::of({"#%d"s, i}));
  }
}

// TestFollowerCheckMsgApp tests that if the follower does not find an
// entry in its log with the same index and term as the one in AppendEntries RPC,
// then it refuses the new entries. Otherwise it replies that it accepts the
// append entries.
// Reference: section 5.3
auto TestFollowerCheckMsgApp(ptr<testing::T> t) -> func<> {
  auto ents = slice<ptr<pb::Entry>>::of(
    {New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{1})}),
      New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{2}), .Index = New<uint64_t>(uint64_t{2})})});
  struct _eo_struct_0 {
    uint64_t term{};
    uint64_t index{};
    uint64_t windex{};
    bool wreject{};
    uint64_t wrejectHint{};
    uint64_t wlogterm{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = pb::Entry::GetTerm(eo::at(ents, 0));
  auto _eo_call_1 = pb::Entry::GetIndex(eo::at(ents, 0));
  auto _eo_call_2 = pb::Entry::GetTerm(eo::at(ents, 1));
  auto _eo_call_3 = pb::Entry::GetIndex(eo::at(ents, 1));
  auto _eo_call_4 = pb::Entry::GetTerm(eo::at(ents, 0));
  auto _eo_call_5 = pb::Entry::GetIndex(eo::at(ents, 1));
  auto _eo_call_6 = pb::Entry::GetIndex(eo::at(ents, 1));
  auto _eo_call_7 = pb::Entry::GetTerm(eo::at(ents, 1));
  auto _eo_call_8 = pb::Entry::GetIndex(eo::at(ents, 1));
  auto _eo_call_9 = pb::Entry::GetIndex(eo::at(ents, 1));
  auto tests = slice<_eo_struct_0>::of({
    // match with committed entries
    _eo_struct_0{0, 0, 1, false, 0, 0},
    _eo_struct_0{_eo_call_0, _eo_call_1, 1, false, 0, 0},
    // match with uncommitted entries
    _eo_struct_0{_eo_call_2, _eo_call_3, 2, false, 0, 0},

    // unmatch with existing entry
    _eo_struct_0{_eo_call_4, _eo_call_5, _eo_call_6, true, 1, 1},
    // unexisting entry
    _eo_struct_0{_eo_call_7 + 1, _eo_call_8 + 1, _eo_call_9 + 1, true, 2, 2},
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_10 = withPeers(slice<uint64_t>::of({1, 2, 3}));
    auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_10}));
    co_await MemoryStorage::Append(storage, ents);
    auto r = co_await newTestRaft(1, 10, 1, storage);
    co_await raft::loadState(r, New<pb::HardState>(pb::HardState{.Commit = New<uint64_t>(uint64_t{1})}));
    co_await raft::becomeFollower(r, 2, 2);

    auto _eo_call_11 = pb::MessageType::Enum(pb::MsgApp);
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_11,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{2}),
        .Term = New<uint64_t>(uint64_t{2}),
        .LogTerm = New<uint64_t>(tt.term),
        .Index = New<uint64_t>(tt.index)}));

    auto expected = New<pb::Message>(pb::Message{.Type = New<pb::MessageType>(pb::MessageType_MsgAppResp),
      .To = New<uint64_t>(uint64_t{2}),
      .From = New<uint64_t>(uint64_t{1}),
      .Term = New<uint64_t>(uint64_t{2}),
      .Index = New<uint64_t>(tt.windex)});
    if (tt.wreject) {
      expected->Reject = New<bool>(true);
      expected->RejectHint = New<uint64_t>(tt.wrejectHint);
      expected->LogTerm = New<uint64_t>(tt.wlogterm);
    }
    auto _eo_call_12 = co_await raft::readMessages(r);
    assert::Equal(t, slice<ptr<pb::Message>>::of({expected}), _eo_call_12, slice<any>::of({"#%d"s, i}));
  }
}

// TestFollowerAppendEntries tests that when AppendEntries RPC is valid,
// the follower will delete the existing conflict entry and all that follow it,
// and append any new entries not already in the log.
// Also, it writes the new entry into stable storage.
// Reference: section 5.3
auto TestFollowerAppendEntries(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    uint64_t index{}, term{};
    slice<ptr<pb::Entry>> ents{};
    slice<ptr<pb::Entry>> wents{};
    slice<ptr<pb::Entry>> wunstable{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{3}, slice<uint64_t>::of({3}));
  auto _eo_call_1 = index::terms(index{1}, slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_2 = index::terms(index{3}, slice<uint64_t>::of({3}));
  auto _eo_call_3 = index::terms(index{2}, slice<uint64_t>::of({3, 4}));
  auto _eo_call_4 = index::terms(index{1}, slice<uint64_t>::of({1, 3, 4}));
  auto _eo_call_5 = index::terms(index{2}, slice<uint64_t>::of({3, 4}));
  auto _eo_call_6 = index::terms(index{1}, slice<uint64_t>::of({1}));
  auto _eo_call_7 = index::terms(index{1}, slice<uint64_t>::of({1, 2}));
  auto _eo_call_8 = index::terms(index{1}, slice<uint64_t>::of({3}));
  auto _eo_call_9 = index::terms(index{1}, slice<uint64_t>::of({3}));
  auto _eo_call_10 = index::terms(index{1}, slice<uint64_t>::of({3}));
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{
      2,
      2,
      _eo_call_0,
      _eo_call_1,
      _eo_call_2,
    },
    _eo_struct_0{
      1,
      1,
      _eo_call_3,
      _eo_call_4,
      _eo_call_5,
    },
    _eo_struct_0{
      0,
      0,
      _eo_call_6,
      _eo_call_7,
      nullptr,
    },
    _eo_struct_0{
      0,
      0,
      _eo_call_8,
      _eo_call_9,
      _eo_call_10,
    },
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_11 = withPeers(slice<uint64_t>::of({1, 2, 3}));
    auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_11}));
    auto _eo_list_0 = slice<ptr<pb::Entry>>::of(
      {New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{1})}),
        New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{2}), .Index = New<uint64_t>(uint64_t{2})})});
    co_await MemoryStorage::Append(storage, _eo_list_0);
    auto r = co_await newTestRaft(1, 10, 1, storage);
    co_await raft::becomeFollower(r, 2, 2);

    auto _eo_call_12 = pb::MessageType::Enum(pb::MsgApp);
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_12,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{2}),
        .Term = New<uint64_t>(uint64_t{2}),
        .LogTerm = New<uint64_t>(tt.term),
        .Index = New<uint64_t>(tt.index),
        .Entries = tt.ents}));

    auto _eo_call_13 = co_await raftLog::allEntries(r->raftLog);
    requireEqualEntries(t, tt.wents, _eo_call_13, slice<any>::of({"#%d"s, i}));
    auto _eo_call_14 = raftLog::nextUnstableEnts(r->raftLog);
    requireEqualEntries(t, tt.wunstable, _eo_call_14, slice<any>::of({"#%d"s, i}));
  }
}

// TestLeaderSyncFollowerLog tests that the leader could bring a follower's log
// into consistency with its own.
// Reference: section 5.3, figure 7
//
// Not built: it calls diffu and ltoa of diff_test.go, which is not translated (diffu runs diff -u
// through os/exec).
#if 0
auto TestLeaderSyncFollowerLog(ptr<testing::T> t) -> func<> {
  auto ents = index::terms(index{0}, slice<uint64_t>::of({0, 1, 1, 1, 4, 4, 5, 5, 6, 6, 6}));
  auto term = uint64_t{8};
  auto _eo_call_0 = index::terms(index{0}, slice<uint64_t>::of({0, 1, 1, 1, 4, 4, 5, 5, 6, 6}));
  auto _eo_call_1 = index::terms(index{0}, slice<uint64_t>::of({0, 1, 1, 1, 4, 4}));
  auto _eo_call_2 = index::terms(index{0}, slice<uint64_t>::of({0, 1, 1, 1, 4, 4, 5, 5, 6, 6, 6, 6}));
  auto _eo_call_3 = index::terms(index{0}, slice<uint64_t>::of({0, 1, 1, 1, 4, 4, 5, 5, 6, 6, 6, 7, 7}));
  auto _eo_call_4 = index::terms(index{0}, slice<uint64_t>::of({0, 1, 1, 1, 4, 4, 4, 4}));
  auto _eo_call_5 = index::terms(index{0}, slice<uint64_t>::of({0, 1, 1, 1, 2, 2, 2, 3, 3, 3, 3, 3}));
  for (auto [i, tt] : eo::range(slice<slice<ptr<pb::Entry>>>::of({
         _eo_call_0,
         _eo_call_1,
         _eo_call_2,
         _eo_call_3,
         _eo_call_4,
         _eo_call_5,
       }))) {
    auto _eo_call_6 = withPeers(slice<uint64_t>::of({1, 2, 3}));
    auto leadStorage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_6}));
    co_await MemoryStorage::Append(leadStorage, ents);
    auto lead = co_await newTestRaft(1, 10, 1, leadStorage);
    auto _eo_call_7 = co_await raftLog::lastIndex(lead->raftLog);
    co_await raft::loadState(lead,
      New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(term), .Commit = New<uint64_t>(_eo_call_7)}));
    auto _eo_call_8 = withPeers(slice<uint64_t>::of({1, 2, 3}));
    auto followerStorage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_8}));
    co_await MemoryStorage::Append(followerStorage, tt);
    auto follower = co_await newTestRaft(2, 10, 1, followerStorage);
    co_await raft::loadState(follower, New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(term - 1)}));
    // It is necessary to have a three-node cluster.
    // The second may have more up-to-date log than the first one, so the
    // first node needs the vote from the third node to become the leader.
    auto _eo_list_0 = slice<stateMachine>::of({lead, follower, nopStepper});
    auto n = co_await newNetwork(_eo_list_0);
    auto _eo_call_9 = pb::MessageType::Enum(pb::MsgHup);
    auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
      pb::Message{.Type = _eo_call_9, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
    co_await network::send(n, _eo_list_1);
    // The election occurs in the term after the one we loaded with
    // lead.loadState above.
    auto _eo_call_10 = pb::MessageType::Enum(pb::MsgVoteResp);
    auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_10,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{3}),
      .Term = New<uint64_t>(term + 1)})});
    co_await network::send(n, _eo_list_2);

    auto _eo_call_11 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_11,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})})})});
    co_await network::send(n, _eo_list_3);

    auto _eo_call_12 = co_await ltoa(lead->raftLog);
    auto _eo_call_13 = co_await ltoa(follower->raftLog);
    auto _eo_call_14 = diffu(_eo_call_12, _eo_call_13);
    assert::Empty(t, _eo_call_14, slice<any>::of({"#%d"s, i}));
  }
}
#endif

// TestVoteRequest tests that the vote request includes information about the candidate’s log
// and are sent to all of the other nodes.
// Reference: section 5.4.1
auto TestVoteRequest(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> ents{};
    uint64_t wterm{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{1}, slice<uint64_t>::of({1}));
  auto _eo_call_1 = index::terms(index{1}, slice<uint64_t>::of({1, 2}));
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{_eo_call_0, 2},
    _eo_struct_0{_eo_call_1, 3},
  });
  for (auto [j, tt] : eo::range(tests)) {
    auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
    auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
    auto r = co_await newTestRaft(1, 10, 1, _eo_call_3);
    auto _eo_call_4 = pb::MessageType::Enum(pb::MsgApp);
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{
        .Type = _eo_call_4,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{2}),
        .Term = New<uint64_t>(tt.wterm - 1),
        .LogTerm = New<uint64_t>(uint64_t{0}),
        .Index = New<uint64_t>(uint64_t{0}),
        .Entries = tt.ents,
      }));
    co_await raft::readMessages(r);

    for (auto i = int64_t{1}; i < r->electionTimeout * 2; i++) {
      co_await raft::tickElection(r);
    }

    auto msgs = co_await raft::readMessages(r);
    _eo_sort_Sort(messageSlice(msgs));
    require::Len(t, msgs, 2, slice<any>::of({"#%d"s, j}));
    for (auto [i, m] : eo::range(msgs)) {
      auto _eo_call_5 = pb::Message::GetType(m);
      assert::Equal(t, pb::MsgVote, _eo_call_5, slice<any>::of({"#%d.%d"s, j, i}));
      auto _eo_call_6 = pb::Message::GetTo(m);
      assert::Equal(t, uint64_t(i + 2), _eo_call_6, slice<any>::of({"#%d.%d"s, j, i}));
      auto _eo_call_7 = pb::Message::GetTerm(m);
      assert::Equal(t, tt.wterm, _eo_call_7, slice<any>::of({"#%d.%d"s, j, i}));

      auto _eo_call_8 = pb::Entry::GetIndex(eo::at(tt.ents, eo::len(tt.ents) - 1));
      auto _eo_call_9 = pb::Message::GetIndex(m);
      assert::Equal(t, _eo_call_8, _eo_call_9, slice<any>::of({"#%d.%d"s, j, i}));
      auto _eo_call_10 = pb::Entry::GetTerm(eo::at(tt.ents, eo::len(tt.ents) - 1));
      auto _eo_call_11 = pb::Message::GetLogTerm(m);
      assert::Equal(t, _eo_call_10, _eo_call_11, slice<any>::of({"#%d.%d"s, j, i}));
    }
  }
}

// TestVoter tests the voter denies its vote if its own log is more up-to-date
// than that of the candidate.
// Reference: section 5.4.1
auto TestVoter(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> ents{};
    uint64_t logterm{};
    uint64_t index{};

    bool wreject{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{1}, slice<uint64_t>::of({1}));
  auto _eo_call_1 = index::terms(index{1}, slice<uint64_t>::of({1}));
  auto _eo_call_2 = index::terms(index{1}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_3 = index::terms(index{1}, slice<uint64_t>::of({1}));
  auto _eo_call_4 = index::terms(index{1}, slice<uint64_t>::of({1}));
  auto _eo_call_5 = index::terms(index{1}, slice<uint64_t>::of({2}));
  auto _eo_call_6 = index::terms(index{1}, slice<uint64_t>::of({2}));
  auto _eo_call_7 = index::terms(index{1}, slice<uint64_t>::of({2, 2}));
  auto _eo_call_8 = index::terms(index{1}, slice<uint64_t>::of({1, 1}));
  auto tests = slice<_eo_struct_0>::of({
    // same logterm
    _eo_struct_0{_eo_call_0, 1, 1, false},
    _eo_struct_0{_eo_call_1, 1, 2, false},
    _eo_struct_0{_eo_call_2, 1, 1, true},
    // candidate higher logterm
    _eo_struct_0{_eo_call_3, 2, 1, false},
    _eo_struct_0{_eo_call_4, 2, 2, false},
    _eo_struct_0{slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
                                              .Index = New<uint64_t>(uint64_t{1})}),
                   New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{2})})}),
      2,
      1,
      false},
    // voter higher logterm
    _eo_struct_0{_eo_call_5, 1, 1, true},
    _eo_struct_0{_eo_call_6, 1, 2, true},
    _eo_struct_0{_eo_call_7, 1, 1, true},
    _eo_struct_0{_eo_call_8, 1, 1, true},
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_9 = withPeers(slice<uint64_t>::of({1, 2}));
    auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_9}));
    co_await MemoryStorage::Append(storage, tt.ents);
    auto r = co_await newTestRaft(1, 10, 1, storage);

    auto _eo_call_10 = pb::MessageType::Enum(pb::MsgVote);
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_10,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{2}),
        .Term = New<uint64_t>(uint64_t{3}),
        .LogTerm = New<uint64_t>(tt.logterm),
        .Index = New<uint64_t>(tt.index)}));

    auto msgs = co_await raft::readMessages(r);
    require::Len(t, msgs, 1, slice<any>::of({"#%d"s, i}));
    auto m = eo::at(msgs, 0);
    auto _eo_call_11 = pb::Message::GetType(m);
    assert::Equal(t, pb::MsgVoteResp, _eo_call_11, slice<any>::of({"#%d"s, i}));
    auto _eo_call_12 = pb::Message::GetReject(m);
    assert::Equal(t, tt.wreject, _eo_call_12, slice<any>::of({"#%d"s, i}));
  }
}

// TestLeaderOnlyCommitsLogFromCurrentTerm tests that only log entries from the leader’s
// current term are committed by counting replicas.
// Reference: section 5.4.2
auto TestLeaderOnlyCommitsLogFromCurrentTerm(ptr<testing::T> t) -> func<> {
  auto ents = slice<ptr<pb::Entry>>::of(
    {New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{1})}),
      New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{2}), .Index = New<uint64_t>(uint64_t{2})})});
  struct _eo_struct_0 {
    uint64_t index{};
    uint64_t wcommit{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    // do not commit log entries in previous terms
    _eo_struct_0{1, 0},
    _eo_struct_0{2, 0},
    // commit log in current term
    _eo_struct_0{3, 3},
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
    auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    co_await MemoryStorage::Append(storage, ents);
    auto r = co_await newTestRaft(1, 10, 1, storage);
    co_await raft::loadState(r, New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(uint64_t{2})}));
    // become leader at term 3
    co_await raft::becomeCandidate(r);
    co_await raft::becomeLeader(r);
    co_await raft::readMessages(r);
    // propose a entry to current term
    auto _eo_call_1 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})});
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_1,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{1}),
        .Entries = _eo_list_0}));

    auto _eo_call_2 = pb::MessageType::Enum(pb::MsgAppResp);
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_2,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{2}),
        .Term = New<uint64_t>(r->Term),
        .Index = New<uint64_t>(tt.index)}));
    co_await raft::advanceMessagesAfterAppend(r);
    assert::Equal(t, tt.wcommit, r->raftLog->committed, slice<any>::of({"#%d"s, i}));
  }
}

auto messageSlice::Len(messageSlice s) -> int64_t {
  return eo::len(s);
}
void messageSlice::Swap(messageSlice s, int64_t i, int64_t j) {
  std::tie(eo::at(s, i), eo::at(s, j)) = std::tuple<ptr<pb::Message>, ptr<pb::Message>>{eo::at(s, j), eo::at(s, i)};
}
auto messageSlice::Less(messageSlice s, int64_t i, int64_t j) -> bool {
  auto ai = pb::Message::GetTo(eo::at(s, i));
  auto bi = pb::Message::GetTo(eo::at(s, j));
  if (ai != bi) {
    return ai < bi;
  }
  auto at = pb::Message::GetType(eo::at(s, i));
  auto bt = pb::Message::GetType(eo::at(s, j));
  if (at != bt) {
    return at < bt;
  }
  auto _eo_call_0 = pb::Message::GetFrom(eo::at(s, i));
  auto _eo_call_1 = pb::Message::GetFrom(eo::at(s, j));
  return _eo_call_0 < _eo_call_1;
}

auto commitNoopEntry(ptr<raft> r, ptr<MemoryStorage> s) -> func<> {
  if (r->state != StateLeader) {
    panic("it should only be used when it is the leader"s);
  }
  co_await raft::bcastAppend(r);
  // simulate the response of MsgApp
  auto msgs = co_await raft::readMessages(r);
  for (auto [_eo_range_key, m] : eo::range(msgs)) {
    auto _eo_call_0 = pb::Message::GetType(m) != pb::MsgApp;
    if (!_eo_call_0) {
      auto _eo_call_1 = pb::Message::GetEntries(m);
      _eo_call_0 = eo::len(_eo_call_1) != 1;
    }
    auto _eo_call_2 = _eo_call_0;
    if (!_eo_call_2) {
      auto _eo_call_3 = pb::Message::GetEntries(m);
      _eo_call_2 = pb::Entry::GetData(eo::at(_eo_call_3, 0)) != nullptr;
    }
    if (_eo_call_2) {
      panic("not a message to append noop entry"s);
    }
    co_await raft::Step(r, acceptAndReply(m));
  }
  // ignore further messages to refresh followers' commit index
  co_await raft::readMessages(r);
  co_await MemoryStorage::Append(s, raftLog::nextUnstableEnts(r->raftLog));
  raftLog::appliedTo(r->raftLog, r->raftLog->committed, entryEncodingSize{0} /* size */);
  raftLog::stableTo(r->raftLog, co_await raftLog::lastEntryID(r->raftLog));
}

auto acceptAndReply(ptr<pb::Message> m) -> ptr<pb::Message> {
  if (pb::Message::GetType(m) != pb::MsgApp) {
    panic("type should be MsgApp"s);
  }
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgAppResp);
  auto _eo_call_1 = pb::Message::GetIndex(m);
  auto _eo_call_2 = pb::Message::GetEntries(m);
  return New<pb::Message>(pb::Message{
    .Type = _eo_call_0,
    .To = m->From,
    .From = m->To,
    .Term = m->Term,
    .Index = New<uint64_t>(_eo_call_1 + uint64_t(eo::len(_eo_call_2))),
  });
}

} // namespace go_etcd_io_raft_v3
