// The main function of the test binary of package rafttest, as go test generates it in _testmain.go:
// the tests and benchmarks of the test files that are translated, in the order of their files and
// then of their source.
#include "go.etcd.io/raft/v3/rafttest/package_test.h"

#include <eo/os.h>

namespace rafttest = ::go_etcd_io_raft_v3_rafttest;

// The initialization of every translated package that the test binary imports, in Go's order.
// Package rafttest has no package-level variables, so it has no eo_init.
func<> eo_init() {
  co_await go_etcd_io_raft_v3_quorum::eo_init();
  co_await go_etcd_io_raft_v3_raftpb::eo_init();
  co_await go_etcd_io_raft_v3_tracker::eo_init();
  co_await go_etcd_io_raft_v3_confchange::eo_init();
  co_await go_etcd_io_raft_v3::eo_init();
}

func<> eo_main() {
  auto tests = slice<testing::InternalTest>::of({
    // network_test.go
    testing::InternalTest{"TestNetworkDrop"s, rafttest::TestNetworkDrop},
    testing::InternalTest{"TestNetworkDelay"s, rafttest::TestNetworkDelay},
    // node_test.go
    testing::InternalTest{"TestBasicProgress"s, rafttest::TestBasicProgress},
    testing::InternalTest{"TestRestart"s, rafttest::TestRestart},
    testing::InternalTest{"TestPause"s, rafttest::TestPause},
  });
  auto benchmarks = slice<testing::InternalBenchmark>::of({
    // node_bench_test.go
    testing::InternalBenchmark{"BenchmarkProposal3Nodes"s, rafttest::BenchmarkProposal3Nodes},
  });
  testing::testdeps::ImportPath = "go.etcd.io/raft/v3/rafttest"s;
  auto m = testing::MainStart(tests, benchmarks);
  auto _eo_call_0 = co_await testing::M::Run(m);
  os::Exit(_eo_call_0);
}
