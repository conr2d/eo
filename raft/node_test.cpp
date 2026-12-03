//@L node_test.go:1
#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

// readyWithTimeout selects from n.Ready() with a 1-second timeout. It
// panics on timeout, which is better than the indefinite wait that
// would occur if this channel were read without being wrapped in a
// select.
auto readyWithTimeout(Node n) -> func<Ready> {
  auto _eo_call_0 = n.Ready();
  auto _eo_call_1 = time::After(time::Second);
  switch (auto select = Select{*_eo_call_0, *_eo_call_1}; co_await select.index()) {
  case 0: {
    auto rd = select.recv<0>();
    if (auto [nn, ok] = eo::type_assert_ok<ptr<nodeTestHarness>>(n); ok) {
      n = nn->node;
    }
    if (auto [nn, ok] = eo::type_assert_ok<ptr<node>>(n); ok) {
      auto _eo_call_2 = DescribeReady(rd, nullptr);
      nn->rn->raft->logger.Infof("emitted ready: %s"s, slice<any>::of({_eo_call_2}));
    }
    co_return rd;
  }
  case 1: {
    panic("timed out waiting for ready"s);
  }
  }
}

// TestNodeStep ensures that node.Step sends msgProp to propc chan
// and other kinds of messages to recvc chan.
auto TestNodeStep(ptr<testing::T> t) -> func<> {
  for (auto [i, msgn] : eo::range(pb::MessageType_name)) {
    auto n = New<node>(node{
      .propc = eo::make_chan<msgWithResult>(1),
      .recvc = eo::make_chan<ptr<pb::Message>>(1),
    });
    auto msgt = pb::MessageType(i);
    auto _eo_call_0 = testing::T::Context(t);
    auto _eo_call_1 = pb::MessageType::Enum(msgt);
    co_await node::Step(n, _eo_call_0, New<pb::Message>(pb::Message{.Type = _eo_call_1}));
    // Proposal goes to proc chan. Others go to recvc chan.
    if (msgt == pb::MsgProp) {
      switch (auto select = Select{*n->propc}; select.try_index()) {
      case 0: {
        break;
      }
      default: {
        testing::T::Errorf(t, "%d: cannot receive %s on propc chan"s, slice<any>::of({msgt, msgn}));
        break;
      }
      }
    } else {
      if (IsLocalMsg(msgt)) {
        switch (auto select = Select{*n->recvc}; select.try_index()) {
        case 0: {
          testing::T::Errorf(t, "%d: step should ignore %s"s, slice<any>::of({msgt, msgn}));
          break;
        }
        default: {
          break;
        }
        }
      } else {
        switch (auto select = Select{*n->recvc}; select.try_index()) {
        case 0: {
          break;
        }
        default: {
          testing::T::Errorf(t, "%d: cannot receive %s on recvc chan"s, slice<any>::of({msgt, msgn}));
          break;
        }
        }
      }
    }
  }
}

// TestNodeStepUnblock should Cancel and Stop should unblock Step()
auto TestNodeStepUnblock(ptr<testing::T> t) -> func<> {
  // a node without buffer to block step
  auto n = New<node>(node{
    .propc = eo::make_chan<msgWithResult>(),
    .done = eo::make_chan<empty_struct>(),
  });

  auto ctx = New<context::Context>();
  context::CancelFunc cancel{};
  std::tie(*ctx, cancel) = context::WithCancel(testing::T::Context(t));
  auto stopFunc = [=]() mutable { n->done.close(); };

  struct _eo_struct_0 {
    fn<void()> unblock{};
    error werr{};

    auto operator==(const _eo_struct_0&) const -> bool = delete;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{stopFunc, ErrStopped},
    _eo_struct_0{cancel, context::Canceled},
  });

  for (auto [i, tt] : eo::range(tests)) {
    auto errc = eo::make_chan<error>(1);
    go([=]() mutable -> func<> {
      auto err = co_await node::Step(n, *ctx, New<pb::Message>(pb::Message{.Type = pb::MessageType::Enum(pb::MsgProp)}));
      co_await (errc << err);
      co_return;
    });
    tt.unblock();
    switch (auto select = Select{*errc, *time::After(time::Duration{1000000000})}; co_await select.index()) {
    case 0: {
      auto err = select.recv<0>();
      assert::Equal(t, tt.werr, err, slice<any>::of({"#%d"s, i}));
      // clean up side-effect
      if (ctx->Err() != nullptr) {
        *ctx = testing::T::Context(t);
      }
      switch (auto select = Select{*n->done}; select.try_index()) {
      case 0: {
        n->done = eo::make_chan<empty_struct>();
        break;
      }
      default: {
        break;
      }
      }
      break;
    }
    case 1: {
      testing::T::Fatalf(t, "#%d: failed to unblock step"s, slice<any>::of({i}));
      break;
    }
    }
  }
}

// TestNodePropose ensures that node.Propose sends the given proposal to the underlying raft.
auto TestNodePropose(ptr<testing::T> t) -> func<> {
  auto msgs = New<slice<ptr<pb::Message>>>();
  auto appendStep = [=](ptr<raft> _eo_arg_0, ptr<pb::Message> m) mutable -> error {
    auto _eo_call_0 = DescribeMessage(m, nullptr);
    testing::T::Log(t, slice<any>::of({_eo_call_0}));
    if (pb::Message::GetType(m) == pb::MsgAppResp) {
      return nullptr; // injected by (*raft).advance
    }
    *msgs = eo::append(*msgs, {m});
    return nullptr;
  };

  auto _eo_call_1 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_1}));
  auto rn = co_await newTestRawNode(1, 10, 1, s);
  auto n = New<node>(newNode(rn));
  auto r = rn->raft;
  auto _eo_go_receiver_0 = n;
  go([=]() mutable { return node::run(_eo_go_receiver_0); });
  require::NoError(t, co_await node::Campaign(n, testing::T::Context(t)), nullptr);
  for (;;) {
    auto rd = co_await *node::Ready(n);
    co_await MemoryStorage::Append(s, rd.Entries);
    // change the step function to appendStep until this raft becomes leader
    if (rd.SoftState->Lead == r->id) {
      r->step = appendStep;
      co_await node::Advance(n);
      break;
    }
    co_await node::Advance(n);
  }
  auto _eo_call_2 = testing::T::Context(t);
  co_await node::Propose(n, _eo_call_2, eo::bytes_from_string("somedata"s));
  co_await node::Stop(n);

  require::Len(t, *msgs, 1, nullptr);
  assert::Equal(t, pb::MsgProp, pb::Message::GetType(eo::at(*msgs, 0)), nullptr);
  auto _eo_call_3 = pb::Message::GetEntries(eo::at(*msgs, 0));
  auto _eo_call_4 = pb::Entry::GetData(eo::at(_eo_call_3, 0));
  assert::Equal(t, eo::bytes_from_string("somedata"s), _eo_call_4, nullptr);
}

