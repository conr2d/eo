//@L rawnode_test.go:1
#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

auto rawNodeAdapter::ApplyConfChange(rawNodeAdapter _eo_receiver, pb::ConfChangeI cc) -> func<ptr<pb::ConfState>> {
  return _eo_package::RawNode::ApplyConfChange(_eo_receiver.RawNode, cc);
}

auto rawNodeAdapter::BasicStatus(rawNodeAdapter _eo_receiver) -> _eo_package::BasicStatus {
  return _eo_package::RawNode::BasicStatus(_eo_receiver.RawNode);
}

auto rawNodeAdapter::Bootstrap(rawNodeAdapter _eo_receiver, slice<Peer> peers) -> func<error> {
  return _eo_package::RawNode::Bootstrap(_eo_receiver.RawNode, peers);
}

auto rawNodeAdapter::HasReady(rawNodeAdapter _eo_receiver) -> bool {
  return _eo_package::RawNode::HasReady(_eo_receiver.RawNode);
}

auto rawNodeAdapter::ReportSnapshot(rawNodeAdapter _eo_receiver, uint64_t id, SnapshotStatus status) -> func<> {
  return _eo_package::RawNode::ReportSnapshot(_eo_receiver.RawNode, id, status);
}

auto rawNodeAdapter::ReportUnreachable(rawNodeAdapter _eo_receiver, uint64_t id) -> func<> {
  return _eo_package::RawNode::ReportUnreachable(_eo_receiver.RawNode, id);
}

auto rawNodeAdapter::Tick(rawNodeAdapter _eo_receiver) -> func<> {
  return _eo_package::RawNode::Tick(_eo_receiver.RawNode);
}

void rawNodeAdapter::TickQuiesced(rawNodeAdapter _eo_receiver) {
  return _eo_package::RawNode::TickQuiesced(_eo_receiver.RawNode);
}

auto rawNodeAdapter::TransferLeader(rawNodeAdapter _eo_receiver, uint64_t transferee) -> func<> {
  return _eo_package::RawNode::TransferLeader(_eo_receiver.RawNode, transferee);
}

auto rawNodeAdapter::WithProgress(rawNodeAdapter _eo_receiver,
  fn<void(uint64_t, ProgressType, tracker::Progress)> visitor) -> func<> {
  return _eo_package::RawNode::WithProgress(_eo_receiver.RawNode, visitor);
}

auto rawNodeAdapter::acceptReady(rawNodeAdapter _eo_receiver, _eo_package::Ready rd) -> func<> {
  return _eo_package::RawNode::acceptReady(_eo_receiver.RawNode, rd);
}

auto rawNodeAdapter::applyUnstableEntries(rawNodeAdapter _eo_receiver) -> bool {
  return _eo_package::RawNode::applyUnstableEntries(_eo_receiver.RawNode);
}

auto rawNodeAdapter::readyWithoutAccept(rawNodeAdapter _eo_receiver) -> func<_eo_package::Ready> {
  return _eo_package::RawNode::readyWithoutAccept(_eo_receiver.RawNode);
}

auto rawNodeAdapter::TransferLeadership(ptr<rawNodeAdapter> a,
  context::Context _eo_arg_0,
  uint64_t _eo_arg_1,
  uint64_t transferee) -> func<> {
  co_await _eo_package::RawNode::TransferLeader(a->RawNode, transferee);
}

auto rawNodeAdapter::ForgetLeader(ptr<rawNodeAdapter> a, context::Context _eo_arg_0) -> func<error> {
  co_return co_await _eo_package::RawNode::ForgetLeader(a->RawNode);
}

auto rawNodeAdapter::Stop(ptr<rawNodeAdapter> a) -> func<> {
  co_return;
}

auto rawNodeAdapter::Status(ptr<rawNodeAdapter> a) -> func<_eo_package::Status> {
  co_return co_await _eo_package::RawNode::Status(a->RawNode);
}

auto rawNodeAdapter::Advance(ptr<rawNodeAdapter> a) -> func<> {
  co_await _eo_package::RawNode::Advance(a->RawNode, _eo_package::Ready{});
}

auto rawNodeAdapter::Ready(ptr<rawNodeAdapter> a) -> chan<_eo_package::Ready> {
  return nullptr;
}

// Node takes more contexts. Easy enough to fix.

auto rawNodeAdapter::Campaign(ptr<rawNodeAdapter> a, context::Context _eo_arg_0) -> func<error> {
  co_return co_await _eo_package::RawNode::Campaign(a->RawNode);
}

auto rawNodeAdapter::ReadIndex(ptr<rawNodeAdapter> a, context::Context _eo_arg_0, slice<uint8_t> rctx) -> func<error> {
  co_await _eo_package::RawNode::ReadIndex(a->RawNode, rctx);
  // RawNode swallowed the error in ReadIndex, it probably should not do that.
  co_return nullptr;
}

auto rawNodeAdapter::Step(ptr<rawNodeAdapter> a, context::Context _eo_arg_0, ptr<pb::Message> m) -> func<error> {
  co_return co_await _eo_package::RawNode::Step(a->RawNode, m);
}

auto rawNodeAdapter::Propose(ptr<rawNodeAdapter> a, context::Context _eo_arg_0, slice<uint8_t> data) -> func<error> {
  co_return co_await _eo_package::RawNode::Propose(a->RawNode, data);
}

auto rawNodeAdapter::ProposeConfChange(ptr<rawNodeAdapter> a,
  context::Context _eo_arg_0,
  pb::ConfChangeI cc) -> func<error> {
  co_return co_await _eo_package::RawNode::ProposeConfChange(a->RawNode, cc);
}

// TestRawNodeStep ensures that RawNode.Step ignore local message.
auto TestRawNodeStep(ptr<testing::T> t) -> func<> {
  for (auto [i, msgn] : eo::range(pb::MessageType_name)) {
    co_await testing::T::Run(t, msgn, [=](ptr<testing::T> t) mutable -> func<> {
      auto s = NewMemoryStorage();
      co_await MemoryStorage::SetHardState(s,
        New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(uint64_t{1}), .Commit = New<uint64_t>(uint64_t{1})}));
      auto _eo_list_0 = slice<ptr<pb::Entry>>::of(
        {New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{1})})});
      co_await MemoryStorage::Append(s, _eo_list_0);
      auto _eo_list_1 = slice<uint64_t>::of({1});
      auto _eo_call_0 = co_await MemoryStorage::ApplySnapshot(s,
        New<pb::Snapshot>(pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
                                         .ConfState = New<pb::ConfState>(pb::ConfState{
                                           .Voters = _eo_list_1,
                                         }),
                                         .Index = New<uint64_t>(uint64_t{1}),
                                         .Term = New<uint64_t>(uint64_t{1}),
                                       })}));
      require::NoError(t, _eo_call_0, slice<any>::of({"#%d"s, i}));
      // Append an empty entry to make sure the non-local messages (like
      // vote requests) are ignored and don't trigger assertions.
      auto [rawNode, err] = co_await NewRawNode(newTestConfig(1, 10, 1, s));
      require::NoError(t, err, slice<any>::of({"#%d"s, i}));
      auto msgt = pb::MessageType(i);
      err = co_await RawNode::Step(rawNode, New<pb::Message>(pb::Message{.Type = pb::MessageType::Enum(msgt)}));
      // LocalMsg should be ignored.
      if (IsLocalMsg(msgt)) {
        assert::Equal(t, ErrStepLocalMsg, err, slice<any>::of({"#%d"s, i}));
      }
      co_return;
    });
  }
}

// TestNodeStepUnblock from node_test.go has no equivalent in rawNode because there is
// no goroutine in RawNode.

