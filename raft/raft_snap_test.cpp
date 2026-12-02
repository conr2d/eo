//@L raft_snap_test.go:1
#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

auto TestSendingSnapshotSetPendingSnapshot(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 10, 1, storage);
  co_await raft::restore(sm, testingSnap);

  co_await raft::becomeCandidate(sm);
  co_await raft::becomeLeader(sm);

  // force set the next of node 2, so that
  // node 2 needs a snapshot
  auto _eo_call_1 = co_await raftLog::firstIndex(sm->raftLog);
  eo::map_get(sm->trk.Progress, 2)->Next = _eo_call_1;

  auto _eo_call_2 = pb::MessageType::Enum(pb::MsgAppResp);
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_2,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{2}),
      .Index = New<uint64_t>(eo::map_get(sm->trk.Progress, 2)->Next - 1),
      .Reject = New<bool>(true)}));
  require::Equal(t, uint64_t{11}, eo::map_get(sm->trk.Progress, 2)->PendingSnapshot, nullptr);
}

auto TestPendingSnapshotPauseReplication(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 10, 1, storage);
  co_await raft::restore(sm, testingSnap);

  co_await raft::becomeCandidate(sm);
  co_await raft::becomeLeader(sm);

  tracker::Progress::BecomeSnapshot(eo::map_get(sm->trk.Progress, 2), 11);

  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_1,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = _eo_list_0}));
  auto msgs = co_await raft::readMessages(sm);
  require::Empty(t, msgs, nullptr);
}

auto TestSnapshotFailure(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 10, 1, storage);
  co_await raft::restore(sm, testingSnap);

  co_await raft::becomeCandidate(sm);
  co_await raft::becomeLeader(sm);

  eo::map_get(sm->trk.Progress, 2)->Next = 1;
  tracker::Progress::BecomeSnapshot(eo::map_get(sm->trk.Progress, 2), 11);

  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgSnapStatus);
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_1,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{2}),
      .Reject = New<bool>(true)}));
  require::Zero(t, eo::map_get(sm->trk.Progress, 2)->PendingSnapshot, nullptr);
  require::Equal(t, uint64_t{1}, eo::map_get(sm->trk.Progress, 2)->Next, nullptr);
  assert::True(t, eo::map_get(sm->trk.Progress, 2)->MsgAppFlowPaused, nullptr);
}

auto TestSnapshotSucceed(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 10, 1, storage);
  co_await raft::restore(sm, testingSnap);

  co_await raft::becomeCandidate(sm);
  co_await raft::becomeLeader(sm);

  eo::map_get(sm->trk.Progress, 2)->Next = 1;
  tracker::Progress::BecomeSnapshot(eo::map_get(sm->trk.Progress, 2), 11);

  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgSnapStatus);
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_1,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{2}),
      .Reject = New<bool>(false)}));
  require::Zero(t, eo::map_get(sm->trk.Progress, 2)->PendingSnapshot, nullptr);
  require::Equal(t, uint64_t{12}, eo::map_get(sm->trk.Progress, 2)->Next, nullptr);
  assert::True(t, eo::map_get(sm->trk.Progress, 2)->MsgAppFlowPaused, nullptr);
}

auto TestSnapshotAbort(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto sm = co_await newTestRaft(1, 10, 1, storage);
  co_await raft::restore(sm, testingSnap);

  co_await raft::becomeCandidate(sm);
  co_await raft::becomeLeader(sm);

  eo::map_get(sm->trk.Progress, 2)->Next = 1;
  tracker::Progress::BecomeSnapshot(eo::map_get(sm->trk.Progress, 2), 11);

  // A successful msgAppResp that has a higher/equal index than the
  // pending snapshot should abort the pending snapshot.
  auto _eo_call_1 = pb::MessageType::Enum(pb::MsgAppResp);
  co_await raft::Step(sm,
    New<pb::Message>(pb::Message{.Type = _eo_call_1,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{2}),
      .Index = New<uint64_t>(uint64_t{11})}));
  require::Zero(t, eo::map_get(sm->trk.Progress, 2)->PendingSnapshot, nullptr);
  // The follower entered StateReplicate and the leader send an append
  // and optimistically updated the progress (so we see 13 instead of 12).
  // There is something to append because the leader appended an empty entry
  // to the log at index 12 when it assumed leadership.
  require::Equal(t, uint64_t{13}, eo::map_get(sm->trk.Progress, 2)->Next, nullptr);
  require::Equal(t, int64_t{1}, tracker::Inflights::Count(eo::map_get(sm->trk.Progress, 2)->Inflights), nullptr);
}

} // namespace go_etcd_io_raft_v3
