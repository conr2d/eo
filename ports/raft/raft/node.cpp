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

void Node::Tick() const {
  return _eo_call<&Node::Tick>();
}

auto Node::Campaign(context::Context ctx) const -> func<error> {
  return _eo_call<&Node::Campaign>(ctx);
}

auto Node::Propose(context::Context ctx, slice<uint8_t> data) const -> func<error> {
  return _eo_call<&Node::Propose>(ctx, data);
}

auto Node::ProposeConfChange(context::Context ctx, pb::ConfChangeI cc) const -> func<error> {
  return _eo_call<&Node::ProposeConfChange>(ctx, cc);
}

auto Node::Step(context::Context ctx, ptr<pb::Message> msg) const -> func<error> {
  return _eo_call<&Node::Step>(ctx, msg);
}

auto Node::Ready() const -> chan<_eo_package::Ready> {
  return _eo_call<&Node::Ready>();
}

auto Node::Advance() const -> func<> {
  return _eo_call<&Node::Advance>();
}

auto Node::ApplyConfChange(pb::ConfChangeI cc) const -> func<ptr<pb::ConfState>> {
  return _eo_call<&Node::ApplyConfChange>(cc);
}

auto Node::TransferLeadership(context::Context ctx, uint64_t lead, uint64_t transferee) const -> func<> {
  return _eo_call<&Node::TransferLeadership>(ctx, lead, transferee);
}

auto Node::ForgetLeader(context::Context ctx) const -> func<error> {
  return _eo_call<&Node::ForgetLeader>(ctx);
}

auto Node::ReadIndex(context::Context ctx, slice<uint8_t> rctx) const -> func<error> {
  return _eo_call<&Node::ReadIndex>(ctx, rctx);
}

auto Node::Status() const -> func<_eo_package::Status> {
  return _eo_call<&Node::Status>();
}

auto Node::ReportUnreachable(uint64_t id) const -> func<> {
  return _eo_call<&Node::ReportUnreachable>(id);
}

auto Node::ReportSnapshot(uint64_t id, SnapshotStatus status) const -> func<> {
  return _eo_call<&Node::ReportSnapshot>(id, status);
}

auto Node::Stop() const -> func<> {
  return _eo_call<&Node::Stop>();
}

auto setupNode(ptr<Config> c, slice<Peer> peers) -> func<ptr<node>> {
  if (eo::len(peers) == 0) {
    panic("no peers given; use RestartNode instead"s);
  }
  auto [rn, err] = co_await NewRawNode(c);
  if (err != nullptr) {
    panic(err);
  }
  err = co_await RawNode::Bootstrap(rn, peers);
  if (err != nullptr) {
    c->Logger.Warningf("error occurred during starting a new node: %v"s, slice<any>::of({err}));
  }

  auto n = New<node>(newNode(rn));
  co_return n;
}

//@doc StartNode
auto StartNode(ptr<Config> c, slice<Peer> peers) -> func<Node> {
  auto n = co_await setupNode(c, peers);
  auto _eo_go_receiver_0 = n;
  go([=]() mutable { return node::run(_eo_go_receiver_0); });
  co_return n;
}

//@doc RestartNode
auto RestartNode(ptr<Config> c) -> func<Node> {
  auto [rn, err] = co_await NewRawNode(c);
  if (err != nullptr) {
    panic(err);
  }
  auto n = New<node>(newNode(rn));
  auto _eo_go_receiver_0 = n;
  go([=]() mutable { return node::run(_eo_go_receiver_0); });
  co_return n;
}

auto newNode(ptr<RawNode> rn) -> node {
  return node{
    .propc = eo::make_chan<msgWithResult>(),
    .recvc = eo::make_chan<ptr<pb::Message>>(),
    .confc = eo::make_chan<ptr<pb::ConfChangeV2>>(),
    .confstatec = eo::make_chan<ptr<pb::ConfState>>(),
    .readyc = eo::make_chan<Ready>(),
    .advancec = eo::make_chan<empty_struct>(),
    // make tickc a buffered chan, so raft node can buffer some ticks when the node
    // is busy processing raft messages. Raft node will resume process buffered
    // ticks when it becomes idle.
    .tickc = eo::make_chan<empty_struct>(128),
    .done = eo::make_chan<empty_struct>(),
    .stop = eo::make_chan<empty_struct>(),
    .status = eo::make_chan<chan<Status>>(),
    .rn = rn,
  };
}