// TestRawNodeProposeAndConfChange tests the configuration change mechanism. Each
// test case sends a configuration change which is either simple or joint, verifies
// that it applies and that the resulting ConfState matches expectations, and for
// joint configurations makes sure that they are exited successfully.
auto TestRawNodeProposeAndConfChange(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    pb::ConfChangeI cc{};
    ptr<pb::ConfState> exp{};
    ptr<pb::ConfState> exp2{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = pb::ConfChangeType::Enum(pb::ConfChangeAddNode);
  auto _eo_call_1 = pb::ConfChangeType::Enum(pb::ConfChangeAddNode);
  auto _eo_call_2 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_call_3 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_call_4 = pb::ConfChangeTransition::Enum(pb::ConfChangeTransitionJointExplicit);
  auto _eo_call_5 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_call_6 = pb::ConfChangeTransition::Enum(pb::ConfChangeTransitionJointImplicit);
  auto _eo_call_7 = pb::ConfChangeType::Enum(pb::ConfChangeAddNode);
  auto _eo_call_8 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_call_9 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_call_10 = pb::ConfChangeType::Enum(pb::ConfChangeAddNode);
  auto _eo_call_11 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_call_12 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_call_13 = pb::ConfChangeTransition::Enum(pb::ConfChangeTransitionJointExplicit);
  auto _eo_call_14 = pb::ConfChangeType::Enum(pb::ConfChangeAddNode);
  auto _eo_call_15 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_call_16 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_call_17 = pb::ConfChangeTransition::Enum(pb::ConfChangeTransitionJointImplicit);
  auto testCases = slice<_eo_struct_0>::of({
    // V1 config change.
    _eo_struct_0{
      New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_0, .NodeId = New<uint64_t>(uint64_t{2})}),
      New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2})}),
      nullptr,
    },
    // Proposing the same as a V2 change works just the same, without entering
    // a joint config.
    _eo_struct_0{
      New<pb::ConfChangeV2>(pb::ConfChangeV2{.Changes = slice<ptr<pb::ConfChangeSingle>>::of({
                                               New<pb::ConfChangeSingle>(pb::ConfChangeSingle{
                                                 .Type = _eo_call_1, .NodeId = New<uint64_t>(uint64_t{2})}),
                                             })}),
      New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2})}),
      nullptr,
    },
    // Ditto if we add it as a learner instead.
    _eo_struct_0{
      New<pb::ConfChangeV2>(pb::ConfChangeV2{.Changes = slice<ptr<pb::ConfChangeSingle>>::of({
                                               New<pb::ConfChangeSingle>(pb::ConfChangeSingle{
                                                 .Type = _eo_call_2, .NodeId = New<uint64_t>(uint64_t{2})}),
                                             })}),
      New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1}), .Learners = slice<uint64_t>::of({2})}),
      nullptr,
    },
    // We can ask explicitly for joint consensus if we want it.
    _eo_struct_0{
      New<pb::ConfChangeV2>(pb::ConfChangeV2{
        .Transition = _eo_call_4,
        .Changes = slice<ptr<pb::ConfChangeSingle>>::of({
          New<pb::ConfChangeSingle>(
            pb::ConfChangeSingle{.Type = _eo_call_3, .NodeId = New<uint64_t>(uint64_t{2})}),
        }),
      }),
      New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1}),
        .Learners = slice<uint64_t>::of({2}),
        .VotersOutgoing = slice<uint64_t>::of({1})}),
      New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1}), .Learners = slice<uint64_t>::of({2})}),
    },
    // Ditto, but with implicit transition (the harness checks this).
    _eo_struct_0{
      New<pb::ConfChangeV2>(pb::ConfChangeV2{
        .Transition = _eo_call_6,
        .Changes = slice<ptr<pb::ConfChangeSingle>>::of({
          New<pb::ConfChangeSingle>(
            pb::ConfChangeSingle{.Type = _eo_call_5, .NodeId = New<uint64_t>(uint64_t{2})}),
        }),
      }),
      New<pb::ConfState>(pb::ConfState{
        .Voters = slice<uint64_t>::of({1}),
        .Learners = slice<uint64_t>::of({2}),
        .VotersOutgoing = slice<uint64_t>::of({1}),
        .AutoLeave = New<bool>(true),
      }),
      New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1}), .Learners = slice<uint64_t>::of({2})}),
    },
    // Add a new node and demote n1. This exercises the interesting case in
    // which we really need joint config changes and also need LearnersNext.
    _eo_struct_0{
      New<pb::ConfChangeV2>(pb::ConfChangeV2{.Changes = slice<ptr<pb::ConfChangeSingle>>::of({
                                               New<pb::ConfChangeSingle>(pb::ConfChangeSingle{
                                                 .Type = _eo_call_7, .NodeId = New<uint64_t>(uint64_t{2})}),
                                               New<pb::ConfChangeSingle>(pb::ConfChangeSingle{
                                                 .Type = _eo_call_8, .NodeId = New<uint64_t>(uint64_t{1})}),
                                               New<pb::ConfChangeSingle>(pb::ConfChangeSingle{
                                                 .Type = _eo_call_9, .NodeId = New<uint64_t>(uint64_t{3})}),
                                             })}),
      New<pb::ConfState>(pb::ConfState{
        .Voters = slice<uint64_t>::of({2}),
        .Learners = slice<uint64_t>::of({3}),
        .VotersOutgoing = slice<uint64_t>::of({1}),
        .LearnersNext = slice<uint64_t>::of({1}),
        .AutoLeave = New<bool>(true),
      }),
      New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({2}), .Learners = slice<uint64_t>::of({1, 3})}),
    },
    // Ditto explicit.
    _eo_struct_0{
      New<pb::ConfChangeV2>(pb::ConfChangeV2{
        .Transition = _eo_call_13,
        .Changes = slice<ptr<pb::ConfChangeSingle>>::of({
          New<pb::ConfChangeSingle>(
            pb::ConfChangeSingle{.Type = _eo_call_10, .NodeId = New<uint64_t>(uint64_t{2})}),
          New<pb::ConfChangeSingle>(
            pb::ConfChangeSingle{.Type = _eo_call_11, .NodeId = New<uint64_t>(uint64_t{1})}),
          New<pb::ConfChangeSingle>(
            pb::ConfChangeSingle{.Type = _eo_call_12, .NodeId = New<uint64_t>(uint64_t{3})}),
        }),
      }),
      New<pb::ConfState>(pb::ConfState{
        .Voters = slice<uint64_t>::of({2}),
        .Learners = slice<uint64_t>::of({3}),
        .VotersOutgoing = slice<uint64_t>::of({1}),
        .LearnersNext = slice<uint64_t>::of({1}),
      }),
      New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({2}), .Learners = slice<uint64_t>::of({1, 3})}),
    },
    // Ditto implicit.
    _eo_struct_0{
      New<pb::ConfChangeV2>(pb::ConfChangeV2{
        .Transition = _eo_call_17,
        .Changes = slice<ptr<pb::ConfChangeSingle>>::of({
          New<pb::ConfChangeSingle>(
            pb::ConfChangeSingle{.Type = _eo_call_14, .NodeId = New<uint64_t>(uint64_t{2})}),
          New<pb::ConfChangeSingle>(
            pb::ConfChangeSingle{.Type = _eo_call_15, .NodeId = New<uint64_t>(uint64_t{1})}),
          New<pb::ConfChangeSingle>(
            pb::ConfChangeSingle{.Type = _eo_call_16, .NodeId = New<uint64_t>(uint64_t{3})}),
        }),
      }),
      New<pb::ConfState>(pb::ConfState{
        .Voters = slice<uint64_t>::of({2}),
        .Learners = slice<uint64_t>::of({3}),
        .VotersOutgoing = slice<uint64_t>::of({1}),
        .LearnersNext = slice<uint64_t>::of({1}),
        .AutoLeave = New<bool>(true),
      }),
      New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({2}), .Learners = slice<uint64_t>::of({1, 3})}),
    },
  });

  for (auto [_eo_range_key, tc] : eo::range(testCases)) {
    co_await testing::T::Run(t, ""s, [=](ptr<testing::T> t) mutable -> func<> {
      pb::EnsureConfState(tc.exp);
      pb::EnsureConfState(tc.exp2);
      auto _eo_call_18 = withPeers(slice<uint64_t>::of({1}));
      auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_18}));
      auto [rawNode, err] = co_await NewRawNode(newTestConfig(1, 10, 1, s));
      require::NoError(t, err, nullptr);

      co_await RawNode::Campaign(rawNode);
      auto proposed = false;
      uint64_t lastIndex{};
      slice<uint8_t> ccdata{};
      // Propose the ConfChange, wait until it applies, save the resulting
      // ConfState.
      ptr<pb::ConfState> cs{};
      while (cs == nullptr) {
        auto rd = co_await RawNode::Ready(rawNode);
        co_await MemoryStorage::Append(s, rd.Entries);
        for (auto [_eo_range_key, ent] : eo::range(rd.CommittedEntries)) {
          pb::ConfChangeI cc{};
          if (pb::Entry::GetType(ent) == pb::EntryConfChange) {
            auto ccc = New<pb::ConfChange>(pb::ConfChange{});
            require::NoError(t, proto::Unmarshal(pb::Entry::GetData(ent), ccc), nullptr);
            cc = ccc;
          } else if (pb::Entry::GetType(ent) == pb::EntryConfChangeV2) {
            auto ccc = New<pb::ConfChangeV2>(pb::ConfChangeV2{});
            require::NoError(t, proto::Unmarshal(pb::Entry::GetData(ent), ccc), nullptr);
            cc = ccc;
          }
          if (cc != nullptr) {
            cs = co_await RawNode::ApplyConfChange(rawNode, cc);
          }
        }
        co_await RawNode::Advance(rawNode, rd);
        // Once we are the leader, propose a command and a ConfChange.
        if (!proposed && rd.SoftState->Lead == rawNode->raft->id) {
          require::NoError(t, co_await RawNode::Propose(rawNode, eo::bytes_from_string("somedata"s)), nullptr);
          if (auto [ccv1, ok] = tc.cc.AsV1(); ok) {
            std::tie(ccdata, err) = proto::Marshal(ccv1);
            require::NoError(t, err, nullptr);
            co_await RawNode::ProposeConfChange(rawNode, ccv1);
          } else {
            auto ccv2 = tc.cc.AsV2();
            std::tie(ccdata, err) = proto::Marshal(ccv2);
            require::NoError(t, err, nullptr);
            co_await RawNode::ProposeConfChange(rawNode, ccv2);
          }
          proposed = true;
        }
      }

      // Check that the last index is exactly the conf change we put in,
      // down to the bits. Note that this comes from the Storage, which
      // will not reflect any unstable entries that we'll only be presented
      // with in the next Ready.
      std::tie(lastIndex, err) = co_await MemoryStorage::LastIndex(s);
      require::NoError(t, err, nullptr);

      slice<ptr<pb::Entry>> entries{};
      std::tie(entries, err) =
        co_await MemoryStorage::Entries(s, lastIndex - 1, lastIndex + 1, uint64_t{18446744073709551615u});
      require::NoError(t, err, nullptr);
      require::Len(t, entries, 2, nullptr);
      auto _eo_call_19 = pb::Entry::GetData(eo::at(entries, 0));
      assert::Equal(t, eo::bytes_from_string("somedata"s), _eo_call_19, nullptr);

      auto typ = pb::EntryConfChange;
      if (auto ok = std::get<1>(tc.cc.AsV1()); !ok) {
        typ = pb::EntryConfChangeV2;
      }
      require::Equal(t, typ, pb::Entry::GetType(eo::at(entries, 1)), nullptr);
      assert::Equal(t, ccdata, pb::Entry::GetData(eo::at(entries, 1)), nullptr);

      require::Equal(t, tc.exp, cs, nullptr);

      uint64_t maybePlusOne{};
      if (auto [autoLeave, ok] = pb::ConfChangeV2::EnterJoint(tc.cc.AsV2()); ok && autoLeave) {
        // If this is an auto-leaving joint conf change, it will have
        // appended the entry that auto-leaves, so add one to the last
        // index that forms the basis of our expectations on
        // pendingConfIndex. (Recall that lastIndex was taken from stable
        // storage, but this auto-leaving entry isn't on stable storage
        // yet).
        maybePlusOne = 1;
      }
      require::Equal(t, lastIndex + maybePlusOne, rawNode->raft->pendingConfIndex, nullptr);

      // Move the RawNode along. If the ConfChange was simple, nothing else
      // should happen. Otherwise, we're in a joint state, which is either
      // left automatically or not. If not, we add the proposal that leaves
      // it manually.
      auto rd = co_await RawNode::Ready(rawNode);
      slice<uint8_t> context{};
      if (!pb::ConfState::GetAutoLeave(tc.exp)) {
        require::Empty(t, rd.Entries, nullptr);
        co_await RawNode::Advance(rawNode, rd);
        if (tc.exp2 == nullptr) {
          co_return;
        }
        context = eo::bytes_from_string("manual"s);
        testing::T::Log(t, slice<any>::of({"leaving joint state manually"s}));
        require::NoError(t,
          co_await RawNode::ProposeConfChange(rawNode, New<pb::ConfChangeV2>(pb::ConfChangeV2{.Context = context})),
          nullptr);
        rd = co_await RawNode::Ready(rawNode);
      }

      // Check that the right ConfChange comes out.
      require::Len(t, rd.Entries, 1, nullptr);
      require::Equal(t, pb::EntryConfChangeV2, pb::Entry::GetType(eo::at(rd.Entries, 0)), nullptr);
      auto cc = New<pb::ConfChangeV2>(pb::ConfChangeV2{});
      require::NoError(t, proto::Unmarshal(pb::Entry::GetData(eo::at(rd.Entries, 0)), cc), nullptr);
      require::True(t, proto::Equal(New<pb::ConfChangeV2>(pb::ConfChangeV2{.Context = context}), cc), nullptr);

      // Lie and pretend the ConfChange applied. It won't do so because now
      // we require the joint quorum and we're only running one node.
      cs = co_await RawNode::ApplyConfChange(rawNode, cc);
      require::Equal(t, tc.exp2, cs, nullptr);

      co_await RawNode::Advance(rawNode, rd);
      co_return;
    });
  }
}

