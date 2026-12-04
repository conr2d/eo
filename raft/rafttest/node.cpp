//@L node.go:1
#include "go.etcd.io/raft/v3/rafttest/package.h"

namespace go_etcd_io_raft_v3_rafttest {

auto node::Advance(node _eo_receiver) -> func<> {
  return _eo_receiver.Node.Advance();
}

auto node::ApplyConfChange(node _eo_receiver, raftpb::ConfChangeI cc) -> func<ptr<raftpb::ConfState>> {
  return _eo_receiver.Node.ApplyConfChange(cc);
}

auto node::Campaign(node _eo_receiver, context::Context ctx) -> func<error> {
  return _eo_receiver.Node.Campaign(ctx);
}

auto node::ForgetLeader(node _eo_receiver, context::Context ctx) -> func<error> {
  return _eo_receiver.Node.ForgetLeader(ctx);
}

auto node::Propose(node _eo_receiver, context::Context ctx, slice<uint8_t> data) -> func<error> {
  return _eo_receiver.Node.Propose(ctx, data);
}

auto node::ProposeConfChange(node _eo_receiver, context::Context ctx, raftpb::ConfChangeI cc) -> func<error> {
  return _eo_receiver.Node.ProposeConfChange(ctx, cc);
}

auto node::ReadIndex(node _eo_receiver, context::Context ctx, slice<uint8_t> rctx) -> func<error> {
  return _eo_receiver.Node.ReadIndex(ctx, rctx);
}

auto node::Ready(node _eo_receiver) -> chan<raft::Ready> {
  return _eo_receiver.Node.Ready();
}

auto node::ReportSnapshot(node _eo_receiver, uint64_t id, raft::SnapshotStatus status) -> func<> {
  return _eo_receiver.Node.ReportSnapshot(id, status);
}

auto node::ReportUnreachable(node _eo_receiver, uint64_t id) -> func<> {
  return _eo_receiver.Node.ReportUnreachable(id);
}

auto node::Status(node _eo_receiver) -> func<raft::Status> {
  return _eo_receiver.Node.Status();
}

auto node::Step(node _eo_receiver, context::Context ctx, ptr<raftpb::Message> msg) -> func<error> {
  return _eo_receiver.Node.Step(ctx, msg);
}

auto node::Stop(node _eo_receiver) -> func<> {
  return _eo_receiver.Node.Stop();
}

void node::Tick(node _eo_receiver) {
  return _eo_receiver.Node.Tick();
}

auto node::TransferLeadership(node _eo_receiver, context::Context ctx, uint64_t lead, uint64_t transferee) -> func<> {
  return _eo_receiver.Node.TransferLeadership(ctx, lead, transferee);
}

auto startNode(uint64_t id, slice<raft::Peer> peers, iface iface) -> func<ptr<node>> {
  auto st = raft::NewMemoryStorage();
  auto c = New<raft::Config>(raft::Config{
    .ID = id,
    .ElectionTick = 10,
    .HeartbeatTick = 1,
    .Storage = st,
    .MaxSizePerMsg = uint64_t{1048576},
    .MaxUncommittedEntriesSize = uint64_t{1073741824},
    .MaxInflightMsgs = 256,
  });
  auto rn = co_await raft::StartNode(c, peers);
  auto n = New<node>(node{
    .Node = rn,
    .id = id,
    .iface = iface,
    .pausec = eo::make_chan<bool>(),
    .storage = st,
  });
  node::start(n);
  co_return n;
}

void node::start(ptr<node> n) {
  n->stopc = eo::make_chan<eo::empty_struct>();
  auto ticker = time::NewTicker(time::Duration{5000000})->C;

  go([=]() mutable -> func<> {
    for (;;) {
      auto _eo_call_0 = n->Node.Ready();
      auto _eo_call_1 = co_await n->iface.recv();
      switch (auto select = Select{*ticker, *_eo_call_0, *_eo_call_1, *n->stopc, *n->pausec}; co_await select.index()) {
      case 0: {
        n->Node.Tick();
        break;
      }
      case 1: {
        auto rd = select.recv<1>();
        if (!raft::IsEmptyHardState(rd.HardState)) {
          co_await n->mu.Lock();
          n->state = rd.HardState;
          n->mu.Unlock();
          co_await raft::MemoryStorage::SetHardState(n->storage, n->state);
        }
        co_await raft::MemoryStorage::Append(n->storage, rd.Entries);
        co_await time::Sleep(time::Millisecond);

        // simulate async send, more like real world...
        for (auto [_eo_range_key, m] : eo::range(rd.Messages)) {
          auto mlocal = m;
          go([=]() mutable -> func<> {
            co_await time::Sleep(time::Duration(math::rand::Int63n(10)) * time::Millisecond);
            co_await n->iface.send(mlocal);
          });
        }
        co_await n->Node.Advance();
        break;
      }
      case 2: {
        auto m = select.recv<2>();
        auto _eo_go_receiver_2 = n->Node;
        context::Context _eo_go_arg_2_0 = context::TODO();
        ptr<raftpb::Message> _eo_go_arg_2_1 = m;
        eo::nil_check(_eo_go_receiver_2);
        go([=]() mutable { return _eo_go_receiver_2.Step(_eo_go_arg_2_0, _eo_go_arg_2_1); });
        break;
      }
      case 3: {
        co_await n->Node.Stop();
        log::Printf("raft.%d: stop"s, slice<any>::of({n->id}));
        n->Node = nullptr;
        n->stopc.close();
        co_return;
      }
      case 4: {
        auto p = select.recv<4>();
        auto recvms = eo::make_slice<ptr<raftpb::Message>>(0);
        while (p) {
          switch (auto select = Select{*co_await n->iface.recv(), *n->pausec}; co_await select.index()) {
          case 0: {
            auto m = select.recv<0>();
            recvms = eo::append(recvms, {m});
            break;
          }
          case 1: {
            p = select.recv<1>();
            break;
          }
          }
        }
        // step all pending messages
        for (auto [_eo_range_key, m] : eo::range(recvms)) {
          co_await n->Node.Step(context::TODO(), m);
        }
        break;
      }
      }
    }
  });
}

auto node::stop(ptr<node> n) -> func<> {
  co_await n->iface.disconnect();
  co_await (n->stopc << eo::empty_struct{});
  // wait for the shutdown
  co_await *n->stopc;
}

auto node::restart(ptr<node> n) -> func<> {
  // wait for the shutdown
  co_await *n->stopc;
  auto c = New<raft::Config>(raft::Config{
    .ID = n->id,
    .ElectionTick = 10,
    .HeartbeatTick = 1,
    .Storage = n->storage,
    .MaxSizePerMsg = uint64_t{1048576},
    .MaxUncommittedEntriesSize = uint64_t{1073741824},
    .MaxInflightMsgs = 256,
  });
  n->Node = co_await raft::RestartNode(c);
  node::start(n);
  co_await n->iface.connect();
}

auto node::pause(ptr<node> n) -> func<> {
  co_await (n->pausec << true);
}

auto node::resume(ptr<node> n) -> func<> {
  co_await (n->pausec << false);
}

} // namespace go_etcd_io_raft_v3_rafttest
