//@L network_test.go:1
#include "go.etcd.io/raft/v3/rafttest/package_test.h"

namespace go_etcd_io_raft_v3_rafttest {

auto TestNetworkDrop(ptr<testing::T> t) -> func<> {
  // drop around 10% messages
  auto sent = int64_t{1000};
  auto droprate = double{0.1};
  auto nt = newRaftNetwork(slice<uint64_t>::of({1, 2}));
  co_await raftNetwork::drop(nt, 1, 2, droprate);
  for (auto i = int64_t{0}; i < sent; i++) {
    co_await raftNetwork::send(nt,
      New<raftpb::Message>(raftpb::Message{.To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{1})}));
  }

  auto c = co_await raftNetwork::recvFrom(nt, 2);

  auto received = int64_t{0};
  auto done = false;
  while (!done) {
    switch (auto select = Select{*c}; select.try_index()) {
    case 0: {
      received++;
      break;
    }
    default: {
      done = true;
      break;
    }
    }
  }

  auto drop = sent - received;
  assert::LessOrEqual(t, drop, int64_t((droprate + 0.1) * double(sent)), nullptr);
  assert::GreaterOrEqual(t, drop, int64_t((droprate - 0.1) * double(sent)), nullptr);
  co_return;
}

auto TestNetworkDelay(ptr<testing::T> t) -> func<> {
  auto sent = int64_t{1000};
  auto delay = time::Millisecond;
  auto delayrate = double{0.1};
  auto nt = newRaftNetwork(slice<uint64_t>::of({1, 2}));

  co_await raftNetwork::delay(nt, 1, 2, delay, delayrate);
  time::Duration total{};
  for (auto i = int64_t{0}; i < sent; i++) {
    auto s = time::Now();
    co_await raftNetwork::send(nt,
      New<raftpb::Message>(raftpb::Message{.To = New<uint64_t>(uint64_t{2}), .From = New<uint64_t>(uint64_t{1})}));
    total += time::Since(s);
  }

  auto w = time::Duration(double(sent) * delayrate / 2) * delay;
  // there is some overhead in the send call since it generates random numbers.
  assert::GreaterOrEqual(t, total, w, nullptr);
  co_return;
}

} // namespace go_etcd_io_raft_v3_rafttest