// TestRawNodeJointAutoLeave tests the configuration change auto leave even leader
// lost leadership.
auto TestRawNodeJointAutoLeave(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
  auto _eo_call_1 = pb::ConfChangeTransition::Enum(pb::ConfChangeTransitionJointImplicit);
  auto testCc = New<pb::ConfChangeV2>(pb::ConfChangeV2{
    .Transition = _eo_call_1,
    .Changes = slice<ptr<pb::ConfChangeSingle>>::of({
      New<pb::ConfChangeSingle>(pb::ConfChangeSingle{.Type = _eo_call_0, .NodeId = New<uint64_t>(uint64_t{2})}),
    }),
  });
  auto expCs = New<pb::ConfState>(pb::ConfState{
    .Voters = slice<uint64_t>::of({1}),
    .Learners = slice<uint64_t>::of({2}),
    .VotersOutgoing = slice<uint64_t>::of({1}),
    .AutoLeave = New<bool>(true),
  });
  auto exp2Cs = New<pb::ConfState>(
    pb::ConfState{.Voters = slice<uint64_t>::of({1}), .Learners = slice<uint64_t>::of({2}), .AutoLeave = New<bool>(false)});

  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto [rawNode, err] = co_await NewRawNode(newTestConfig(1, 10, 1, s));
  require::NoError(t, err, nullptr);

  co_await RawNode::Campaign(rawNode);
  auto proposed = false;
  uint64_t lastIndex{};
  slice<uint8_t> ccdata{};
  // Propose the ConfChange, wait until it applies, save the resulting
  // ConfState.
  ptr<pb::ConfState> cs{};
  while (cs == nullptr) {
    auto rd = co_await RawNode::Ready(rawNode);
    co_await MemoryStorage::Append(s, rd.Entries);
    for (auto [_eo_range_key, ent] : eo::range(rd.CommittedEntries)) {
      pb::ConfChangeI cc{};
      if (pb::Entry::GetType(ent) == pb::EntryConfChangeV2) {
        auto ccc = New<pb::ConfChangeV2>(pb::ConfChangeV2{});
        require::NoError(t, proto::Unmarshal(pb::Entry::GetData(ent), ccc), nullptr);
        cc = ccc;
      }
      if (cc != nullptr) {
        // Force it step down.
        co_await RawNode::Step(rawNode,
          New<pb::Message>(pb::Message{.Type = pb::MessageType::Enum(pb::MsgHeartbeatResp),
            .From = New<uint64_t>(uint64_t{1}),
            .Term = New<uint64_t>(rawNode->raft->Term + 1)}));
        cs = co_await RawNode::ApplyConfChange(rawNode, cc);
      }
    }
    co_await RawNode::Advance(rawNode, rd);
    // Once we are the leader, propose a command and a ConfChange.
    if (!proposed && rd.SoftState->Lead == rawNode->raft->id) {
      require::NoError(t, co_await RawNode::Propose(rawNode, eo::bytes_from_string("somedata"s)), nullptr);
      std::tie(ccdata, err) = proto::Marshal(testCc);
      require::NoError(t, err, nullptr);
      co_await RawNode::ProposeConfChange(rawNode, testCc);
      proposed = true;
    }
  }

  // Check that the last index is exactly the conf change we put in,
  // down to the bits. Note that this comes from the Storage, which
  // will not reflect any unstable entries that we'll only be presented
  // with in the next Ready.
  std::tie(lastIndex, err) = co_await MemoryStorage::LastIndex(s);
  require::NoError(t, err, nullptr);

  slice<ptr<pb::Entry>> entries{};
  std::tie(entries, err) =
    co_await MemoryStorage::Entries(s, lastIndex - 1, lastIndex + 1, uint64_t{18446744073709551615u});
  require::NoError(t, err, nullptr);
  require::Len(t, entries, 2, nullptr);
  auto _eo_call_3 = pb::Entry::GetData(eo::at(entries, 0));
  assert::Equal(t, eo::bytes_from_string("somedata"s), _eo_call_3, nullptr);
  require::Equal(t, pb::EntryConfChangeV2, pb::Entry::GetType(eo::at(entries, 1)), nullptr);
  assert::Equal(t, ccdata, pb::Entry::GetData(eo::at(entries, 1)), nullptr);

  require::Equal(t, expCs, cs, nullptr);

  require::Zero(t, rawNode->raft->pendingConfIndex, nullptr);

  // Move the RawNode along. It should not leave joint because it's follower.
  auto rd = co_await RawNode::readyWithoutAccept(rawNode);
  // Check that the right ConfChange comes out.
  require::Empty(t, rd.Entries, nullptr);

  // Make it leader again. It should leave joint automatically after moving apply index.
  co_await RawNode::Campaign(rawNode);
  rd = co_await RawNode::Ready(rawNode);
  auto _eo_call_4 = DescribeReady(rd, nullptr);
  testing::T::Log(t, slice<any>::of({_eo_call_4}));
  co_await MemoryStorage::Append(s, rd.Entries);
  co_await RawNode::Advance(rawNode, rd);
  rd = co_await RawNode::Ready(rawNode);
  auto _eo_call_5 = DescribeReady(rd, nullptr);
  testing::T::Log(t, slice<any>::of({_eo_call_5}));
  co_await MemoryStorage::Append(s, rd.Entries);
  co_await RawNode::Advance(rawNode, rd);
  rd = co_await RawNode::Ready(rawNode);
  auto _eo_call_6 = DescribeReady(rd, nullptr);
  testing::T::Log(t, slice<any>::of({_eo_call_6}));
  co_await MemoryStorage::Append(s, rd.Entries);
  co_await RawNode::Advance(rawNode, rd);
  rd = co_await RawNode::Ready(rawNode);
  auto _eo_call_7 = DescribeReady(rd, nullptr);
  testing::T::Log(t, slice<any>::of({_eo_call_7}));
  co_await MemoryStorage::Append(s, rd.Entries);
  // Check that the right ConfChange comes out.
  require::Len(t, rd.Entries, 1, nullptr);
  require::Equal(t, pb::EntryConfChangeV2, pb::Entry::GetType(eo::at(rd.Entries, 0)), nullptr);
  auto cc = New<pb::ConfChangeV2>(pb::ConfChangeV2{});
  require::NoError(t, proto::Unmarshal(pb::Entry::GetData(eo::at(rd.Entries, 0)), cc), nullptr);
  require::True(t, proto::Equal(New<pb::ConfChangeV2>(pb::ConfChangeV2{}), cc), nullptr);
  // Lie and pretend the ConfChange applied. It won't do so because now
  // we require the joint quorum and we're only running one node.
  cs = co_await RawNode::ApplyConfChange(rawNode, cc);
  require::Equal(t, exp2Cs, cs, nullptr);
}