// TestDisableProposalForwarding ensures that proposals are not forwarded to
// the leader when DisableProposalForwarding is true.
auto TestDisableProposalForwarding(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto r1 = co_await newTestRaft(1, 10, 1, _eo_call_1);
  auto _eo_call_2 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_3 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_2}));
  auto r2 = co_await newTestRaft(2, 10, 1, _eo_call_3);
  auto _eo_call_4 = withPeers(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_5 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_4}));
  auto cfg3 = newTestConfig(3, 10, 1, _eo_call_5);
  cfg3->DisableProposalForwarding = true;
  auto r3 = co_await newRaft(cfg3);
  auto _eo_list_0 = slice<stateMachine>::of({r1, r2, r3});
  auto nt = co_await newNetwork(_eo_list_0);

  // elect r1 as leader
  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  auto testEntries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("testdata"s)})});

  // send proposal to r2(follower) where DisableProposalForwarding is false
  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgProp);
  co_await raft::Step(r2,
    New<pb::Message>(pb::Message{.Type = _eo_call_7,
      .To = New<uint64_t>(uint64_t{2}),
      .From = New<uint64_t>(uint64_t{2}),
      .Entries = testEntries}));

  // verify r2(follower) does forward the proposal when DisableProposalForwarding is false
  require::Len(t, r2->msgs, 1, nullptr);

  // send proposal to r3(follower) where DisableProposalForwarding is true
  auto _eo_call_8 = pb::MessageType::Enum(pb::MsgProp);
  co_await raft::Step(r3,
    New<pb::Message>(pb::Message{.Type = _eo_call_8,
      .To = New<uint64_t>(uint64_t{3}),
      .From = New<uint64_t>(uint64_t{3}),
      .Entries = testEntries}));

  // verify r3(follower) does not forward the proposal when DisableProposalForwarding is true
  require::Empty(t, r3->msgs, nullptr);
}

// TestNodeReadIndexToOldLeader ensures that raftpb.MsgReadIndex to old leader
// gets forwarded to the new leader and 'send' method does not attach its term.
auto TestNodeReadIndexToOldLeader(ptr<testing::T> t) -> func<> {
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
  auto nt = co_await newNetwork(_eo_list_0);

  // elect r1 as leader
  auto _eo_call_6 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_6, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(nt, _eo_list_1);

  auto testEntries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = eo::bytes_from_string("testdata"s)})});

  // send readindex request to r2(follower)
  auto _eo_call_7 = pb::MessageType::Enum(pb::MsgReadIndex);
  co_await raft::Step(r2,
    New<pb::Message>(pb::Message{.Type = _eo_call_7,
      .To = New<uint64_t>(uint64_t{2}),
      .From = New<uint64_t>(uint64_t{2}),
      .Entries = testEntries}));

  // verify r2(follower) forwards this message to r1(leader) with term not set
  require::Len(t, r2->msgs, 1, nullptr);
  auto _eo_call_8 = pb::MessageType::Enum(pb::MsgReadIndex);
  auto readIndxMsg1 = New<pb::Message>(pb::Message{.Type = _eo_call_8,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{2}),
    .Entries = testEntries});
  require::Equal(t, readIndxMsg1, eo::at(r2->msgs, 0), nullptr);

  // send readindex request to r3(follower)
  auto _eo_call_9 = pb::MessageType::Enum(pb::MsgReadIndex);
  co_await raft::Step(r3,
    New<pb::Message>(pb::Message{.Type = _eo_call_9,
      .To = New<uint64_t>(uint64_t{3}),
      .From = New<uint64_t>(uint64_t{3}),
      .Entries = testEntries}));

  // verify r3(follower) forwards this message to r1(leader) with term not set as well.
  require::Len(t, r3->msgs, 1, nullptr);
  auto _eo_call_10 = pb::MessageType::Enum(pb::MsgReadIndex);
  auto readIndxMsg2 = New<pb::Message>(pb::Message{.Type = _eo_call_10,
    .To = New<uint64_t>(uint64_t{1}),
    .From = New<uint64_t>(uint64_t{3}),
    .Entries = testEntries});
  require::Equal(t, readIndxMsg2, eo::at(r3->msgs, 0), nullptr);

  // now elect r3 as leader
  auto _eo_call_11 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_11, .To = New<uint64_t>(uint64_t{3}), .From = New<uint64_t>(uint64_t{3})})});
  co_await network::send(nt, _eo_list_2);

  // let r1 steps the two messages previously we got from r2, r3
  co_await raft::Step(r1, readIndxMsg1);
  co_await raft::Step(r1, readIndxMsg2);

  // verify r1(follower) forwards these messages again to r3(new leader)
  require::Len(t, r1->msgs, 2, nullptr);
  auto _eo_call_12 = pb::MessageType::Enum(pb::MsgReadIndex);
  auto readIndxMsg3 = New<pb::Message>(pb::Message{.Type = _eo_call_12,
    .To = New<uint64_t>(uint64_t{3}),
    .From = New<uint64_t>(uint64_t{2}),
    .Entries = testEntries});
  require::Equal(t, readIndxMsg3, eo::at(r1->msgs, 0), nullptr);
  auto _eo_call_13 = pb::MessageType::Enum(pb::MsgReadIndex);
  readIndxMsg3 = New<pb::Message>(pb::Message{.Type = _eo_call_13,
    .To = New<uint64_t>(uint64_t{3}),
    .From = New<uint64_t>(uint64_t{3}),
    .Entries = testEntries});
  require::Equal(t, readIndxMsg3, eo::at(r1->msgs, 1), nullptr);
}

// TestNodeProposeConfig ensures that node.ProposeConfChange sends the given configuration proposal
// to the underlying raft.
auto TestNodeProposeConfig(ptr<testing::T> t) -> func<> {
  auto msgs = New<slice<ptr<pb::Message>>>();
  auto appendStep = [=](ptr<raft> _eo_arg_0, ptr<pb::Message> m) mutable -> error {
    if (pb::Message::GetType(m) == pb::MsgAppResp) {
      return nullptr; // injected by (*raft).advance
    }
    *msgs = eo::append(*msgs, {m});
    return nullptr;
  };

  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto rn = co_await newTestRawNode(1, 10, 1, s);
  auto n = New<node>(newNode(rn));
  auto r = rn->raft;
  auto _eo_go_receiver_0 = n;
  go([=]() mutable { return node::run(_eo_go_receiver_0); });
  co_await node::Campaign(n, testing::T::Context(t));
  for (;;) {
    auto rd = co_await *node::Ready(n);
    co_await MemoryStorage::Append(s, rd.Entries);
    // change the step function to appendStep until this raft becomes leader
    if (rd.SoftState->Lead == r->id) {
      r->step = appendStep;
      co_await node::Advance(n);
      break;
    }
    co_await node::Advance(n);
  }
  auto cc = New<pb::ConfChange>(
    pb::ConfChange{.Type = pb::ConfChangeType::Enum(pb::ConfChangeAddNode), .NodeId = New<uint64_t>(uint64_t{1})});
  auto [ccdata, err] = proto::Marshal(cc);
  require::NoError(t, err, nullptr);
  co_await node::ProposeConfChange(n, testing::T::Context(t), cc);
  co_await node::Stop(n);

  require::Len(t, *msgs, 1, nullptr);
  assert::Equal(t, pb::MsgProp, pb::Message::GetType(eo::at(*msgs, 0)), nullptr);
  auto _eo_call_1 = pb::Message::GetEntries(eo::at(*msgs, 0));
  auto _eo_call_2 = pb::Entry::GetData(eo::at(_eo_call_1, 0));
  assert::Equal(t, ccdata, _eo_call_2, nullptr);
}

