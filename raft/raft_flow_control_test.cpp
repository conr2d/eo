//@L raft_flow_control_test.go:1
#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

// TestMsgAppFlowControlFull ensures:
// 1. msgApp can fill the sending window until full
// 2. when the window is full, no more msgApp can be sent.

auto TestMsgAppFlowControlFull(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 5, 1, _eo_call_1);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);

  auto pr2 = eo::map_get(r->trk.Progress, 2);
  // force the progress to be in replicate state
  tracker::Progress::BecomeReplicate(pr2);
  // fill in the inflights window
  for (auto i = int64_t{0}; i < r->trk.MaxInflight; i++) {
    auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_0 =
      slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_2,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{1}),
        .Entries = _eo_list_0}));
    auto ms = co_await raft::readMessages(r);
    require::Len(t, ms, 1, nullptr);
    require::Equal(t, pb::MsgApp, pb::Message::GetType(eo::at(ms, 0)), nullptr);
  }

  // ensure 1
  require::True(t, tracker::Progress::IsPaused(pr2), nullptr);

  // ensure 2
  for (auto i = int64_t{0}; i < 10; i++) {
    auto _eo_call_3 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_1 =
      slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_3,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{1}),
        .Entries = _eo_list_1}));
    auto ms = co_await raft::readMessages(r);
    require::Empty(t, ms, nullptr);
  }
}

// TestMsgAppFlowControlMoveForward ensures msgAppResp can move
// forward the sending window correctly:
// 1. valid msgAppResp.index moves the windows to pass all smaller or equal index.
// 2. out-of-dated msgAppResp has no effect on the sliding window.
auto TestMsgAppFlowControlMoveForward(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 5, 1, _eo_call_1);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);

  auto pr2 = eo::map_get(r->trk.Progress, 2);
  // force the progress to be in replicate state
  tracker::Progress::BecomeReplicate(pr2);
  // fill in the inflights window
  for (auto i = int64_t{0}; i < r->trk.MaxInflight; i++) {
    auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_0 =
      slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_2,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{1}),
        .Entries = _eo_list_0}));
    co_await raft::readMessages(r);
  }

  // 1 is noop, 2 is the first proposal we just sent.
  // so we start with 2.
  for (auto tt = int64_t{2}; tt < r->trk.MaxInflight; tt++) {
    // move forward the window
    auto _eo_call_3 = pb::MessageType::Enum(pb::MsgAppResp);
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_3,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{2}),
        .Index = New<uint64_t>(uint64_t(tt))}));
    co_await raft::readMessages(r);

    // fill in the inflights window again
    auto _eo_call_4 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_1 =
      slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_4,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{1}),
        .Entries = _eo_list_1}));
    auto ms = co_await raft::readMessages(r);
    require::Len(t, ms, 1, nullptr);
    require::Equal(t, pb::MsgApp, pb::Message::GetType(eo::at(ms, 0)), nullptr);

    // ensure 1
    require::True(t, tracker::Progress::IsPaused(pr2), nullptr);

    // ensure 2
    for (auto i = int64_t{0}; i < tt; i++) {
      auto _eo_call_5 = pb::MessageType::Enum(pb::MsgAppResp);
      co_await raft::Step(r,
        New<pb::Message>(pb::Message{.Type = _eo_call_5,
          .To = New<uint64_t>(uint64_t{1}),
          .From = New<uint64_t>(uint64_t{2}),
          .Index = New<uint64_t>(uint64_t(i))}));
      require::True(t, tracker::Progress::IsPaused(pr2), nullptr);
    }
  }
}

// TestMsgAppFlowControlRecvHeartbeat ensures a heartbeat response
// frees one slot if the window is full.
auto TestMsgAppFlowControlRecvHeartbeat(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r = co_await newTestRaft(1, 5, 1, _eo_call_1);
  co_await raft::becomeCandidate(r);
  co_await raft::becomeLeader(r);

  auto pr2 = eo::map_get(r->trk.Progress, 2);
  // force the progress to be in replicate state
  tracker::Progress::BecomeReplicate(pr2);
  // fill in the inflights window
  for (auto i = int64_t{0}; i < r->trk.MaxInflight; i++) {
    auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_0 =
      slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
    co_await raft::Step(r,
      New<pb::Message>(pb::Message{.Type = _eo_call_2,
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{1}),
        .Entries = _eo_list_0}));
    co_await raft::readMessages(r);
  }

  for (auto tt = int64_t{1}; tt < 5; tt++) {
    // recv tt msgHeartbeatResp and expect one free slot
    for (auto i = int64_t{0}; i < tt; i++) {
      require::True(t, tracker::Progress::IsPaused(pr2), nullptr);
      // Unpauses the progress, sends an empty MsgApp, and pauses it again.
      auto _eo_call_3 = pb::MessageType::Enum(pb::MsgHeartbeatResp);
      co_await raft::Step(r,
        New<pb::Message>(
          pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{2})}));
      auto ms = co_await raft::readMessages(r);
      require::Len(t, ms, 1, nullptr);
      require::Equal(t, pb::MsgApp, pb::Message::GetType(eo::at(ms, 0)), nullptr);
      require::Empty(t, pb::Message::GetEntries(eo::at(ms, 0)), nullptr);
    }

    // No more appends are sent if there are no heartbeats.
    for (auto i = int64_t{0}; i < 10; i++) {
      require::True(t, tracker::Progress::IsPaused(pr2), nullptr);
      auto _eo_call_4 = pb::MessageType::Enum(pb::MsgProp);
      auto _eo_list_1 =
        slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("somedata"s)})});
      co_await raft::Step(r,
        New<pb::Message>(pb::Message{.Type = _eo_call_4,
          .To = New<uint64_t>(uint64_t{1}),
          .From = New<uint64_t>(uint64_t{1}),
          .Entries = _eo_list_1}));
      auto ms = co_await raft::readMessages(r);
      require::Empty(t, ms, nullptr);
    }

    // clear all pending messages.
    auto _eo_call_5 = pb::MessageType::Enum(pb::MsgHeartbeatResp);
    co_await raft::Step(r,
      New<pb::Message>(
        pb::Message{.Type = _eo_call_5, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{2})}));
    co_await raft::readMessages(r);
  }
}

} // namespace go_etcd_io_raft_v3