// TestRawNodeProposeAddDuplicateNode ensures that two proposes to add the same node should
// not affect the later propose to add new node.
auto TestRawNodeProposeAddDuplicateNode(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto [rawNode, err] = co_await NewRawNode(newTestConfig(1, 10, 1, s));
  require::NoError(t, err, nullptr);

  auto rd = co_await RawNode::Ready(rawNode);
  co_await MemoryStorage::Append(s, rd.Entries);
  co_await RawNode::Advance(rawNode, rd);

  co_await RawNode::Campaign(rawNode);
  for (;;) {
    rd = co_await RawNode::Ready(rawNode);
    co_await MemoryStorage::Append(s, rd.Entries);
    if (rd.SoftState->Lead == rawNode->raft->id) {
      co_await RawNode::Advance(rawNode, rd);
      break;
    }
    co_await RawNode::Advance(rawNode, rd);
  }

  auto proposeConfChangeAndApply = [=, &rd](ptr<pb::ConfChange> cc) mutable -> func<> {
    co_await RawNode::ProposeConfChange(rawNode, cc);
    rd = co_await RawNode::Ready(rawNode);
    co_await MemoryStorage::Append(s, rd.Entries);
    for (auto [_eo_range_key, entry] : eo::range(rd.CommittedEntries)) {
      if (pb::Entry::GetType(entry) == pb::EntryConfChange) {
        auto cc = New<pb::ConfChange>(pb::ConfChange{});
        proto::Unmarshal(pb::Entry::GetData(entry), cc);
        co_await RawNode::ApplyConfChange(rawNode, cc);
      }
    }
    co_await RawNode::Advance(rawNode, rd);
    co_return;
  };

  auto cc1 = New<pb::ConfChange>(
    pb::ConfChange{.Type = pb::ConfChangeType::Enum(pb::ConfChangeAddNode), .NodeId = New<uint64_t>(uint64_t{1})});
  slice<uint8_t> ccdata1{};
  std::tie(ccdata1, err) = proto::Marshal(cc1);
  require::NoError(t, err, nullptr);
  co_await proposeConfChangeAndApply(cc1);

  // try to add the same node again
  co_await proposeConfChangeAndApply(cc1);

  // the new node join should be ok
  auto cc2 = New<pb::ConfChange>(
    pb::ConfChange{.Type = pb::ConfChangeType::Enum(pb::ConfChangeAddNode), .NodeId = New<uint64_t>(uint64_t{2})});
  slice<uint8_t> ccdata2{};
  std::tie(ccdata2, err) = proto::Marshal(cc2);
  require::NoError(t, err, nullptr);
  co_await proposeConfChangeAndApply(cc2);

  uint64_t lastIndex{};
  std::tie(lastIndex, err) = co_await MemoryStorage::LastIndex(s);
  require::NoError(t, err, nullptr);

  // the last three entries should be: ConfChange cc1, cc1, cc2
  slice<ptr<pb::Entry>> entries{};
  std::tie(entries, err) =
    co_await MemoryStorage::Entries(s, lastIndex - 2, lastIndex + 1, uint64_t{18446744073709551615u});
  require::NoError(t, err, nullptr);
  require::Len(t, entries, 3, nullptr);
  assert::Equal(t, ccdata1, pb::Entry::GetData(eo::at(entries, 0)), nullptr);
  assert::Equal(t, ccdata2, pb::Entry::GetData(eo::at(entries, 2)), nullptr);
}