auto node::Stop(ptr<node> n) -> func<> {
  switch (auto select = Select{n->stop << empty_struct{}, *n->done}; co_await select.index()) {
  case 0: {
    // Not already stopped, so trigger it
    break;
  }
  case 1: {
    // Node has already been stopped - no need to do anything
    co_return;
  }
  }
  // Block until the stop has been acknowledged by run()
  co_await *n->done;
}

auto node::run(ptr<node> n) -> func<> {
  chan<msgWithResult> propc;
  chan<_eo_package::Ready> readyc;
  chan<empty_struct> advancec;
  _eo_package::Ready rd{};

  auto r = n->rn->raft;

  auto lead = None;

  for (;;) {
    if (advancec == nullptr && RawNode::HasReady(n->rn)) {
      // Populate a Ready. Note that this Ready is not guaranteed to
      // actually be handled. We will arm readyc, but there's no guarantee
      // that we will actually send on it. It's possible that we will
      // service another channel instead, loop around, and then populate
      // the Ready again. We could instead force the previous Ready to be
      // handled first, but it's generally good to emit larger Readys plus
      // it simplifies testing (by emitting less frequently and more
      // predictably).
      rd = co_await RawNode::readyWithoutAccept(n->rn);
      readyc = n->readyc;
    }

    if (lead != r->lead) {
      if (raft::hasLeader(r)) {
        if (lead == None) {
          r->logger.Infof("raft.node: %x elected leader %x at term %d"s, slice<any>::of({r->id, r->lead, r->Term}));
        } else {
          r->logger.Infof("raft.node: %x changed leader from %x to %x at term %d"s,
            slice<any>::of({r->id, lead, r->lead, r->Term}));
        }
        propc = n->propc;
      } else {
        r->logger.Infof("raft.node: %x lost leader %x at term %d"s, slice<any>::of({r->id, lead, r->Term}));
        propc = nullptr;
      }
      lead = r->lead;
    }

    switch (
      auto select = Select{propc.recv_case(), n->recvc.recv_case(), n->confc.recv_case(), n->tickc.recv_case(),
        readyc.send_case(rd), advancec.recv_case(), n->status.recv_case(), n->stop.recv_case()};
      co_await select.index()) {
    // TODO: maybe buffer the config propose if there exists one (the way
    // described in raft dissertation)
    // Currently it is dropped in Step silently.
    case 0: {
      auto pm = select.recv<0>();
      auto m = pm.m;
      m->From = New<uint64_t>(r->id);
      auto err = co_await raft::Step(r, m);
      if (pm.result != nullptr) {
        co_await (pm.result << err);
        pm.result.close();
      }
      break;
    }
    case 1: {
      auto m = select.recv<1>();
      auto _eo_call_0 = IsResponseMsg(pb::Message::GetType(m)) && !IsLocalMsgTarget(pb::Message::GetFrom(m));
      if (_eo_call_0) {
        auto _eo_call_1 = pb::Message::GetFrom(m);
        _eo_call_0 = eo::map_get(r->trk.Progress, _eo_call_1) == nullptr;
      }
      if (_eo_call_0) {
        // Filter out response message from unknown From.
        break;
      }
      static_cast<void>(co_await raft::Step(r, m));
      break;
    }
    case 2: {
      auto cc = select.recv<2>();
      auto okBefore = eo::map_get_ok(r->trk.Progress, r->id).second;
      auto cs = co_await raft::applyConfChange(r, cc);
      // If the node was removed, block incoming proposals. Note that we
      // only do this if the node was in the config before. Nodes may be
      // a member of the group without knowing this (when they're catching
      // up on the log and don't have the latest config) and we don't want
      // to block the proposal channel in that case.
      //
      // NB: propc is reset when the leader changes, which, if we learn
      // about it, sort of implies that we got readded, maybe? This isn't
      // very sound and likely has bugs.
      if (auto okAfter = eo::map_get_ok(r->trk.Progress, r->id).second; okBefore && !okAfter) {
        bool found{};
        for (auto [_eo_range_key, sl] : eo::range(slice<slice<uint64_t>>::of({cs->Voters, cs->VotersOutgoing}))) {
          for (auto [_eo_range_key, id] : eo::range(sl)) {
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
          propc = nullptr;
        }
      }
      switch (auto select = Select{n->confstatec << cs, *n->done}; co_await select.index()) {
      case 0: {
        break;
      }
      case 1: {
        break;
      }
      }
      break;
    }
    case 3: {
      co_await RawNode::Tick(n->rn);
      break;
    }
    case 4: {
      co_await RawNode::acceptReady(n->rn, rd);
      if (!n->rn->asyncStorageWrites) {
        advancec = n->advancec;
      } else {
        rd = _eo_package::Ready{};
      }
      readyc = nullptr;
      break;
    }
    case 5: {
      co_await RawNode::Advance(n->rn, rd);
      rd = _eo_package::Ready{};
      advancec = nullptr;
      break;
    }
    case 6: {
      auto c = select.recv<6>();
      co_await (c << co_await getStatus(r));
      break;
    }
    case 7: {
      n->done.close();
      co_return;
    }
    }
  }
}

void node::Tick(ptr<node> n) {
  switch (auto select = Select{n->tickc << empty_struct{}, *n->done}; select.try_index()) {
  case 0: {
    break;
  }
  case 1: {
    break;
  }
  default: {
    n->rn->raft->logger.Warningf("%x A tick missed to fire. Node blocks too long!"s, slice<any>::of({n->rn->raft->id}));
    break;
  }
  }
}

auto node::Campaign(ptr<node> n, context::Context ctx) -> func<error> {
  co_return co_await node::step(n,
    ctx,
    New<pb::Message>(pb::Message{
      .Type = pb::MessageType::Enum(pb::MsgHup),
    }));
}

auto node::Propose(ptr<node> n, context::Context ctx, slice<uint8_t> data) -> func<error> {
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgProp);
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = data})});
  co_return co_await node::stepWait(n,
    ctx,
    New<pb::Message>(pb::Message{
      .Type = _eo_call_0,
      .Entries = _eo_list_0,
    }));
}

