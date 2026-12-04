//@L node_util_test.go:1
#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

auto nodeTestHarness::Advance(nodeTestHarness _eo_receiver) -> func<> {
  return _eo_package::node::Advance(_eo_receiver.node);
}

auto nodeTestHarness::ApplyConfChange(nodeTestHarness _eo_receiver, pb::ConfChangeI cc) -> func<ptr<pb::ConfState>> {
  return _eo_package::node::ApplyConfChange(_eo_receiver.node, cc);
}

auto nodeTestHarness::Campaign(nodeTestHarness _eo_receiver, context::Context ctx) -> func<error> {
  return _eo_package::node::Campaign(_eo_receiver.node, ctx);
}

auto nodeTestHarness::ForgetLeader(nodeTestHarness _eo_receiver, context::Context ctx) -> func<error> {
  return _eo_package::node::ForgetLeader(_eo_receiver.node, ctx);
}

auto nodeTestHarness::Propose(nodeTestHarness _eo_receiver, context::Context ctx, slice<uint8_t> data) -> func<error> {
  return _eo_package::node::Propose(_eo_receiver.node, ctx, data);
}

auto nodeTestHarness::ProposeConfChange(
  nodeTestHarness _eo_receiver, context::Context ctx, pb::ConfChangeI cc) -> func<error> {
  return _eo_package::node::ProposeConfChange(_eo_receiver.node, ctx, cc);
}

auto nodeTestHarness::ReadIndex(
  nodeTestHarness _eo_receiver, context::Context ctx, slice<uint8_t> rctx) -> func<error> {
  return _eo_package::node::ReadIndex(_eo_receiver.node, ctx, rctx);
}

auto nodeTestHarness::Ready(nodeTestHarness _eo_receiver) -> chan<_eo_package::Ready> {
  return _eo_package::node::Ready(_eo_receiver.node);
}

auto nodeTestHarness::ReportSnapshot(nodeTestHarness _eo_receiver, uint64_t id, SnapshotStatus status) -> func<> {
  return _eo_package::node::ReportSnapshot(_eo_receiver.node, id, status);
}

auto nodeTestHarness::ReportUnreachable(nodeTestHarness _eo_receiver, uint64_t id) -> func<> {
  return _eo_package::node::ReportUnreachable(_eo_receiver.node, id);
}

auto nodeTestHarness::Status(nodeTestHarness _eo_receiver) -> func<_eo_package::Status> {
  return _eo_package::node::Status(_eo_receiver.node);
}

auto nodeTestHarness::Step(nodeTestHarness _eo_receiver, context::Context ctx, ptr<pb::Message> m) -> func<error> {
  return _eo_package::node::Step(_eo_receiver.node, ctx, m);
}

auto nodeTestHarness::Stop(nodeTestHarness _eo_receiver) -> func<> {
  return _eo_package::node::Stop(_eo_receiver.node);
}

void nodeTestHarness::Tick(nodeTestHarness _eo_receiver) {
  return _eo_package::node::Tick(_eo_receiver.node);
}

auto nodeTestHarness::TransferLeadership(
  nodeTestHarness _eo_receiver, context::Context ctx, uint64_t lead, uint64_t transferee) -> func<> {
  return _eo_package::node::TransferLeadership(_eo_receiver.node, ctx, lead, transferee);
}

auto nodeTestHarness::run(nodeTestHarness _eo_receiver) -> func<> {
  return _eo_package::node::run(_eo_receiver.node);
}

auto nodeTestHarness::step(nodeTestHarness _eo_receiver, context::Context ctx, ptr<pb::Message> m) -> func<error> {
  return _eo_package::node::step(_eo_receiver.node, ctx, m);
}

auto nodeTestHarness::stepWait(nodeTestHarness _eo_receiver, context::Context ctx, ptr<pb::Message> m) -> func<error> {
  return _eo_package::node::stepWait(_eo_receiver.node, ctx, m);
}

auto nodeTestHarness::stepWithWaitOption(
  nodeTestHarness _eo_receiver, context::Context ctx, ptr<pb::Message> m, bool wait) -> func<error> {
  return _eo_package::node::stepWithWaitOption(_eo_receiver.node, ctx, m, wait);
}