// TestRawNodeReadIndex ensures that Rawnode.ReadIndex sends the MsgReadIndex message
// to the underlying raft. It also ensures that ReadState can be read out.
auto TestRawNodeReadIndex(ptr<testing::T> t) -> func<> {
  auto msgs = New<slice<ptr<pb::Message>>>();
  auto appendStep = [=](ptr<raft> _eo_arg_0, ptr<pb::Message> m) mutable -> error {
    *msgs = eo::append(*msgs, {m});
    return nullptr;
  };
  auto wrs = slice<ReadState>::of({ReadState{.Index = uint64_t{1}, .RequestCtx = eo::bytes_from_string("somedata"s)}});

  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto c = newTestConfig(1, 10, 1, s);
  auto [rawNode, err] = co_await NewRawNode(c);
  require::NoError(t, err, nullptr);

  rawNode->raft->readStates = wrs;
  // ensure the ReadStates can be read out
  assert::True(t, RawNode::HasReady(rawNode), nullptr);
  auto rd = co_await RawNode::Ready(rawNode);
  assert::Equal(t, wrs, rd.ReadStates, nullptr);
  co_await MemoryStorage::Append(s, rd.Entries);
  co_await RawNode::Advance(rawNode, rd);
  // ensure raft.readStates is reset after advance
  assert::Nil(t, rawNode->raft->readStates, nullptr);

  auto wrequestCtx = eo::bytes_from_string("somedata2"s);
  co_await RawNode::Campaign(rawNode);
  for (;;) {
    rd = co_await RawNode::Ready(rawNode);
    co_await MemoryStorage::Append(s, rd.Entries);

    if (rd.SoftState->Lead == rawNode->raft->id) {
      co_await RawNode::Advance(rawNode, rd);

      // Once we are the leader, issue a ReadIndex request
      rawNode->raft->step = appendStep;
      co_await RawNode::ReadIndex(rawNode, wrequestCtx);
      break;
    }
    co_await RawNode::Advance(rawNode, rd);
  }
  // ensure that MsgReadIndex message is sent to the underlying raft
  require::Len(t, *msgs, 1, nullptr);
  assert::Equal(t, pb::MsgReadIndex, pb::Message::GetType(eo::at(*msgs, 0)), nullptr);
  auto _eo_call_1 = pb::Message::GetEntries(eo::at(*msgs, 0));
  auto _eo_call_2 = pb::Entry::GetData(eo::at(_eo_call_1, 0));
  assert::Equal(t, wrequestCtx, _eo_call_2, nullptr);
}

// TestBlockProposal from node_test.go has no equivalent in rawNode because there is
// no leader check in RawNode.

// TestNodeTick from node_test.go has no equivalent in rawNode because
// it reaches into the raft object which is not exposed.

// TestNodeStop from node_test.go has no equivalent in rawNode because there is
// no goroutine in RawNode.

// TestRawNodeStart ensures that a node can be started correctly. Note that RawNode
// requires the application to bootstrap the state, i.e. it does not accept peers
// and will not create faux configuration change entries.
auto TestRawNodeStart(ptr<testing::T> t) -> func<> {
  auto entries = slice<ptr<pb::Entry>>::of({
    New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{2}), .Data = nullptr}), // empty entry
    New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
      .Index = New<uint64_t>(uint64_t{3}),
      .Data = eo::bytes_from_string("foo"s)}), // non-empty entry
  });
  auto want = Ready{
    .SoftState = New<SoftState>(SoftState{.Lead = 1, .RaftState = StateLeader}),
    .HardState = New<pb::HardState>(pb::HardState{
      .Term = New<uint64_t>(uint64_t{1}), .Vote = New<uint64_t>(uint64_t{1}), .Commit = New<uint64_t>(uint64_t{3})}),
    .Entries = nullptr, // emitted & checked in intermediate Ready cycle
    .CommittedEntries = entries,
    .MustSync = false, // since we're only applying, not appending
  };

  auto storage = NewMemoryStorage();
  eo::at(storage->ents, 0)->Index = New<uint64_t>(uint64_t{1});

  // TODO(tbg): this is a first prototype of what bootstrapping could look
  // like (without the annoying faux ConfChanges). We want to persist a
  // ConfState at some index and make sure that this index can't be reached
  // from log position 1, so that followers are forced to pick up the
  // ConfState in order to move away from log position 1 (unless they got
  // bootstrapped in the same way already). Failing to do so would mean that
  // followers diverge from the bootstrapped nodes and don't learn about the
  // initial config.
  //
  // NB: this is exactly what CockroachDB does. The Raft log really begins at
  // index 10, so empty followers (at index 1) always need a snapshot first.
  struct appenderStorage : interface<appenderStorage> {
    using interface::interface;
    static constexpr auto _eo_name() -> std::string_view {
      return "raft.appenderStorage";
    }

    auto InitialState() const -> std::tuple<ptr<pb::HardState>, ptr<pb::ConfState>, error> {
      return _eo_call<&appenderStorage::InitialState>();
    }

    auto Entries(uint64_t lo, uint64_t hi, uint64_t maxSize) const -> func<std::tuple<slice<ptr<pb::Entry>>, error>> {
      return _eo_call<&appenderStorage::Entries>(lo, hi, maxSize);
    }

    auto Term(uint64_t i) const -> func<std::tuple<uint64_t, error>> {
      return _eo_call<&appenderStorage::Term>(i);
    }

    auto LastIndex() const -> func<std::tuple<uint64_t, error>> {
      return _eo_call<&appenderStorage::LastIndex>();
    }

    auto FirstIndex() const -> func<std::tuple<uint64_t, error>> {
      return _eo_call<&appenderStorage::FirstIndex>();
    }

    auto Snapshot() const -> func<std::tuple<ptr<pb::Snapshot>, error>> {
      return _eo_call<&appenderStorage::Snapshot>();
    }

    auto ApplySnapshot(ptr<pb::Snapshot> _eo_arg_0) const -> func<error> {
      return _eo_call<&appenderStorage::ApplySnapshot>(_eo_arg_0);
    }

    using _eo_methods = eo::methods<eo::method<&appenderStorage::InitialState, "InitialState">,
      eo::method<&appenderStorage::Entries, "Entries">, eo::method<&appenderStorage::Term, "Term">,
      eo::method<&appenderStorage::LastIndex, "LastIndex">, eo::method<&appenderStorage::FirstIndex, "FirstIndex">,
      eo::method<&appenderStorage::Snapshot, "Snapshot">, eo::method<&appenderStorage::ApplySnapshot, "ApplySnapshot">>;
  };
  auto bootstrap = [=](appenderStorage storage, ptr<pb::ConfState> cs) mutable -> func<error> {
    require::NotEmpty(t, cs->Voters, slice<any>::of({"no voters specified"s}));
    auto [fi, err] = co_await storage.FirstIndex();
    require::NoError(t, err, nullptr);
    require::GreaterOrEqual(t, fi, uint64_t{2}, slice<any>::of({"FirstIndex >= 2 is prerequisite for bootstrap"s}));

    err = std::get<1>(co_await storage.Entries(fi, fi, math::MaxUint64));
    // TODO(tbg): match exact error
    require::Error(t, err, slice<any>::of({"should not have been able to load first index"s}));

    uint64_t li{};
    std::tie(li, err) = co_await storage.LastIndex();
    require::NoError(t, err, nullptr);

    err = std::get<1>(co_await storage.Entries(li, li, math::MaxUint64));
    require::Error(t, err, slice<any>::of({"should not have been able to load last index"s}));

    ptr<pb::HardState> hs{};
    ptr<pb::ConfState> ics{};
    std::tie(hs, ics, err) = storage.InitialState();
    require::NoError(t, err, nullptr);
    require::True(t, IsEmptyHardState(hs), nullptr);
    require::Empty(t, ics->Voters, nullptr);

    auto snap = New<pb::Snapshot>(pb::Snapshot{
      .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
        .ConfState = cs,
        .Index = New<uint64_t>(uint64_t{1}),
        .Term = New<uint64_t>(uint64_t{0}),
      }),
    });
    co_return co_await storage.ApplySnapshot(snap);
  };

  require::NoError(
    t, co_await bootstrap(storage, New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1})})), nullptr);

  auto [rawNode, err] = co_await NewRawNode(newTestConfig(1, 10, 1, storage));
  require::NoError(t, err, nullptr);
  require::False(t, RawNode::HasReady(rawNode), nullptr);

  co_await RawNode::Campaign(rawNode);
  auto rd = co_await RawNode::Ready(rawNode);
  co_await MemoryStorage::Append(storage, rd.Entries);
  co_await RawNode::Advance(rawNode, rd);
  co_await RawNode::Propose(rawNode, eo::bytes_from_string("foo"s));
  require::True(t, RawNode::HasReady(rawNode), nullptr);

  rd = co_await RawNode::Ready(rawNode);
  requireEqualEntries(t, entries, rd.Entries, nullptr);
  co_await MemoryStorage::Append(storage, rd.Entries);
  co_await RawNode::Advance(rawNode, rd);

  require::True(t, RawNode::HasReady(rawNode), nullptr);
  rd = co_await RawNode::Ready(rawNode);
  require::Empty(t, rd.Entries, nullptr);
  require::False(t, rd.MustSync, nullptr);
  co_await RawNode::Advance(rawNode, rd);

  rd.SoftState = nullptr;
  want.SoftState = nullptr;

  requireEqualReady(t, want, rd);
  assert::False(t, RawNode::HasReady(rawNode), nullptr);
}

