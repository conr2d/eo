// The main function of the test binary of package quorum, as go test generates it in _testmain.go: the
// tests and benchmarks of the test files that are translated, in the order of their files and then of
// their source.
#include "go.etcd.io/raft/v3/quorum/package_test.h"

#include <eo/os.h>

namespace quorum = ::go_etcd_io_raft_v3_quorum;

// The initialization of every translated package that the test binary imports, in Go's order.
func<> eo_init() {
  co_await quorum::eo_init();
}

func<> eo_main() {
  auto tests = slice<testing::InternalTest>::of({
    // majority_test.go
    testing::InternalTest{"TestDescribe"s, quorum::TestDescribe},
    // quick_test.go
    testing::InternalTest{"TestQuick"s, quorum::TestQuick},
  });
  auto benchmarks = slice<testing::InternalBenchmark>::of({
    // bench_test.go
    testing::InternalBenchmark{"BenchmarkMajorityConfig_CommittedIndex"s,
      quorum::BenchmarkMajorityConfig_CommittedIndex},
  });
  testing::testdeps::ImportPath = "go.etcd.io/raft/v3/quorum"s;
  auto m = testing::MainStart(tests, benchmarks);
  auto _eo_call_0 = co_await testing::M::Run(m);
  os::Exit(_eo_call_0);
}
