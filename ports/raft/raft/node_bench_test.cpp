//@L node_bench_test.go:1
#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

auto BenchmarkOneNode(ptr<testing::B> b) -> func<> {
  eo_defer_scope;
  auto [ctx, cancel] = context::WithCancel(testing::B::Context(b));
  try {
    auto _eo_defer_fn_0 = cancel;
    eo_defer([=]() mutable { _eo_defer_fn_0(); });

    auto _eo_call_0 = withPeers(slice<uint64_t>::of({1}));
    auto s = newTestMemoryStorage(slice<testMemoryStorageOptions>::of({_eo_call_0}));
    auto rn = co_await newTestRawNode(1, 10, 1, s);
    auto n = New<node>(newNode(rn));
    auto _eo_go_receiver_0 = n;
    go([=]() mutable { return node::run(_eo_go_receiver_0); });

    auto _eo_defer_receiver_1 = n;
    eo_defer_co([=]() mutable { return node::Stop(_eo_defer_receiver_1); });

    co_await node::Campaign(n, ctx);
    go([=]() mutable -> func<> {
      for (auto i = int64_t{0}; i < b->N; i++) {
        co_await node::Propose(n, ctx, eo::bytes_from_string("foo"s));
      }
      co_return;
    });

    for (;;) {
      auto rd = co_await *node::Ready(n);
      co_await MemoryStorage::Append(s, rd.Entries);
      // a reasonable disk sync latency
      co_await time::Sleep(time::Duration{1000000});
      co_await node::Advance(n);
      if (pb::HardState::GetCommit(rd.HardState) == uint64_t(b->N + 1)) {
        co_await eo_defer_run_co;
        co_return;
      }
    }
    co_await eo_defer_run_co;
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
  co_return;
}

} // namespace go_etcd_io_raft_v3