auto TestRawNodeRestart(ptr<testing::T> t) -> func<> {
  auto entries = slice<ptr<pb::Entry>>::of({
    New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{1})}),
    New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
      .Index = New<uint64_t>(uint64_t{2}),
      .Data = eo::bytes_from_string("foo"s)}),
  });
  auto st = New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(uint64_t{1}), .Commit = New<uint64_t>(uint64_t{1})});

  auto _eo_call_0 = pb::HardState::GetCommit(st);
  auto want = Ready{
    .HardState = nullptr,
    // commit up to commit index in st
    .CommittedEntries = eo::subslice(entries, 0, _eo_call_0),
    .MustSync = false,
  };

  auto _eo_call_1 = withPeers(slice<uint64_t>::of({1}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_1}));
  co_await MemoryStorage::SetHardState(storage, st);
  co_await MemoryStorage::Append(storage, entries);
  auto [rawNode, err] = co_await NewRawNode(newTestConfig(1, 10, 1, storage));
  require::NoError(t, err, nullptr);
  auto rd = co_await RawNode::Ready(rawNode);
  assert::Equal(t, want, rd, nullptr);
  co_await RawNode::Advance(rawNode, rd);
  assert::False(t, RawNode::HasReady(rawNode), nullptr);
}

auto TestRawNodeRestartFromSnapshot(ptr<testing::T> t) -> func<> {
  auto snap = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
      .ConfState = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2})}),
      .Index = New<uint64_t>(uint64_t{2}),
      .Term = New<uint64_t>(uint64_t{1}),
    }),
  });
  auto entries = slice<ptr<pb::Entry>>::of({
    New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
      .Index = New<uint64_t>(uint64_t{3}),
      .Data = eo::bytes_from_string("foo"s)}),
  });
  auto st = New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(uint64_t{1}), .Commit = New<uint64_t>(uint64_t{3})});

  auto want = Ready{
    .HardState = nullptr,
    // commit up to commit index in st
    .CommittedEntries = entries,
    .MustSync = false,
  };

  auto s = NewMemoryStorage();
  co_await MemoryStorage::SetHardState(s, st);
  co_await MemoryStorage::ApplySnapshot(s, snap);
  co_await MemoryStorage::Append(s, entries);
  auto [rawNode, err] = co_await NewRawNode(newTestConfig(1, 10, 1, s));
  require::NoError(t, err, nullptr);
  auto rd = co_await RawNode::Ready(rawNode);
  if (assert::Equal(t, want, rd, nullptr)) {
    co_await RawNode::Advance(rawNode, rd);
  }
  assert::False(t, RawNode::HasReady(rawNode), nullptr);
}

// TestNodeAdvance from node_test.go has no equivalent in rawNode because there is
// no dependency check between Ready() and Advance()
auto TestRawNodeStatus(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto [rn, err] = co_await NewRawNode(newTestConfig(1, 10, 1, s));
  require::NoError(t, err, nullptr);
  require::Nil(t, (co_await RawNode::Status(rn)).Progress, nullptr);
  require::NoError(t, co_await RawNode::Campaign(rn), nullptr);

  auto rd = co_await RawNode::Ready(rn);
  co_await MemoryStorage::Append(s, rd.Entries);
  co_await RawNode::Advance(rn, rd);
  auto status = co_await RawNode::Status(rn);
  require::Equal(t, uint64_t{1}, status.BasicStatus.SoftState.Lead, nullptr);
  require::Equal(t, StateLeader, status.BasicStatus.SoftState.RaftState, nullptr);
  require::Equal(t, *eo::map_get(rn->raft->trk.Progress, 1), eo::map_get(status.Progress, 1), nullptr);

  auto expCfg = tracker::Config{.Voters = quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{
                                  quorum::MajorityConfig(map<uint64_t, eo::empty_struct>::of({{1, eo::empty_struct{}}})),
                                  quorum::MajorityConfig{},
                                })};
  require::Equal(t, expCfg, status.Config, nullptr);
}

