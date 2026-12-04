//@L node_test.go:1
#include "go.etcd.io/raft/v3/rafttest/package_test.h"

namespace go_etcd_io_raft_v3_rafttest {

auto TestBasicProgress(ptr<testing::T> t) -> func<> {
  auto peers = slice<raft::Peer>::of({raft::Peer{.ID = 1, .Context = nullptr},
    raft::Peer{.ID = 2, .Context = nullptr},
    raft::Peer{.ID = 3, .Context = nullptr},
    raft::Peer{.ID = 4, .Context = nullptr},
    raft::Peer{.ID = 5, .Context = nullptr}});
  auto nt = newRaftNetwork(slice<uint64_t>::of({1, 2, 3, 4, 5}));

  auto nodes = eo::make_slice<ptr<node>>(0);

  for (auto i = int64_t{1}; i <= 5; i++) {
    auto n = co_await startNode(uint64_t(i), peers, raftNetwork::nodeNetwork(nt, uint64_t(i)));
    nodes = eo::append(nodes, {n});
  }

  co_await waitLeader(nodes);

  for (auto i = int64_t{0}; i < 100; i++) {
    auto _eo_call_0 = testing::T::Context(t);
    co_await eo::at(nodes, 0)->Node.Propose(_eo_call_0, eo::bytes_from_string("somedata"s));
  }

  assert::True(t, co_await waitCommitConverge(nodes, 100), nullptr);

  for (auto [_eo_range_key, n] : eo::range(nodes)) {
    co_await node::stop(n);
  }
}

auto TestRestart(ptr<testing::T> t) -> func<> {
  auto peers = slice<raft::Peer>::of({raft::Peer{.ID = 1, .Context = nullptr},
    raft::Peer{.ID = 2, .Context = nullptr},
    raft::Peer{.ID = 3, .Context = nullptr},
    raft::Peer{.ID = 4, .Context = nullptr},
    raft::Peer{.ID = 5, .Context = nullptr}});
  auto nt = newRaftNetwork(slice<uint64_t>::of({1, 2, 3, 4, 5}));

  auto nodes = eo::make_slice<ptr<node>>(0);

  for (auto i = int64_t{1}; i <= 5; i++) {
    auto n = co_await startNode(uint64_t(i), peers, raftNetwork::nodeNetwork(nt, uint64_t(i)));
    nodes = eo::append(nodes, {n});
  }

  auto l = co_await waitLeader(nodes);
  auto k1 = (l + 1) % 5;
  auto k2 = (l + 2) % 5;

  for (auto i = int64_t{0}; i < 30; i++) {
    auto _eo_call_0 = testing::T::Context(t);
    co_await eo::at(nodes, l)->Node.Propose(_eo_call_0, eo::bytes_from_string("somedata"s));
  }
  co_await node::stop(eo::at(nodes, k1));
  for (auto i = int64_t{0}; i < 30; i++) {
    auto _eo_call_1 = testing::T::Context(t);
    co_await eo::at(nodes, (l + 3) % 5)->Node.Propose(_eo_call_1, eo::bytes_from_string("somedata"s));
  }
  co_await node::stop(eo::at(nodes, k2));
  for (auto i = int64_t{0}; i < 30; i++) {
    auto _eo_call_2 = testing::T::Context(t);
    co_await eo::at(nodes, (l + 4) % 5)->Node.Propose(_eo_call_2, eo::bytes_from_string("somedata"s));
  }
  co_await node::restart(eo::at(nodes, k2));
  for (auto i = int64_t{0}; i < 30; i++) {
    auto _eo_call_3 = testing::T::Context(t);
    co_await eo::at(nodes, l)->Node.Propose(_eo_call_3, eo::bytes_from_string("somedata"s));
  }
  co_await node::restart(eo::at(nodes, k1));

  assert::True(t, co_await waitCommitConverge(nodes, 120), nullptr);

  for (auto [_eo_range_key, n] : eo::range(nodes)) {
    co_await node::stop(n);
  }
}

auto TestPause(ptr<testing::T> t) -> func<> {
  auto peers = slice<raft::Peer>::of({raft::Peer{.ID = 1, .Context = nullptr},
    raft::Peer{.ID = 2, .Context = nullptr},
    raft::Peer{.ID = 3, .Context = nullptr},
    raft::Peer{.ID = 4, .Context = nullptr},
    raft::Peer{.ID = 5, .Context = nullptr}});
  auto nt = newRaftNetwork(slice<uint64_t>::of({1, 2, 3, 4, 5}));

  auto nodes = eo::make_slice<ptr<node>>(0);

  for (auto i = int64_t{1}; i <= 5; i++) {
    auto n = co_await startNode(uint64_t(i), peers, raftNetwork::nodeNetwork(nt, uint64_t(i)));
    nodes = eo::append(nodes, {n});
  }

  co_await waitLeader(nodes);

  for (auto i = int64_t{0}; i < 30; i++) {
    auto _eo_call_0 = testing::T::Context(t);
    co_await eo::at(nodes, 0)->Node.Propose(_eo_call_0, eo::bytes_from_string("somedata"s));
  }
  co_await node::pause(eo::at(nodes, 1));
  for (auto i = int64_t{0}; i < 30; i++) {
    auto _eo_call_1 = testing::T::Context(t);
    co_await eo::at(nodes, 0)->Node.Propose(_eo_call_1, eo::bytes_from_string("somedata"s));
  }
  co_await node::pause(eo::at(nodes, 2));
  for (auto i = int64_t{0}; i < 30; i++) {
    auto _eo_call_2 = testing::T::Context(t);
    co_await eo::at(nodes, 0)->Node.Propose(_eo_call_2, eo::bytes_from_string("somedata"s));
  }
  co_await node::resume(eo::at(nodes, 2));
  for (auto i = int64_t{0}; i < 30; i++) {
    auto _eo_call_3 = testing::T::Context(t);
    co_await eo::at(nodes, 0)->Node.Propose(_eo_call_3, eo::bytes_from_string("somedata"s));
  }
  co_await node::resume(eo::at(nodes, 1));

  assert::True(t, co_await waitCommitConverge(nodes, 120), nullptr);

  for (auto [_eo_range_key, n] : eo::range(nodes)) {
    co_await node::stop(n);
  }
}

auto waitLeader(slice<ptr<node>> ns) -> func<int64_t> {
  map<uint64_t, eo::empty_struct> l;
  auto lindex = int64_t{-1};

  for (;;) {
    l = eo::make_map<uint64_t, eo::empty_struct>();

    for (auto [i, n] : eo::range(ns)) {
      auto lead = (co_await n->Node.Status()).BasicStatus.SoftState.Lead;
      if (lead != 0) {
        eo::map_entry(l, lead) = eo::empty_struct{};
        if (n->id == lead) {
          lindex = i;
        }
      }
    }

    if (eo::len(l) == 1 && lindex != -1) {
      co_return lindex;
    }
  }
}

auto waitCommitConverge(slice<ptr<node>> ns, uint64_t target) -> func<bool> {
  map<uint64_t, eo::empty_struct> c;

  for (auto i = int64_t{0}; i < 50; i++) {
    c = eo::make_map<uint64_t, eo::empty_struct>();
    int64_t good{};

    for (auto [_eo_range_key, n] : eo::range(ns)) {
      auto hs = (co_await n->Node.Status()).BasicStatus.HardState;
      auto commit = raftpb::HardState::GetCommit(hs);
      eo::map_entry(c, commit) = eo::empty_struct{};
      if (commit > target) {
        good++;
      }
    }

    if (eo::len(c) == 1 && good == eo::len(ns)) {
      co_return true;
    }
    co_await time::Sleep(time::Duration{100000000});
  }

  co_return false;
}

} // namespace go_etcd_io_raft_v3_rafttest