auto node::Step(ptr<node> n, context::Context ctx, ptr<pb::Message> m) -> func<error> {
  // m should never be nil
  if (m == nullptr) {
    co_return errors::New("cannot step with nil message"s);
  }
  // Ignore unexpected local messages receiving over network.
  if (IsLocalMsg(pb::Message::GetType(m)) && !IsLocalMsgTarget(pb::Message::GetFrom(m))) {
    // TODO: return an error?
    co_return nullptr;
  }
  co_return co_await node::step(n, ctx, m);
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

auto node::ProposeConfChange(ptr<node> n, context::Context ctx, pb::ConfChangeI cc) -> func<error> {
  auto [msg, err] = confChangeToMsg(cc);
  if (err != nullptr) {
    co_return err;
  }
  co_return co_await node::Step(n, ctx, msg);
}

auto node::step(ptr<node> n, context::Context ctx, ptr<pb::Message> m) -> func<error> {
  co_return co_await node::stepWithWaitOption(n, ctx, m, false);
}

auto node::stepWait(ptr<node> n, context::Context ctx, ptr<pb::Message> m) -> func<error> {
  co_return co_await node::stepWithWaitOption(n, ctx, m, true);
}

auto node::stepWithWaitOption(ptr<node> n, context::Context ctx, ptr<pb::Message> m, bool wait) -> func<error> {
  if (pb::Message::GetType(m) != pb::MsgProp) {
    switch (auto select = Select{n->recvc << m, *ctx.Done(), *n->done}; co_await select.index()) {
    case 0: {
      co_return nullptr;
    }
    case 1: {
      co_return ctx.Err();
    }
    case 2: {
      co_return ErrStopped;
    }
    }
  }
  auto ch = n->propc;
  auto pm = msgWithResult{.m = m};
  if (wait) {
    pm.result = eo::make_chan<error>(1);
  }
  switch (auto select = Select{ch.send_case(pm), ctx.Done().recv_case(), n->done.recv_case()};
    co_await select.index()) {
  case 0: {
    if (!wait) {
      co_return nullptr;
    }
    break;
  }
  case 1: {
    co_return ctx.Err();
  }
  case 2: {
    co_return ErrStopped;
  }
  }
  switch (auto select = Select{pm.result.recv_case(), ctx.Done().recv_case(), n->done.recv_case()};
    co_await select.index()) {
  case 0: {
    auto err = select.recv<0>();
    if (err != nullptr) {
      co_return err;
    }
    break;
  }
  case 1: {
    co_return ctx.Err();
  }
  case 2: {
    co_return ErrStopped;
  }
  }
  co_return nullptr;
}

auto node::Ready(ptr<node> n) -> chan<_eo_package::Ready> {
  return n->readyc;
}

auto node::Advance(ptr<node> n) -> func<> {
  switch (auto select = Select{n->advancec.send_case(empty_struct{}), n->done.recv_case()}; co_await select.index()) {
  case 0: {
    break;
  }
  case 1: {
    break;
  }
  }
}

auto node::ApplyConfChange(ptr<node> n, pb::ConfChangeI cc) -> func<ptr<pb::ConfState>> {
  ptr<pb::ConfState> cs{};
  switch (auto select = Select{n->confc << cc.AsV2(), *n->done}; co_await select.index()) {
  case 0: {
    break;
  }
  case 1: {
    break;
  }
  }
  switch (auto select = Select{*n->confstatec, *n->done}; co_await select.index()) {
  case 0: {
    cs = select.recv<0>();
    break;
  }
  case 1: {
    break;
  }
  }
  co_return cs;
}

auto node::Status(ptr<node> n) -> func<_eo_package::Status> {
  auto c = eo::make_chan<_eo_package::Status>();
  switch (auto select = Select{n->status << c, *n->done}; co_await select.index()) {
  case 0: {
    co_return co_await *c;
  }
  case 1: {
    co_return _eo_package::Status{};
  }
  }
}

auto node::ReportUnreachable(ptr<node> n, uint64_t id) -> func<> {
  switch (
    auto select = Select{n->recvc << New<pb::Message>(
                           pb::Message{.Type = pb::MessageType::Enum(pb::MsgUnreachable), .From = New<uint64_t>(id)}),
      *n->done};
    co_await select.index()) {
  case 0: {
    break;
  }
  case 1: {
    break;
  }
  }
}

auto node::ReportSnapshot(ptr<node> n, uint64_t id, SnapshotStatus status) -> func<> {
  auto rej = status == SnapshotFailure;

  switch (
    auto select = Select{n->recvc << New<pb::Message>(pb::Message{.Type = pb::MessageType::Enum(pb::MsgSnapStatus),
                           .From = New<uint64_t>(id),
                           .Reject = New<bool>(rej)}),
      *n->done};
    co_await select.index()) {
  case 0: {
    break;
  }
  case 1: {
    break;
  }
  }
}

auto node::TransferLeadership(ptr<node> n, context::Context ctx, uint64_t lead, uint64_t transferee) -> func<> {
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgTransferLeader);
  auto _eo_call_1 = ctx.Done();
  switch (auto select =
            Select{// manually set 'from' and 'to', so that leader can voluntarily transfers its leadership
              n->recvc << New<pb::Message>(
                pb::Message{.Type = _eo_call_0, .To = New<uint64_t>(lead), .From = New<uint64_t>(transferee)}),
              *n->done,
              *_eo_call_1};
          co_await select.index()) {
  case 0: {
    break;
  }
  case 1: {
    break;
  }
  case 2: {
    break;
  }
  }
}

auto node::ForgetLeader(ptr<node> n, context::Context ctx) -> func<error> {
  co_return co_await node::step(n,
    ctx,
    New<pb::Message>(pb::Message{
      .Type = pb::MessageType::Enum(pb::MsgForgetLeader),
    }));
}

auto node::ReadIndex(ptr<node> n, context::Context ctx, slice<uint8_t> rctx) -> func<error> {
  auto _eo_call_0 = pb::MessageType::Enum(pb::MsgReadIndex);
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{.Data = rctx})});
  co_return co_await node::step(n,
    ctx,
    New<pb::Message>(pb::Message{
      .Type = _eo_call_0,
      .Entries = _eo_list_0,
    }));
}

} // namespace go_etcd_io_raft_v3