// TestRawNodeCommitPaginationAfterRestart is the RawNode version of
// TestNodeCommitPaginationAfterRestart. The anomaly here was even worse as the
// Raft group would forget to apply entries:
//
//   - node learns that index 11 is committed
//   - nextCommittedEnts returns index 1..10 in CommittedEntries (but index 10
//     already exceeds maxBytes), which isn't noticed internally by Raft
//   - Commit index gets bumped to 10
//   - the node persists the HardState, but crashes before applying the entries
//   - upon restart, the storage returns the same entries, but `slice` takes a
//     different code path and removes the last entry.
//   - Raft does not emit a HardState, but when the app calls Advance(), it bumps
//     its internal applied index cursor to 10 (when it should be 9)
//   - the next Ready asks the app to apply index 11 (omitting index 10), losing a
//     write.
auto TestRawNodeCommitPaginationAfterRestart(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto s = New<ignoreSizeHintMemStorage>(ignoreSizeHintMemStorage{
    .MemoryStorage = _eo_call_1,
  });
  auto persistedHardState = New<pb::HardState>(pb::HardState{
    .Term = New<uint64_t>(uint64_t{1}),
    .Vote = New<uint64_t>(uint64_t{1}),
    .Commit = New<uint64_t>(uint64_t{10}),
  });

  s->MemoryStorage->hardState = persistedHardState;
  s->MemoryStorage->ents = eo::make_slice<ptr<pb::Entry>>(10);
  uint64_t size{};
  for (auto i : eo::range(eo::len(s->MemoryStorage->ents))) {
    auto _eo_call_2 = pb::EntryType::Enum(pb::EntryNormal);
    auto ent = New<pb::Entry>(pb::Entry{
      .Term = New<uint64_t>(uint64_t{1}),
      .Index = New<uint64_t>(uint64_t(i + 1)),
      .Type = _eo_call_2,
      .Data = eo::bytes_from_string("a"s),
    });

    eo::at(s->MemoryStorage->ents, i) = ent;
    size += uint64_t(proto::Size(ent));
  }

  auto cfg = newTestConfig(1, 10, 1, s);
  // Set a MaxSizePerMsg that would suggest to Raft that the last committed entry should
  // not be included in the initial rd.CommittedEntries. However, our storage will ignore
  // this and *will* return it (which is how the Commit index ended up being 10 initially).
  cfg->MaxSizePerMsg =
    size - uint64_t(proto::Size(eo::at(s->MemoryStorage->ents, eo::len(s->MemoryStorage->ents) - 1))) - 1;

  auto _eo_call_3 = pb::EntryType::Enum(pb::EntryNormal);
  s->MemoryStorage->ents = eo::append(s->MemoryStorage->ents,
    {New<pb::Entry>(pb::Entry{
      .Term = New<uint64_t>(uint64_t{1}),
      .Index = New<uint64_t>(uint64_t{11}),
      .Type = _eo_call_3,
      .Data = eo::bytes_from_string("boom"s),
    })});

  auto [rawNode, err] = co_await NewRawNode(cfg);
  require::NoError(t, err, nullptr);

  for (auto highestApplied = uint64_t{0}; highestApplied != 11;) {
    auto rd = co_await RawNode::Ready(rawNode);
    auto n = eo::len(rd.CommittedEntries);
    require::NotZero(t, n, slice<any>::of({"stopped applying entries at index %d"s, highestApplied}));
    auto next = pb::Entry::GetIndex(eo::at(rd.CommittedEntries, 0));
    require::False(t,
      highestApplied != 0 && highestApplied + 1 != next,
      slice<any>::of({"attempting to apply index %d after index %d, leaving a gap"s, next, highestApplied}));

    highestApplied = pb::Entry::GetIndex(eo::at(rd.CommittedEntries, n - 1));
    co_await RawNode::Advance(rawNode, rd);
    co_await RawNode::Step(rawNode,
      New<pb::Message>(pb::Message{
        .Type = pb::MessageType::Enum(pb::MsgHeartbeat),
        .To = New<uint64_t>(uint64_t{1}),
        .From = New<uint64_t>(uint64_t{2}), // illegal, but we get away with it
        .Term = New<uint64_t>(uint64_t{1}),
        .Commit = New<uint64_t>(uint64_t{11}),
      }));
  }
}

// TestRawNodeBoundedLogGrowthWithPartition tests a scenario where a leader is
// partitioned from a quorum of nodes. It verifies that the leader's log is
// protected from unbounded growth even as new entries continue to be proposed.
// This protection is provided by the MaxUncommittedEntriesSize configuration.
auto TestRawNodeBoundedLogGrowthWithPartition(ptr<testing::T> t) -> func<> {
  static constexpr int64_t maxEntries = 16;
  auto data = eo::bytes_from_string("testdata"s);
  auto testEntry = New<pb::Entry>(pb::Entry{.Data = data});
  auto maxEntrySize = entryPayloadSize{16u} * payloadSize(testEntry);
  testing::T::Log(t, slice<any>::of({"maxEntrySize"s, maxEntrySize}));

  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto cfg = newTestConfig(1, 10, 1, s);
  cfg->MaxUncommittedEntriesSize = uint64_t(maxEntrySize);
  auto [rawNode, err] = co_await NewRawNode(cfg);
  require::NoError(t, err, nullptr);

  // Become the leader and apply empty entry.
  co_await RawNode::Campaign(rawNode);
  for (;;) {
    auto rd = co_await RawNode::Ready(rawNode);
    co_await MemoryStorage::Append(s, rd.Entries);
    co_await RawNode::Advance(rawNode, rd);
    if (eo::len(rd.CommittedEntries) > 0) {
      break;
    }
  }

  // Simulate a network partition while we make our proposals by never
  // committing anything. These proposals should not cause the leader's
  // log to grow indefinitely.
  for (auto i = int64_t{0}; i < 1024; i++) {
    co_await RawNode::Propose(rawNode, data);
  }

  // Check the size of leader's uncommitted log tail. It should not exceed the
  // MaxUncommittedEntriesSize limit.
  auto checkUncommitted = [=](entryPayloadSize exp) mutable {
    testing::T::Helper(t);
    require::Equal(t, exp, rawNode->raft->uncommittedSize, nullptr);
  };
  checkUncommitted(maxEntrySize);

  // Recover from the partition. The uncommitted tail of the Raft log should
  // disappear as entries are committed.
  auto rd = co_await RawNode::Ready(rawNode);
  require::Len(t, rd.Entries, maxEntries, nullptr);
  co_await MemoryStorage::Append(s, rd.Entries);
  co_await RawNode::Advance(rawNode, rd);

  // Entries are appended, but not applied.
  checkUncommitted(maxEntrySize);

  rd = co_await RawNode::Ready(rawNode);
  require::Empty(t, rd.Entries, nullptr);
  require::Len(t, rd.CommittedEntries, maxEntries, nullptr);
  co_await RawNode::Advance(rawNode, rd);

  checkUncommitted(entryPayloadSize{0u});
}

auto BenchmarkStatus(ptr<testing::B> b) -> func<> {
  auto setup = [=](int64_t members) mutable -> func<ptr<RawNode>> {
    auto peers = eo::make_slice<uint64_t>(members);
    for (auto i : eo::range(eo::len(peers))) {
      eo::at(peers, i) = uint64_t(i + 1);
    }
    auto _eo_call_0 = withPeers(peers);
    auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto cfg = newTestConfig(1, 3, 1, _eo_call_1);
    cfg->Logger = discardLogger;
    auto r = co_await newRaft(cfg);
    co_await raft::becomeFollower(r, 1, 1);
    co_await raft::becomeCandidate(r);
    co_await raft::becomeLeader(r);
    co_return New<RawNode>(RawNode{.raft = r});
  };

  for (auto [_eo_range_key, members] : eo::range(slice<int64_t>::of({1, 3, 5, 100}))) {
    co_await testing::B::Run(b, fmt::Sprintf("members=%d"s, members), [=](ptr<testing::B> b) mutable -> func<> {
      auto rn = co_await setup(members);

      co_await testing::B::Run(b, "Status"s, [=](ptr<testing::B> b) mutable -> func<> {
        testing::B::ReportAllocs(b);
        for (auto i = int64_t{0}; i < b->N; i++) {
          static_cast<void>(co_await RawNode::Status(rn));
        }
        co_return;
      });

      co_await testing::B::Run(b, "Status-example"s, [=](ptr<testing::B> b) mutable -> func<> {
        testing::B::ReportAllocs(b);
        for (auto i = int64_t{0}; i < b->N; i++) {
          auto s = co_await RawNode::Status(rn);
          uint64_t n{};
          for (auto [_eo_range_key, pr] : eo::range(s.Progress)) {
            n += pr.Match;
          }
          static_cast<void>(n);
        }
        co_return;
      });

      co_await testing::B::Run(b, "BasicStatus"s, [=](ptr<testing::B> b) mutable -> func<> {
        testing::B::ReportAllocs(b);
        for (auto i = int64_t{0}; i < b->N; i++) {
          static_cast<void>(RawNode::BasicStatus(rn));
        }
        co_return;
      });

      co_await testing::B::Run(b, "WithProgress"s, [=](ptr<testing::B> b) mutable -> func<> {
        testing::B::ReportAllocs(b);
        auto visit = [=](uint64_t _eo_arg_0, ProgressType _eo_arg_1, tracker::Progress _eo_arg_2) mutable {};

        for (auto i = int64_t{0}; i < b->N; i++) {
          co_await RawNode::WithProgress(rn, visit);
        }
        co_return;
      });
      co_await testing::B::Run(b, "WithProgress-example"s, [=](ptr<testing::B> b) mutable -> func<> {
        testing::B::ReportAllocs(b);
        for (auto i = int64_t{0}; i < b->N; i++) {
          uint64_t n{};
          auto visit = [=, &n](uint64_t _eo_arg_0, ProgressType _eo_arg_1, tracker::Progress pr) mutable {
            n += pr.Match;
          };
          co_await RawNode::WithProgress(rn, visit);
          static_cast<void>(n);
        }
        co_return;
      });
      co_return;
    });
  }
}

