//@L network.go:1
#include "go.etcd.io/raft/v3/rafttest/package.h"

namespace go_etcd_io_raft_v3_rafttest {

auto iface::send(ptr<raftpb::Message> m) const -> func<> {
  return _eo_call<&iface::send>(m);
}

auto iface::recv() const -> func<chan<ptr<raftpb::Message>>> {
  return _eo_call<&iface::recv>();
}

auto iface::disconnect() const -> func<> {
  return _eo_call<&iface::disconnect>();
}

auto iface::connect() const -> func<> {
  return _eo_call<&iface::connect>();
}

auto nodeNetwork_::delay(
  nodeNetwork_ _eo_receiver, uint64_t from, uint64_t to, time::Duration d, double rate) -> func<> {
  return _eo_package::raftNetwork::delay(_eo_receiver.raftNetwork, from, to, d, rate);
}

auto nodeNetwork_::drop(nodeNetwork_ _eo_receiver, uint64_t from, uint64_t to, double rate) -> func<> {
  return _eo_package::raftNetwork::drop(_eo_receiver.raftNetwork, from, to, rate);
}

auto nodeNetwork_::nodeNetwork(nodeNetwork_ _eo_receiver, uint64_t id) -> iface {
  return _eo_package::raftNetwork::nodeNetwork(_eo_receiver.raftNetwork, id);
}

auto nodeNetwork_::recvFrom(nodeNetwork_ _eo_receiver, uint64_t from) -> func<chan<ptr<raftpb::Message>>> {
  return _eo_package::raftNetwork::recvFrom(_eo_receiver.raftNetwork, from);
}

auto newRaftNetwork(slice<uint64_t> nodes) -> ptr<raftNetwork> {
  auto _eo_call_0 = math::rand::New(math::rand::NewSource(1));
  auto pn = New<raftNetwork>(raftNetwork{
    .rand = _eo_call_0,
    .disconnected = eo::make_map<uint64_t, bool>(),
    .dropmap = eo::make_map<conn, double>(),
    .delaymap = eo::make_map<conn, delay>(),
    .recvQueues = eo::make_map<uint64_t, chan<ptr<raftpb::Message>>>(),
  });

  for (auto [_eo_range_key, n] : eo::range(nodes)) {
    eo::map_entry(pn->recvQueues, n) = eo::make_chan<ptr<raftpb::Message>>(1024);
  }
  return pn;
}

auto raftNetwork::nodeNetwork(ptr<raftNetwork> rn, uint64_t id) -> iface {
  return New<nodeNetwork_>(nodeNetwork_{.id = id, .raftNetwork = rn});
}

auto raftNetwork::send(ptr<raftNetwork> rn, ptr<raftpb::Message> m) -> func<> {
  co_await rn->mu.Lock();
  auto _eo_call_0 = raftpb::Message::GetTo(m);
  auto to = eo::map_get(rn->recvQueues, _eo_call_0);
  auto _eo_call_1 = raftpb::Message::GetTo(m);
  if (eo::map_get(rn->disconnected, _eo_call_1)) {
    to = nullptr;
  }
  auto _eo_call_2 = raftpb::Message::GetFrom(m);
  auto _eo_call_3 = raftpb::Message::GetTo(m);
  auto drop = eo::map_get(rn->dropmap, conn{_eo_call_2, _eo_call_3});
  auto _eo_call_4 = raftpb::Message::GetFrom(m);
  auto _eo_call_5 = raftpb::Message::GetTo(m);
  auto dl = eo::map_get(rn->delaymap, conn{_eo_call_4, _eo_call_5});
  rn->mu.Unlock();

  if (to == nullptr) {
    co_return;
  }
  if (drop != 0 && math::rand::Rand::Float64(rn->rand) < drop) {
    co_return;
  }
  // TODO: shall we dl without blocking the send call?
  if (dl.d != time::Duration{0} && math::rand::Rand::Float64(rn->rand) < dl.rate) {
    auto rd = math::rand::Rand::Int63n(rn->rand, int64_t(dl.d));
    co_await time::Sleep(time::Duration(rd));
  }

  // use marshal/unmarshal to copy message to avoid data race.
  auto [b, err] = proto::Marshal(m);
  if (err != nullptr) {
    panic(err);
  }

  auto cm = New<raftpb::Message>(raftpb::Message{});
  err = proto::Unmarshal(b, cm);
  if (err != nullptr) {
    panic(err);
  }

  switch (auto select = Select{to << cm}; select.try_index()) {
  case 0: {
    break;
  }
  default: {
    // drop messages when the receiver queue is full.
    break;
  }
  }
}

auto raftNetwork::recvFrom(ptr<raftNetwork> rn, uint64_t from) -> func<chan<ptr<raftpb::Message>>> {
  co_await rn->mu.Lock();
  auto fromc = eo::map_get(rn->recvQueues, from);
  if (eo::map_get(rn->disconnected, from)) {
    fromc = nullptr;
  }
  rn->mu.Unlock();

  co_return fromc;
}

auto raftNetwork::drop(ptr<raftNetwork> rn, uint64_t from, uint64_t to, double rate) -> func<> {
  eo_defer_scope;
  co_await rn->mu.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(rn, &rn->mu);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });
    eo::map_entry(rn->dropmap, conn{from, to}) = rate;
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

auto raftNetwork::delay(ptr<raftNetwork> rn, uint64_t from, uint64_t to, time::Duration d, double rate) -> func<> {
  eo_defer_scope;
  co_await rn->mu.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(rn, &rn->mu);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });
    eo::map_entry(rn->delaymap, conn{from, to}) = _eo_package::delay{d, rate};
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

auto raftNetwork::disconnect(ptr<raftNetwork> rn, uint64_t id) -> func<> {
  eo_defer_scope;
  co_await rn->mu.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(rn, &rn->mu);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });
    eo::map_entry(rn->disconnected, id) = true;
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

auto raftNetwork::connect(ptr<raftNetwork> rn, uint64_t id) -> func<> {
  eo_defer_scope;
  co_await rn->mu.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(rn, &rn->mu);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });
    eo::map_entry(rn->disconnected, id) = false;
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

auto nodeNetwork_::connect(ptr<nodeNetwork_> nt) -> func<> {
  co_await _eo_package::raftNetwork::connect(nt->raftNetwork, nt->id);
}

auto nodeNetwork_::disconnect(ptr<nodeNetwork_> nt) -> func<> {
  co_await _eo_package::raftNetwork::disconnect(nt->raftNetwork, nt->id);
}

auto nodeNetwork_::send(ptr<nodeNetwork_> nt, ptr<raftpb::Message> m) -> func<> {
  co_await _eo_package::raftNetwork::send(nt->raftNetwork, m);
}

auto nodeNetwork_::recv(ptr<nodeNetwork_> nt) -> func<chan<ptr<raftpb::Message>>> {
  co_return co_await _eo_package::raftNetwork::recvFrom(nt->raftNetwork, nt->id);
}

} // namespace go_etcd_io_raft_v3_rafttest