// TestNodeProposeAddDuplicateNode ensures that two proposes to add the same node should
// not affect the later propose to add new node.
auto TestNodeProposeAddDuplicateNode(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto cfg = newTestConfig(1, 10, 1, s);
  auto [ctx, cancel, n] = co_await newNodeTestHarness(testing::T::Context(t), t, cfg, nullptr);
  try {
    auto _eo_defer_fn_0 = cancel;
    eo_defer([=]() mutable { _eo_defer_fn_0(); });
    co_await node::Campaign(n->node, ctx);
    auto allCommittedEntries = New<slice<ptr<pb::Entry>>>(eo::make_slice<ptr<pb::Entry>>(0));
    auto ticker = time::NewTicker(time::Duration{100000000});
    auto _eo_defer_receiver_1 = ticker;
    eo_defer([=]() mutable { time::Ticker::Stop(_eo_defer_receiver_1); });
    auto goroutineStopped = eo::make_chan<empty_struct>();
    auto applyConfChan = eo::make_chan<empty_struct>();

    auto rd = co_await readyWithTimeout(n);
    co_await MemoryStorage::Append(s, rd.Entries);
    co_await node::Advance(n->node);

    go([=]() mutable -> func<> {
      eo_defer_scope;
      try {
        auto _eo_defer_arg_2_0 = goroutineStopped;
        eo_defer([=]() mutable { _eo_defer_arg_2_0.close(); });
        for (;;) {
          auto _eo_call_1 = ctx.Done();
          auto _eo_call_2 = node::Ready(n->node);
          switch (auto select = Select{*_eo_call_1, *ticker->C, *_eo_call_2}; co_await select.index()) {
          case 0: {
            eo_defer_run;
            co_return;
          }
          case 1: {
            node::Tick(n->node);
            break;
          }
          case 2: {
            auto rd = select.recv<2>();
            auto _eo_call_3 = DescribeReady(rd, nullptr);
            testing::T::Log(t, slice<any>::of({_eo_call_3}));
            co_await MemoryStorage::Append(s, rd.Entries);
            auto applied = false;
            for (auto [_eo_range_key, e] : eo::range(rd.CommittedEntries)) {
              *allCommittedEntries = eo::append(*allCommittedEntries, {e});
              if (auto _eo_switch = pb::Entry::GetType(e); _eo_switch == pb::EntryNormal) {
              } else if (_eo_switch == pb::EntryConfChange) {
                auto cc = New<pb::ConfChange>(pb::ConfChange{});
                proto::Unmarshal(pb::Entry::GetData(e), cc);
                co_await node::ApplyConfChange(n->node, cc);
                applied = true;
              }
            }
            co_await node::Advance(n->node);
            if (applied) {
              co_await (applyConfChan << empty_struct{});
            }
            break;
          }
          }
        }
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
      co_return;
    });

    auto cc1 = New<pb::ConfChange>(
      pb::ConfChange{.Type = pb::ConfChangeType::Enum(pb::ConfChangeAddNode), .NodeId = New<uint64_t>(uint64_t{1})});
    auto ccdata1 = std::get<0>(proto::Marshal(cc1));
    co_await node::ProposeConfChange(n->node, ctx, cc1);
    co_await *applyConfChan;

    // try add the same node again
    co_await node::ProposeConfChange(n->node, ctx, cc1);
    co_await *applyConfChan;

    // the new node join should be ok
    auto cc2 = New<pb::ConfChange>(
      pb::ConfChange{.Type = pb::ConfChangeType::Enum(pb::ConfChangeAddNode), .NodeId = New<uint64_t>(uint64_t{2})});
    auto ccdata2 = std::get<0>(proto::Marshal(cc2));
    co_await node::ProposeConfChange(n->node, ctx, cc2);
    co_await *applyConfChan;

    cancel();
    co_await *goroutineStopped;

    assert::Len(t, *allCommittedEntries, 4, nullptr);
    assert::Equal(t, ccdata1, pb::Entry::GetData(eo::at(*allCommittedEntries, 1)), nullptr);
    assert::Equal(t, ccdata2, pb::Entry::GetData(eo::at(*allCommittedEntries, 3)), nullptr);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

// TestBlockProposal ensures that node will block proposal when it does not
// know who is the current leader; node will accept proposal when it knows
// who is the current leader.
auto TestBlockProposal(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto rn = co_await newTestRawNode(1, 10, 1, s);
  auto n = New<node>(newNode(rn));
  auto _eo_go_receiver_0 = n;
  go([=]() mutable { return node::run(_eo_go_receiver_0); });
  try {
    auto _eo_defer_receiver_0 = n;
    eo_defer_co([=]() mutable { return node::Stop(_eo_defer_receiver_0); });

    auto errc = eo::make_chan<error>(1);
    go([=]() mutable -> func<> {
      auto _eo_call_1 = testing::T::Context(t);
      auto _eo_call_2 = co_await node::Propose(n, _eo_call_1, eo::bytes_from_string("somedata"s));
      co_await (errc << _eo_call_2);
      co_return;
    });

    co_await time::Sleep(time::Duration{10000000});

    switch (auto select = Select{*errc}; select.try_index()) {
    case 0: {
      auto err = select.recv<0>();
      testing::T::Errorf(t, "err = %v, want blocking"s, slice<any>::of({err}));
      break;
    }
    default: {
      break;
    }
    }

    co_await node::Campaign(n, testing::T::Context(t));
    auto rd = co_await *node::Ready(n);
    co_await MemoryStorage::Append(s, rd.Entries);
    co_await node::Advance(n);
    switch (auto select = Select{*errc, *time::After(time::Duration{10000000000})}; co_await select.index()) {
    case 0: {
      auto err = select.recv<0>();
      assert::NoError(t, err, nullptr);
      break;
    }
    case 1: {
      testing::T::Errorf(t, "blocking proposal, want unblocking"s, nullptr);
      break;
    }
    }
    co_await eo_defer_run_co;
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
  co_return;
}

// Not built: it calls the String method of raftpb.Message, which the protobuf shim
// does not have.
#if 0
auto TestNodeProposeWaitDropped(ptr<testing::T> t) -> func<> {
  auto msgs = New<slice<ptr<pb::Message>>>();
  auto droppingMsg = eo::bytes_from_string("test_dropping"s);
  auto dropStep = [=](ptr<raft> _eo_arg_0, ptr<pb::Message> m) mutable -> error {
    auto _eo_call_0 = pb::Message::GetType(m) == pb::MsgProp;
    if (_eo_call_0) {
      auto _eo_call_1 = pb::Message::String(m);
      _eo_call_0 = strings::Contains(_eo_call_1, eo::string_from_bytes(droppingMsg));
    }
    if (_eo_call_0) {
      auto _eo_call_2 = pb::Message::String(m);
      testing::T::Logf(t, "dropping message: %v"s, slice<any>::of({_eo_call_2}));
      return ErrProposalDropped;
    }
    if (pb::Message::GetType(m) == pb::MsgAppResp) {
      // This is produced by raft internally, see (*raft).advance.
      return nullptr;
    }
    *msgs = eo::append(*msgs, {m});
    return nullptr;
  };

  auto _eo_call_3 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_3}));
  auto rn = co_await newTestRawNode(1, 10, 1, s);
  auto n = New<node>(newNode(rn));
  auto r = rn->raft;
  auto _eo_go_receiver_0 = n;
  go([=]() mutable { return node::run(_eo_go_receiver_0); });
  co_await node::Campaign(n, testing::T::Context(t));
  for (;;) {
    auto rd = co_await *node::Ready(n);
    co_await MemoryStorage::Append(s, rd.Entries);
    // change the step function to dropStep until this raft becomes leader
    if (rd.SoftState->Lead == r->id) {
      r->step = dropStep;
      co_await node::Advance(n);
      break;
    }
    co_await node::Advance(n);
  }
  auto proposalTimeout = time::Duration{100000000};
  auto [ctx, cancel] = context::WithTimeout(testing::T::Context(t), proposalTimeout);
  // propose with cancel should be cancelled earyly if dropped
  assert::Equal(t, ErrProposalDropped, co_await node::Propose(n, ctx, droppingMsg), nullptr);
  cancel();

  co_await node::Stop(n);
  require::Empty(t, *msgs, nullptr);
}
#endif

// TestNodeTick ensures that node.Tick() will increase the
// elapsed of the underlying raft state machine.
auto TestNodeTick(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto rn = co_await newTestRawNode(1, 10, 1, s);
  auto n = New<node>(newNode(rn));
  auto r = rn->raft;
  auto _eo_go_receiver_0 = n;
  go([=]() mutable { return node::run(_eo_go_receiver_0); });
  auto elapsed = r->electionElapsed;
  node::Tick(n);

  while (eo::len(n->tickc) != 0) {
    co_await time::Sleep(time::Duration{100000000});
  }

  co_await node::Stop(n);
  assert::Equal(t, elapsed + 1, r->electionElapsed, nullptr);
}

// TestNodeStop ensures that node.Stop() blocks until the node has stopped
// processing, and that it is idempotent
auto TestNodeStop(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto _eo_call_1 = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto rn = co_await newTestRawNode(1, 10, 1, _eo_call_1);
  auto n = New<node>(newNode(rn));
  auto donec = eo::make_chan<empty_struct>();

  go([=]() mutable -> func<> {
    co_await node::run(n);
    donec.close();
    co_return;
  });

  auto status = co_await node::Status(n);
  co_await node::Stop(n);

  switch (auto select = Select{*donec, *time::After(time::Second)}; co_await select.index()) {
  case 0: {
    break;
  }
  case 1: {
    testing::T::Fatalf(t, "timed out waiting for node to stop!"s, nullptr);
    break;
  }
  }

  auto emptyStatus = Status{};
  assert::NotEqual(t, emptyStatus, status, nullptr);

  // Further status should return be empty, the node is stopped.
  assert::Equal(t, emptyStatus, co_await node::Status(n), nullptr);

  // Subsequent Stops should have no effect.
  co_await node::Stop(n);
}

// TestNodeStart ensures that a node can be started correctly. The node should
// start with correct configuration change entries, and can accept and commit
// proposals.
auto TestNodeStart(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  auto cc = New<pb::ConfChange>(
    pb::ConfChange{.Type = pb::ConfChangeType::Enum(pb::ConfChangeAddNode), .NodeId = New<uint64_t>(uint64_t{1})});
  auto [ccdata, err] = proto::Marshal(cc);
  require::NoError(t, err, nullptr);
  auto _eo_call_0 = pb::EntryType::Enum(pb::EntryConfChange);
  auto _eo_call_1 = pb::EntryType::Enum(pb::EntryConfChange);
  auto wants = slice<Ready>::of({
    Ready{
      .HardState = New<pb::HardState>(pb::HardState{
        .Term = New<uint64_t>(uint64_t{1}), .Vote = New<uint64_t>(uint64_t{0}), .Commit = New<uint64_t>(uint64_t{1})}),
      .Entries = slice<ptr<pb::Entry>>::of({
        New<pb::Entry>(pb::Entry{
          .Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{1}), .Type = _eo_call_0, .Data = ccdata}),
      }),
      .CommittedEntries = slice<ptr<pb::Entry>>::of({
        New<pb::Entry>(pb::Entry{
          .Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{1}), .Type = _eo_call_1, .Data = ccdata}),
      }),
      .MustSync = true,
    },
    Ready{
      .HardState = New<pb::HardState>(pb::HardState{
        .Term = New<uint64_t>(uint64_t{2}), .Vote = New<uint64_t>(uint64_t{1}), .Commit = New<uint64_t>(uint64_t{2})}),
      .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{2}),
        .Index = New<uint64_t>(uint64_t{3}),
        .Data = eo::bytes_from_string("foo"s)})}),
      .CommittedEntries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(
        pb::Entry{.Term = New<uint64_t>(uint64_t{2}), .Index = New<uint64_t>(uint64_t{2}), .Data = nullptr})}),
      .MustSync = true,
    },
    Ready{
      .HardState = New<pb::HardState>(pb::HardState{
        .Term = New<uint64_t>(uint64_t{2}), .Vote = New<uint64_t>(uint64_t{1}), .Commit = New<uint64_t>(uint64_t{3})}),
      .Entries = nullptr,
      .CommittedEntries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{2}),
        .Index = New<uint64_t>(uint64_t{3}),
        .Data = eo::bytes_from_string("foo"s)})}),
      .MustSync = false,
    },
  });
  auto storage = NewMemoryStorage();
  auto c = New<Config>(Config{
    .ID = 1,
    .ElectionTick = 10,
    .HeartbeatTick = 1,
    .Storage = storage,
    .MaxSizePerMsg = uint64_t{18446744073709551615u},
    .MaxInflightMsgs = 256,
  });
  auto _eo_list_0 = slice<Peer>::of({Peer{.ID = 1}});
  co_await StartNode(c, _eo_list_0);
  auto _eo_call_2 = testing::T::Context(t);
  auto _eo_list_1 = slice<Peer>::of({Peer{.ID = 1}});
  auto [ctx, cancel, n] = co_await newNodeTestHarness(_eo_call_2, t, c, _eo_list_1);
  try {
    auto _eo_defer_fn_0 = cancel;
    eo_defer([=]() mutable { _eo_defer_fn_0(); });

    {
      auto rd = co_await *node::Ready(n->node);
      requireEqualReady(t, eo::at(wants, 0), rd);
      co_await MemoryStorage::Append(storage, rd.Entries);
      co_await node::Advance(n->node);
    }

    require::NoError(t, co_await node::Campaign(n->node, ctx), nullptr);

    {
      // Persist vote.
      auto rd = co_await *node::Ready(n->node);
      co_await MemoryStorage::Append(storage, rd.Entries);
      co_await node::Advance(n->node);
      // Append empty entry.
      rd = co_await *node::Ready(n->node);
      co_await MemoryStorage::Append(storage, rd.Entries);
      co_await node::Advance(n->node);
    }

    co_await node::Propose(n->node, ctx, eo::bytes_from_string("foo"s));
    {
      auto rd = co_await *node::Ready(n->node);
      requireEqualReady(t, eo::at(wants, 1), rd);
      co_await MemoryStorage::Append(storage, rd.Entries);
      co_await node::Advance(n->node);
    }

    {
      auto rd = co_await *node::Ready(n->node);
      requireEqualReady(t, eo::at(wants, 2), rd);
      co_await MemoryStorage::Append(storage, rd.Entries);
      co_await node::Advance(n->node);
    }

    auto _eo_call_3 = node::Ready(n->node);
    auto _eo_call_4 = time::After(time::Millisecond);
    switch (auto select = Select{*_eo_call_3, *_eo_call_4}; co_await select.index()) {
    case 0: {
      auto rd = select.recv<0>();
      testing::T::Errorf(t, "unexpected Ready: %+v"s, slice<any>::of({rd}));
      break;
    }
    case 1: {
      break;
    }
    }
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

auto TestNodeRestart(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  auto entries = slice<ptr<pb::Entry>>::of({
    New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{1})}),
    New<pb::Entry>(pb::Entry{
      .Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{2}), .Data = eo::bytes_from_string("foo"s)}),
  });
  auto st =
    New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(uint64_t{1}), .Commit = New<uint64_t>(uint64_t{1})});

  auto _eo_call_0 = pb::HardState::GetCommit(st);
  auto want = Ready{
    // No HardState is emitted because there was no change.
    .HardState = nullptr,
    // commit up to index commit index in st
    .CommittedEntries = eo::subslice(entries, 0, _eo_call_0),
    // MustSync is false because no HardState or new entries are provided.
    .MustSync = false,
  };

  auto storage = NewMemoryStorage();
  co_await MemoryStorage::SetHardState(storage, st);
  co_await MemoryStorage::Append(storage, entries);
  auto c = New<Config>(Config{
    .ID = 1,
    .ElectionTick = 10,
    .HeartbeatTick = 1,
    .Storage = storage,
    .MaxSizePerMsg = uint64_t{18446744073709551615u},
    .MaxInflightMsgs = 256,
  });
  auto n = co_await RestartNode(c);
  try {
    auto _eo_defer_receiver_0 = n;
    eo_defer_co([=]() mutable { return _eo_defer_receiver_0.Stop(); });
    assert::Equal(t, want, co_await *n.Ready(), nullptr);
    co_await n.Advance();

    auto _eo_call_1 = n.Ready();
    auto _eo_call_2 = time::After(time::Millisecond);
    switch (auto select = Select{*_eo_call_1, *_eo_call_2}; co_await select.index()) {
    case 0: {
      auto rd = select.recv<0>();
      testing::T::Errorf(t, "unexpected Ready: %+v"s, slice<any>::of({rd}));
      break;
    }
    case 1: {
      break;
    }
    }
    co_await eo_defer_run_co;
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
  co_return;
}