auto TestRawNodeConsumeReady(ptr<testing::T> t) -> func<> {
  // Check that readyWithoutAccept() does not call acceptReady (which resets
  // the messages) but Ready() does.
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto rn = co_await newTestRawNode(1, 3, 1, s);
  auto m1 = New<pb::Message>(pb::Message{.Context = eo::bytes_from_string("foo"s)});
  auto m2 = New<pb::Message>(pb::Message{.Context = eo::bytes_from_string("bar"s)});

  // Inject first message, make sure it's visible via readyWithoutAccept.
  rn->raft->msgs = eo::append(rn->raft->msgs, {m1});
  auto rd = co_await RawNode::readyWithoutAccept(rn);
  require::Len(t, rd.Messages, 1, nullptr);
  require::Equal(t, m1, eo::at(rd.Messages, 0), nullptr);
  require::Len(t, rn->raft->msgs, 1, nullptr);
  require::Equal(t, m1, eo::at(rn->raft->msgs, 0), nullptr);

  // Now call Ready() which should move the message into the Ready (as opposed
  // to leaving it in both places).
  rd = co_await RawNode::Ready(rn);
  require::Empty(t, rn->raft->msgs, nullptr);
  require::Len(t, rd.Messages, 1, nullptr);
  require::Equal(t, m1, eo::at(rd.Messages, 0), nullptr);

  // Add a message to raft to make sure that Advance() doesn't drop it.
  rn->raft->msgs = eo::append(rn->raft->msgs, {m2});
  co_await RawNode::Advance(rn, rd);
  require::Len(t, rn->raft->msgs, 1, nullptr);
  require::Equal(t, m2, eo::at(rn->raft->msgs, 0), nullptr);
}

auto BenchmarkRawNode(ptr<testing::B> b) -> func<> {
  struct _eo_struct_0 {
    std::string name{};
    slice<uint64_t> peers{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto cases = slice<_eo_struct_0>::of({
    _eo_struct_0{
      .name = "single-voter"s,
      .peers = slice<uint64_t>::of({1}),
    },
    _eo_struct_0{
      .name = "two-voters"s,
      .peers = slice<uint64_t>::of({1, 2}),
    },
    // You can easily add more cases here.
  });

  for (auto [_eo_range_key, tc] : eo::range(cases)) {
    co_await testing::B::Run(b, tc.name, [=](ptr<testing::B> b) mutable -> func<> {
      co_await benchmarkRawNodeImpl(b, tc.peers);
      co_return;
    });
  }
}

auto benchmarkRawNodeImpl(ptr<testing::B> b, slice<uint64_t> peers) -> func<> {
  eo_defer_scope;

  static constexpr bool debug = false;

  auto _eo_call_0 = withPeers(peers);
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto cfg = newTestConfig(1, 10, 1, s);
  if (!debug) {
    cfg->Logger = discardLogger; // avoid distorting benchmark output
  }
  auto [rn, err] = co_await NewRawNode(cfg);
  if (err != nullptr) {
    testing::B::Fatal(b, slice<any>::of({err}));
  }

  auto run = eo::make_chan<empty_struct>(1);
  try {
    auto _eo_defer_arg_0_0 = run;
    eo_defer([=]() mutable { _eo_defer_arg_0_0.close(); });

    auto numReady = New<uint64_t>();
    auto stabilize = [=]() mutable -> func<uint64_t> {
      uint64_t applied{};
      while (RawNode::HasReady(rn)) {
        (*numReady)++;
        auto rd = co_await RawNode::Ready(rn);
        if (debug) {
          auto _eo_call_1 = DescribeReady(rd, nullptr);
          testing::B::Log(b, slice<any>::of({_eo_call_1}));
        }
        if (auto n = eo::len(rd.CommittedEntries); n > 0) {
          applied = pb::Entry::GetIndex(eo::at(rd.CommittedEntries, n - 1));
        }
        co_await MemoryStorage::Append(s, rd.Entries);
        for (auto [_eo_range_key, m] : eo::range(rd.Messages)) {
          if (pb::Message::GetType(m) == pb::MsgVote) {
            auto _eo_call_2 = pb::MessageType::Enum(pb::MsgVoteResp);
            auto resp = New<pb::Message>(pb::Message{.Type = _eo_call_2, .To = m->From, .From = m->To, .Term = m->Term});
            if (debug) {
              auto _eo_call_3 = DescribeMessage(resp, nullptr);
              testing::B::Log(b, slice<any>::of({_eo_call_3}));
            }
            co_await RawNode::Step(rn, resp);
          }
          if (pb::Message::GetType(m) == pb::MsgApp) {
            auto idx = pb::Message::GetIndex(m);
            {
              auto _eo_call_4 = pb::Message::GetEntries(m);
              auto n = eo::len(_eo_call_4);
              if (n > 0) {
                auto _eo_call_5 = pb::Message::GetEntries(m);
                idx = pb::Entry::GetIndex(eo::at(_eo_call_5, n - 1));
              }
            }
            auto _eo_call_6 = pb::MessageType::Enum(pb::MsgAppResp);
            auto resp = New<pb::Message>(pb::Message{
              .Type = _eo_call_6, .To = m->From, .From = m->To, .Term = m->Term, .Index = New<uint64_t>(idx)});
            if (debug) {
              auto _eo_call_7 = DescribeMessage(resp, nullptr);
              testing::B::Log(b, slice<any>::of({_eo_call_7}));
            }
            co_await RawNode::Step(rn, resp);
          }
        }
        co_await RawNode::Advance(rn, rd);
      }
      co_return applied;
    };

    co_await RawNode::Campaign(rn);
    co_await stabilize();

    if (debug) {
      // nolint:staticcheck
      b->N = 1;
    }

    uint64_t applied{};
    for (auto i = int64_t{0}; i < b->N; i++) {
      if (auto err = co_await RawNode::Propose(rn, eo::bytes_from_string("foo"s)); err != nullptr) {
        testing::B::Fatal(b, slice<any>::of({err}));
      }
      applied = co_await stabilize();
    }
    if (applied < uint64_t(b->N)) {
      testing::B::Fatalf(b, "did not apply everything: %d < %d"s, slice<any>::of({applied, b->N}));
    }
    testing::B::ReportAllocs(b);
    testing::B::ReportMetric(b, double(s->callStats.firstIndex) / double(b->N), "firstIndex/op"s);
    testing::B::ReportMetric(b, double(s->callStats.lastIndex) / double(b->N), "lastIndex/op"s);
    testing::B::ReportMetric(b, double(s->callStats.term) / double(b->N), "term/op"s);
    testing::B::ReportMetric(b, double(*numReady) / double(b->N), "ready/op"s);
    testing::B::Logf(b, "storage access stats: %+v"s, slice<any>::of({s->callStats}));
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

} // namespace go_etcd_io_raft_v3