void nodeTestHarness::Debug(ptr<nodeTestHarness> l, slice<any> v) {
  testing::T::Log(l->t, v);
}

void nodeTestHarness::Debugf(ptr<nodeTestHarness> l, std::string format, slice<any> v) {
  testing::T::Logf(l->t, format, v);
}

void nodeTestHarness::Error(ptr<nodeTestHarness> l, slice<any> v) {
  testing::T::Error(l->t, v);
}

void nodeTestHarness::Errorf(ptr<nodeTestHarness> l, std::string format, slice<any> v) {
  testing::T::Errorf(l->t, format, v);
}

void nodeTestHarness::Info(ptr<nodeTestHarness> l, slice<any> v) {
  testing::T::Log(l->t, v);
}

void nodeTestHarness::Infof(ptr<nodeTestHarness> l, std::string format, slice<any> v) {
  testing::T::Logf(l->t, format, v);
}

void nodeTestHarness::Warning(ptr<nodeTestHarness> l, slice<any> v) {
  testing::T::Log(l->t, v);
}

void nodeTestHarness::Warningf(ptr<nodeTestHarness> l, std::string format, slice<any> v) {
  testing::T::Logf(l->t, format, v);
}

void nodeTestHarness::Fatal(ptr<nodeTestHarness> l, slice<any> v) {
  testing::T::Error(l->t, v);
  panic(fmt::Sprint(eo::spread(v)));
}

void nodeTestHarness::Fatalf(ptr<nodeTestHarness> l, std::string format, slice<any> v) {
  testing::T::Errorf(l->t, format, v);
  panic(fmt::Sprintf(format, eo::spread(v)));
}

void nodeTestHarness::Panic(ptr<nodeTestHarness> l, slice<any> v) {
  testing::T::Log(l->t, v);
  panic(fmt::Sprint(eo::spread(v)));
}

void nodeTestHarness::Panicf(ptr<nodeTestHarness> l, std::string format, slice<any> v) {
  testing::T::Errorf(l->t, format, v);
  panic(fmt::Sprintf(format, eo::spread(v)));
}

auto newNodeTestHarness(context::Context ctx,
  ptr<testing::T> t,
  ptr<Config> cfg,
  slice<Peer> peers) -> func<std::tuple<context::Context, fn<void()>, ptr<nodeTestHarness>>> {
  auto cancel = New<fn<void()>>();
  // Wrap context in a 10s timeout to make tests more robust. Otherwise,
  // it's likely that deadlock will occur unless Node behaves exactly as
  // expected - when you expect a Ready and start waiting on the channel
  // but no Ready ever shows up, for example.
  std::tie(ctx, *cancel) = context::WithTimeout(ctx, time::Duration{10000000000});
  ptr<node> n{};
  if (eo::len(peers) > 0) {
    n = co_await setupNode(cfg, peers);
  } else {
    auto [rn, err] = co_await NewRawNode(cfg);
    if (err != nullptr) {
      testing::T::Fatal(t, slice<any>::of({err}));
    }
    auto nn = New<node>(newNode(rn));
    n = nn;
  }
  go([=]() mutable -> func<> {
    eo_defer_scope;
    try {
      eo_defer([&] {
        if (auto r = recover(); r != nullptr) {
          testing::T::Error(t, slice<any>::of({r}));
        }
      });
      auto _eo_defer_fn_1 = *cancel;
      eo_defer([=]() mutable { _eo_defer_fn_1(); });
      auto _eo_defer_receiver_2 = n;
      eo_defer_co([=]() mutable { return node::Stop(_eo_defer_receiver_2); });
      co_await node::run(n);
      co_await eo_defer_run_co;
    } catch (...) {
      eo_defer_catch;
    }
    co_await eo_defer_panic_co;
    co_return;
  });
  testing::T::Cleanup(t, [_eo_receiver = n]() { return node::Stop(_eo_receiver); });
  co_return std::tuple<context::Context, fn<void()>, ptr<nodeTestHarness>>{ctx,
    *cancel,
    New<nodeTestHarness>(nodeTestHarness{.node = n, .t = t})};
}

} // namespace go_etcd_io_raft_v3