auto TestNodeRestartFromSnapshot(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  auto snap = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
      .ConfState = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2})}),
      .Index = New<uint64_t>(uint64_t{2}),
      .Term = New<uint64_t>(uint64_t{1}),
    }),
  });
  auto entries = slice<ptr<pb::Entry>>::of({
    New<pb::Entry>(pb::Entry{
      .Term = New<uint64_t>(uint64_t{1}), .Index = New<uint64_t>(uint64_t{3}), .Data = eo::bytes_from_string("foo"s)}),
  });
  auto st =
    New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(uint64_t{1}), .Commit = New<uint64_t>(uint64_t{3})});

  auto want = Ready{
    // No HardState is emitted because nothing changed relative to what is
    // already persisted.
    .HardState = nullptr,
    // commit up to index commit index in st
    .CommittedEntries = entries,
    // MustSync is only true when there is a new HardState or new entries;
    // neither is the case here.
    .MustSync = false,
  };

  auto s = NewMemoryStorage();
  co_await MemoryStorage::SetHardState(s, st);
  co_await MemoryStorage::ApplySnapshot(s, snap);
  co_await MemoryStorage::Append(s, entries);
  auto c = New<Config>(Config{
    .ID = 1,
    .ElectionTick = 10,
    .HeartbeatTick = 1,
    .Storage = s,
    .MaxSizePerMsg = uint64_t{18446744073709551615u},
    .MaxInflightMsgs = 256,
  });
  auto n = co_await RestartNode(c);
  try {
    auto _eo_defer_receiver_0 = n;
    eo_defer_co([=]() mutable { return _eo_defer_receiver_0.Stop(); });
    if (assert::Equal(t, want, co_await *n.Ready(), nullptr)) {
      co_await n.Advance();
    }

    auto _eo_call_0 = n.Ready();
    auto _eo_call_1 = time::After(time::Millisecond);
    switch (auto select = Select{*_eo_call_0, *_eo_call_1}; co_await select.index()) {
    case 0: {
      auto rd = select.recv<0>();
      testing::T::Errorf(t, "unexpected Ready: %+v"s, slice<any>::of({rd}));
      break;
    }
    case 1: {
      break;
    }
    }
    co_await eo_defer_run_co;
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
  co_return;
}

