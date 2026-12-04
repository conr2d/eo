//@L node_bench_test.go:1
#include "go.etcd.io/raft/v3/rafttest/package_test.h"

namespace go_etcd_io_raft_v3_rafttest {

auto BenchmarkProposal3Nodes(ptr<testing::B> b) -> func<> {
  auto peers = slice<raft::Peer>::of({raft::Peer{.ID = 1, .Context = nullptr},
    raft::Peer{.ID = 2, .Context = nullptr},
    raft::Peer{.ID = 3, .Context = nullptr}});
  auto nt = newRaftNetwork(slice<uint64_t>::of({1, 2, 3}));

  auto nodes = eo::make_slice<ptr<node>>(0);

  for (auto i = int64_t{1}; i <= 3; i++) {
    auto n = co_await startNode(uint64_t(i), peers, raftNetwork::nodeNetwork(nt, uint64_t(i)));
    nodes = eo::append(nodes, {n});
  }
  // get ready and warm up
  co_await time::Sleep(time::Duration{50000000});

  testing::B::ResetTimer(b);
  for (auto i = int64_t{0}; i < b->N; i++) {
    auto _eo_call_0 = testing::B::Context(b);
    co_await eo::at(nodes, 0)->Node.Propose(_eo_call_0, eo::bytes_from_string("somedata"s));
  }

  for (auto [_eo_range_key, n] : eo::range(nodes)) {
    if (raftpb::HardState::GetCommit(n->state) != uint64_t(b->N + 4)) {
      continue;
    }
  }
  testing::B::StopTimer(b);

  for (auto [_eo_range_key, n] : eo::range(nodes)) {
    co_await node::stop(n);
  }
}

} // namespace go_etcd_io_raft_v3_rafttest