auto TestNodeAdvance(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto storage = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto c = New<Config>(Config{
    .ID = 1,
    .ElectionTick = 10,
    .HeartbeatTick = 1,
    .Storage = storage,
    .MaxSizePerMsg = uint64_t{18446744073709551615u},
    .MaxInflightMsgs = 256,
  });
  auto [ctx, cancel, n] = co_await newNodeTestHarness(testing::T::Context(t), t, c, nullptr);
  try {
    auto _eo_defer_fn_0 = cancel;
    eo_defer([=]() mutable { _eo_defer_fn_0(); });

    co_await node::Campaign(n->node, ctx);
    // Persist vote.
    auto rd = co_await readyWithTimeout(n);
    co_await MemoryStorage::Append(storage, rd.Entries);
    co_await node::Advance(n->node);
    // Append empty entry.
    rd = co_await readyWithTimeout(n);
    co_await MemoryStorage::Append(storage, rd.Entries);
    co_await node::Advance(n->node);

    co_await node::Propose(n->node, ctx, eo::bytes_from_string("foo"s));
    rd = co_await readyWithTimeout(n);
    co_await MemoryStorage::Append(storage, rd.Entries);
    co_await node::Advance(n->node);
    auto _eo_call_1 = node::Ready(n->node);
    auto _eo_call_2 = time::After(time::Duration{100000000});
    switch (auto select = Select{*_eo_call_1, *_eo_call_2}; co_await select.index()) {
    case 0: {
      break;
    }
    case 1: {
      testing::T::Errorf(t, "expect Ready after Advance, but there is no Ready available"s, nullptr);
      break;
    }
    }
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

auto TestSoftStateEqual(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    ptr<SoftState> st{};
    bool we{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{New<SoftState>(SoftState{}), true},
    _eo_struct_0{New<SoftState>(SoftState{.Lead = 1}), false},
    _eo_struct_0{New<SoftState>(SoftState{.RaftState = StateLeader}), false},
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = SoftState::equal(tt.st, New<SoftState>(SoftState{}));
    assert::Equal(t, tt.we, _eo_call_0, slice<any>::of({"#%d"s, i}));
  }
  co_return;
}

auto TestIsHardStateEqual(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    ptr<pb::HardState> ht{};
    bool we{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{nullptr, true},
    _eo_struct_0{New<pb::HardState>(pb::HardState{.Vote = New<uint64_t>(uint64_t{1})}), false},
    _eo_struct_0{New<pb::HardState>(pb::HardState{.Commit = New<uint64_t>(uint64_t{1})}), false},
    _eo_struct_0{New<pb::HardState>(pb::HardState{.Term = New<uint64_t>(uint64_t{1})}), false},
  });

  for (auto [i, tt] : eo::range(tests)) {
    auto _eo_call_0 = isHardStateEqual(tt.ht, nullptr);
    assert::Equal(t, tt.we, _eo_call_0, slice<any>::of({"#%d"s, i}));
  }
  co_return;
}

// Not built: it calls the String method of raftpb.ConfState, which the protobuf shim
// does not have.
#if 0
auto TestNodeProposeAddLearnerNode(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  auto ticker = time::NewTicker(time::Duration{100000000});
  try {
    auto _eo_defer_receiver_0 = ticker;
    eo_defer([=]() mutable { time::Ticker::Stop(_eo_defer_receiver_0); });
    auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
    auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto rn = co_await newTestRawNode(1, 10, 1, s);
    auto n = New<node>(newNode(rn));
    auto _eo_go_receiver_0 = n;
    go([=]() mutable { return node::run(_eo_go_receiver_0); });
    co_await node::Campaign(n, testing::T::Context(t));
    auto stop = eo::make_chan<empty_struct>();
    auto done = eo::make_chan<empty_struct>();
    auto applyConfChan = eo::make_chan<empty_struct>();
    go([=]() mutable -> func<> {
      eo_defer_scope;
      try {
        auto _eo_defer_arg_1_0 = done;
        eo_defer([=]() mutable { _eo_defer_arg_1_0.close(); });
        for (;;) {
          switch (auto select = Select{*stop, *ticker->C, *node::Ready(n)}; co_await select.index()) {
          case 0: {
            eo_defer_run;
            co_return;
          }
          case 1: {
            node::Tick(n);
            break;
          }
          case 2: {
            auto rd = select.recv<2>();
            co_await MemoryStorage::Append(s, rd.Entries);
            testing::T::Logf(t, "raft: %v"s, slice<any>::of({rd.Entries}));
            for (auto [_eo_range_key, ent] : eo::range(rd.Entries)) {
              if (pb::Entry::GetType(ent) != pb::EntryConfChange) {
                continue;
              }
              auto cc = New<pb::ConfChange>(pb::ConfChange{});
              proto::Unmarshal(pb::Entry::GetData(ent), cc);
              auto state = co_await node::ApplyConfChange(n, cc);
              auto _eo_call_1 = eo::len(state->Learners) > 0;
              if (_eo_call_1) {
                auto _eo_call_2 = pb::ConfChange::GetNodeId(cc);
                _eo_call_1 = eo::at(state->Learners, 0) == _eo_call_2;
              }
              auto _eo_call_3 = _eo_call_1;
              if (_eo_call_3) {
                _eo_call_3 = pb::ConfChange::GetNodeId(cc) == 2;
              }
              auto _eo_call_4 = pb::ConfState::String(state);
              assert::True(t,
                _eo_call_3,
                slice<any>::of({"apply conf change should return new added learner: %v"s, _eo_call_4}));
              auto _eo_call_5 = pb::ConfState::String(state);
              assert::Len(t,
                state->Voters,
                1,
                slice<any>::of({"add learner should not change the nodes: %v"s, _eo_call_5}));

              auto _eo_call_6 = pb::ConfState::String(state);
              testing::T::Logf(t, "apply raft conf %v changed to: %v"s, slice<any>::of({cc, _eo_call_6}));
              co_await (applyConfChan << empty_struct{});
            }
            co_await node::Advance(n);
            break;
          }
          }
        }
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
      co_return;
    });
    auto cc = New<pb::ConfChange>(pb::ConfChange{
      .Type = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode), .NodeId = New<uint64_t>(uint64_t{2})});
    co_await node::ProposeConfChange(n, testing::T::Context(t), cc);
    co_await *applyConfChan;
    stop.close();
    co_await *done;
    co_await node::Stop(n);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}
#endif

auto TestAppendPagination(ptr<testing::T> t) -> func<> {
  static constexpr int64_t maxSizePerMsg = 2048;
  auto _eo_list_0 = slice<stateMachine>::of({nullptr, nullptr, nullptr});
  auto n = co_await newNetworkWithConfig([=](ptr<Config> c) mutable { c->MaxSizePerMsg = uint64_t{2048}; }, _eo_list_0);

  auto seenFullMessage = New<bool>(false);
  // Inspect all messages to see that we never exceed the limit, but
  // we do see messages of larger than half the limit.
  n->msgHook = [=](ptr<pb::Message> m) mutable -> bool {
    if (pb::Message::GetType(m) == pb::MsgApp) {
      auto size = int64_t{0};
      for (auto [_eo_range_key, e] : eo::range(pb::Message::GetEntries(m))) {
        size += eo::len(pb::Entry::GetData(e));
      }
      assert::LessOrEqual(t, size, maxSizePerMsg, slice<any>::of({"sent MsgApp that is too large"s}));
      if (size > int64_t{1024}) {
        *seenFullMessage = true;
      }
    }
    return true;
  };

  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgHup);
  auto _eo_list_1 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(n, _eo_list_1);

  // Partition the network while we make our proposals. This forces
  // the entries to be batched into larger messages.
  network::isolate(n, 1);
  auto _eo_call_1 = strings::Repeat("a"s, 1000);
  auto blob = eo::bytes_from_string(_eo_call_1);
  for (auto i = int64_t{0}; i < 5; i++) {
    auto _eo_call_2 = pb::MessageType::Enum(pb::MsgProp);
    auto _eo_list_2 = slice<ptr<pb::Message>>::of({New<pb::Message>(pb::Message{.Type = _eo_call_2,
      .To = New<uint64_t>(uint64_t{1}),
      .From = New<uint64_t>(uint64_t{1}),
      .Entries = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = blob})})})});
    co_await network::send(n, _eo_list_2);
  }
  network::recover(n);

  // After the partition recovers, tick the clock to wake everything
  // back up and send the messages.
  auto _eo_call_3 = pb::MessageType::Enum(pb::MsgBeat);
  auto _eo_list_3 = slice<ptr<pb::Message>>::of({New<pb::Message>(
    pb::Message{.Type = _eo_call_3, .To = New<uint64_t>(uint64_t{1}), .From = New<uint64_t>(uint64_t{1})})});
  co_await network::send(n, _eo_list_3);
  assert::True(t,
    *seenFullMessage,
    slice<any>::of({"didn't see any messages more than half the max size; something is wrong with this test"s}));
}

auto TestCommitPagination(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto cfg = newTestConfig(1, 10, 1, s);
  cfg->MaxCommittedSizePerReady = 2048;
  auto [ctx, cancel, n] = co_await newNodeTestHarness(testing::T::Context(t), t, cfg, nullptr);
  try {
    auto _eo_defer_fn_0 = cancel;
    eo_defer([=]() mutable { _eo_defer_fn_0(); });
    co_await node::Campaign(n->node, ctx);

    // Persist vote.
    auto rd = co_await readyWithTimeout(n);
    co_await MemoryStorage::Append(s, rd.Entries);
    co_await node::Advance(n->node);
    // Append empty entry.
    rd = co_await readyWithTimeout(n);
    co_await MemoryStorage::Append(s, rd.Entries);
    co_await node::Advance(n->node);
    // Apply empty entry.
    rd = co_await readyWithTimeout(n);
    require::Len(t, rd.CommittedEntries, 1, nullptr);

    co_await MemoryStorage::Append(s, rd.Entries);
    co_await node::Advance(n->node);

    auto _eo_call_1 = strings::Repeat("a"s, 1000);
    auto blob = eo::bytes_from_string(_eo_call_1);
    for (auto i = int64_t{0}; i < 3; i++) {
      auto _eo_call_2 = co_await node::Propose(n->node, ctx, blob);
      require::NoError(t, _eo_call_2, slice<any>::of({"#%d"s, i}));
    }

    // First the three proposals have to be appended.
    rd = co_await readyWithTimeout(n);
    require::Len(t, rd.Entries, 3, nullptr);

    co_await MemoryStorage::Append(s, rd.Entries);
    co_await node::Advance(n->node);

    // The 3 proposals will commit in two batches.
    rd = co_await readyWithTimeout(n);
    require::Len(t, rd.CommittedEntries, 2, nullptr);

    co_await MemoryStorage::Append(s, rd.Entries);
    co_await node::Advance(n->node);
    rd = co_await readyWithTimeout(n);
    require::Len(t, rd.CommittedEntries, 1, nullptr);

    co_await MemoryStorage::Append(s, rd.Entries);
    co_await node::Advance(n->node);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

auto TestCommitPaginationWithAsyncStorageWrites(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
  auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
  auto cfg = newTestConfig(1, 10, 1, s);
  cfg->MaxCommittedSizePerReady = 2048;
  cfg->AsyncStorageWrites = true;
  auto [ctx, cancel, n] = co_await newNodeTestHarness(testing::T::Context(t), t, cfg, nullptr);
  try {
    auto _eo_defer_fn_0 = cancel;
    eo_defer([=]() mutable { _eo_defer_fn_0(); });
    co_await node::Campaign(n->node, ctx);

    // Persist vote.
    auto rd = co_await readyWithTimeout(n);
    require::Len(t, rd.Messages, 1, nullptr);
    auto m = eo::at(rd.Messages, 0);
    require::Equal(t, pb::MsgStorageAppend, pb::Message::GetType(m), nullptr);
    require::NoError(t, co_await MemoryStorage::Append(s, pb::Message::GetEntries(m)), nullptr);
    for (auto [_eo_range_key, resp] : eo::range(pb::Message::GetResponses(m))) {
      require::NoError(t, co_await node::Step(n->node, ctx, resp), nullptr);
    }
    // Append empty entry.
    rd = co_await readyWithTimeout(n);
    require::Len(t, rd.Messages, 1, nullptr);
    m = eo::at(rd.Messages, 0);
    require::Equal(t, pb::MsgStorageAppend, pb::Message::GetType(m), nullptr);
    require::NoError(t, co_await MemoryStorage::Append(s, pb::Message::GetEntries(m)), nullptr);
    for (auto [_eo_range_key, resp] : eo::range(pb::Message::GetResponses(m))) {
      require::NoError(t, co_await node::Step(n->node, ctx, resp), nullptr);
    }
    // Apply empty entry.
    rd = co_await readyWithTimeout(n);
    require::Len(t, rd.Messages, 2, nullptr);
    for (auto [_eo_range_key, m] : eo::range(rd.Messages)) {
      if (auto _eo_switch = pb::Message::GetType(m); _eo_switch == pb::MsgStorageAppend) {
        require::NoError(t, co_await MemoryStorage::Append(s, pb::Message::GetEntries(m)), nullptr);
        for (auto [_eo_range_key, resp] : eo::range(pb::Message::GetResponses(m))) {
          require::NoError(t, co_await node::Step(n->node, ctx, resp), nullptr);
        }
      } else if (_eo_switch == pb::MsgStorageApply) {
        require::Len(t, pb::Message::GetEntries(m), 1, nullptr);
        require::Len(t, pb::Message::GetResponses(m), 1, nullptr);
        auto _eo_call_1 = pb::Message::GetResponses(m);
        auto _eo_call_2 = co_await node::Step(n->node, ctx, eo::at(_eo_call_1, 0));
        require::NoError(t, _eo_call_2, nullptr);
      } else {
        testing::T::Fatalf(t, "unexpected: %v"s, slice<any>::of({m}));
      }
    }

    // Propose first entry.
    auto _eo_call_3 = strings::Repeat("a"s, 1024);
    auto blob = eo::bytes_from_string(_eo_call_3);
    require::NoError(t, co_await node::Propose(n->node, ctx, blob), nullptr);

    // Append first entry.
    rd = co_await readyWithTimeout(n);
    require::Len(t, rd.Messages, 1, nullptr);
    m = eo::at(rd.Messages, 0);
    require::Equal(t, pb::MsgStorageAppend, pb::Message::GetType(m), nullptr);
    require::Len(t, pb::Message::GetEntries(m), 1, nullptr);
    require::NoError(t, co_await MemoryStorage::Append(s, pb::Message::GetEntries(m)), nullptr);
    for (auto [_eo_range_key, resp] : eo::range(pb::Message::GetResponses(m))) {
      require::NoError(t, co_await node::Step(n->node, ctx, resp), nullptr);
    }

    // Propose second entry.
    require::NoError(t, co_await node::Propose(n->node, ctx, blob), nullptr);

    // Append second entry. Don't apply first entry yet.
    rd = co_await readyWithTimeout(n);
    require::Len(t, rd.Messages, 2, nullptr);
    slice<ptr<pb::Message>> applyResps{};
    for (auto [_eo_range_key, m] : eo::range(rd.Messages)) {
      if (auto _eo_switch = pb::Message::GetType(m); _eo_switch == pb::MsgStorageAppend) {
        require::NoError(t, co_await MemoryStorage::Append(s, pb::Message::GetEntries(m)), nullptr);
        for (auto [_eo_range_key, resp] : eo::range(pb::Message::GetResponses(m))) {
          require::NoError(t, co_await node::Step(n->node, ctx, resp), nullptr);
        }
      } else if (_eo_switch == pb::MsgStorageApply) {
        require::Len(t, pb::Message::GetEntries(m), 1, nullptr);
        require::Len(t, pb::Message::GetResponses(m), 1, nullptr);
        auto _eo_call_4 = pb::Message::GetResponses(m);
        applyResps = eo::append(applyResps, {eo::at(_eo_call_4, 0)});
      } else {
        testing::T::Fatalf(t, "unexpected: %v"s, slice<any>::of({m}));
      }
    }

    // Propose third entry.
    require::NoError(t, co_await node::Propose(n->node, ctx, blob), nullptr);

    // Append third entry. Don't apply second entry yet.
    rd = co_await readyWithTimeout(n);
    require::Len(t, rd.Messages, 2, nullptr);
    for (auto [_eo_range_key, m] : eo::range(rd.Messages)) {
      if (auto _eo_switch = pb::Message::GetType(m); _eo_switch == pb::MsgStorageAppend) {
        require::NoError(t, co_await MemoryStorage::Append(s, pb::Message::GetEntries(m)), nullptr);
        for (auto [_eo_range_key, resp] : eo::range(pb::Message::GetResponses(m))) {
          require::NoError(t, co_await node::Step(n->node, ctx, resp), nullptr);
        }
      } else if (_eo_switch == pb::MsgStorageApply) {
        require::Len(t, pb::Message::GetEntries(m), 1, nullptr);
        require::Len(t, pb::Message::GetResponses(m), 1, nullptr);
        auto _eo_call_5 = pb::Message::GetResponses(m);
        applyResps = eo::append(applyResps, {eo::at(_eo_call_5, 0)});
      } else {
        testing::T::Fatalf(t, "unexpected: %v"s, slice<any>::of({m}));
      }
    }

    // Third entry should not be returned to be applied until first entry's
    // application is acknowledged.
    auto drain = true;
    while (drain) {
      auto _eo_call_6 = node::Ready(n->node);
      auto _eo_call_7 = time::After(time::Duration{10000000});
      switch (auto select = Select{*_eo_call_6, *_eo_call_7}; co_await select.index()) {
      case 0: {
        auto rd = select.recv<0>();
        for (auto [_eo_range_key, m] : eo::range(rd.Messages)) {
          auto _eo_call_8 = pb::Message::GetType(m);
          require::NotEqual(t, pb::MsgStorageApply, _eo_call_8, slice<any>::of({"unexpected message: %v"s, m}));
        }
        break;
      }
      case 1: {
        drain = false;
        break;
      }
      }
    }

    // Acknowledged first entry application.
    require::NoError(t, co_await node::Step(n->node, ctx, eo::at(applyResps, 0)), nullptr);
    applyResps = eo::subslice(applyResps, 1);

    // Third entry now returned for application.
    rd = co_await readyWithTimeout(n);
    require::Len(t, rd.Messages, 1, nullptr);
    m = eo::at(rd.Messages, 0);
    require::Equal(t, pb::MsgStorageApply, pb::Message::GetType(m), nullptr);
    require::Len(t, pb::Message::GetEntries(m), 1, nullptr);
    auto _eo_call_9 = pb::Message::GetResponses(m);
    applyResps = eo::append(applyResps, {eo::at(_eo_call_9, 0)});

    // Acknowledged second and third entry application.
    for (auto [_eo_range_key, resp] : eo::range(applyResps)) {
      require::NoError(t, co_await node::Step(n->node, ctx, resp), nullptr);
    }
    applyResps = nullptr;
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

auto ignoreSizeHintMemStorage::Append(ignoreSizeHintMemStorage _eo_receiver,
  slice<ptr<pb::Entry>> entries) -> func<error> {
  return _eo_package::MemoryStorage::Append(_eo_receiver.MemoryStorage, entries);
}

auto ignoreSizeHintMemStorage::ApplySnapshot(ignoreSizeHintMemStorage _eo_receiver,
  ptr<pb::Snapshot> snap) -> func<error> {
  return _eo_package::MemoryStorage::ApplySnapshot(_eo_receiver.MemoryStorage, snap);
}

auto ignoreSizeHintMemStorage::Compact(ignoreSizeHintMemStorage _eo_receiver, uint64_t compactIndex) -> func<error> {
  return _eo_package::MemoryStorage::Compact(_eo_receiver.MemoryStorage, compactIndex);
}

auto ignoreSizeHintMemStorage::CreateSnapshot(ignoreSizeHintMemStorage _eo_receiver,
  uint64_t i,
  ptr<pb::ConfState> cs,
  slice<uint8_t> data) -> func<std::tuple<ptr<pb::Snapshot>, error>> {
  return _eo_package::MemoryStorage::CreateSnapshot(_eo_receiver.MemoryStorage, i, cs, data);
}

auto ignoreSizeHintMemStorage::FirstIndex(ignoreSizeHintMemStorage _eo_receiver) -> func<std::tuple<uint64_t, error>> {
  return _eo_package::MemoryStorage::FirstIndex(_eo_receiver.MemoryStorage);
}

auto ignoreSizeHintMemStorage::InitialState(
  ignoreSizeHintMemStorage _eo_receiver) -> std::tuple<ptr<pb::HardState>, ptr<pb::ConfState>, error> {
  return _eo_package::MemoryStorage::InitialState(_eo_receiver.MemoryStorage);
}

auto ignoreSizeHintMemStorage::LastIndex(ignoreSizeHintMemStorage _eo_receiver) -> func<std::tuple<uint64_t, error>> {
  return _eo_package::MemoryStorage::LastIndex(_eo_receiver.MemoryStorage);
}

auto ignoreSizeHintMemStorage::Lock(ignoreSizeHintMemStorage _eo_receiver) -> func<> {
  return _eo_receiver.MemoryStorage->Mutex.Lock();
}

auto ignoreSizeHintMemStorage::SetHardState(ignoreSizeHintMemStorage _eo_receiver,
  ptr<pb::HardState> st) -> func<error> {
  return _eo_package::MemoryStorage::SetHardState(_eo_receiver.MemoryStorage, st);
}

auto ignoreSizeHintMemStorage::Snapshot(
  ignoreSizeHintMemStorage _eo_receiver) -> func<std::tuple<ptr<pb::Snapshot>, error>> {
  return _eo_package::MemoryStorage::Snapshot(_eo_receiver.MemoryStorage);
}

auto ignoreSizeHintMemStorage::Term(ignoreSizeHintMemStorage _eo_receiver,
  uint64_t i) -> func<std::tuple<uint64_t, error>> {
  return _eo_package::MemoryStorage::Term(_eo_receiver.MemoryStorage, i);
}

auto ignoreSizeHintMemStorage::TryLock(ignoreSizeHintMemStorage _eo_receiver) -> bool {
  return _eo_receiver.MemoryStorage->Mutex.TryLock();
}

void ignoreSizeHintMemStorage::Unlock(ignoreSizeHintMemStorage _eo_receiver) {
  return _eo_receiver.MemoryStorage->Mutex.Unlock();
}

auto ignoreSizeHintMemStorage::firstIndex(ignoreSizeHintMemStorage _eo_receiver) -> uint64_t {
  return _eo_package::MemoryStorage::firstIndex(_eo_receiver.MemoryStorage);
}

auto ignoreSizeHintMemStorage::lastIndex(ignoreSizeHintMemStorage _eo_receiver) -> uint64_t {
  return _eo_package::MemoryStorage::lastIndex(_eo_receiver.MemoryStorage);
}

auto ignoreSizeHintMemStorage::Entries(ptr<ignoreSizeHintMemStorage> s,
  uint64_t lo,
  uint64_t hi,
  uint64_t _eo_arg_2) -> func<std::tuple<slice<ptr<pb::Entry>>, error>> {
  co_return co_await _eo_package::MemoryStorage::Entries(s->MemoryStorage, lo, hi, math::MaxUint64);
}

// TestNodeCommitPaginationAfterRestart regression tests a scenario in which the
// Storage's Entries size limitation is slightly more permissive than Raft's
// internal one. The original bug was the following:
//
//   - node learns that index 11 (or 100, doesn't matter) is committed
//   - nextCommittedEnts returns index 1..10 in CommittedEntries due to size limiting.
//     However, index 10 already exceeds maxBytes, due to a user-provided impl of Entries.
//   - Commit index gets bumped to 10
//   - the node persists the HardState, but crashes before applying the entries
//   - upon restart, the storage returns the same entries, but `slice` takes a different code path
//     (since it is now called with an upper bound of 10) and removes the last entry.
//   - Raft emits a HardState with a regressing commit index.
//
// A simpler version of this test would have the storage return a lot less entries than dictated
// by maxSize (for example, exactly one entry) after the restart, resulting in a larger regression.
// This wouldn't need to exploit anything about Raft-internal code paths to fail.
auto TestNodeCommitPaginationAfterRestart(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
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

  auto [rn, err] = co_await NewRawNode(cfg);
  require::NoError(t, err, nullptr);

  auto n = New<node>(newNode(rn));
  auto _eo_go_receiver_0 = n;
  go([=]() mutable { return node::run(_eo_go_receiver_0); });
  try {
    auto _eo_defer_receiver_0 = n;
    eo_defer_co([=]() mutable { return node::Stop(_eo_defer_receiver_0); });

    auto rd = co_await readyWithTimeout(n);
    auto _eo_call_3 = !IsEmptyHardState(rd.HardState);
    if (_eo_call_3) {
      auto _eo_call_4 = pb::HardState::GetCommit(rd.HardState);
      auto _eo_call_5 = pb::HardState::GetCommit(persistedHardState);
      _eo_call_3 = _eo_call_4 < _eo_call_5;
    }
    auto _eo_call_6 = pb::HardState::GetCommit(persistedHardState);
    auto _eo_call_7 = pb::HardState::GetCommit(rd.HardState);
    auto _eo_call_8 = DescribeEntries(rd.CommittedEntries,
      [=](slice<uint8_t> data) mutable -> std::string { return fmt::Sprintf("%q"s, data); });
    assert::False(t,
      _eo_call_3,
      slice<any>::of({"HardState regressed: Commit %d -> %d\nCommitting:\n%+v"s, _eo_call_6, _eo_call_7, _eo_call_8}));
    co_await eo_defer_run_co;
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
  co_return;
}

} // namespace go_etcd_io_raft_v3
