// The main function of the test binary of package confchange, as go test generates it in
// _testmain.go: the tests of the test files that are translated, in the order of their files and then
// of their source.
#include "go.etcd.io/raft/v3/confchange/package_test.h"

#include <eo/os.h>

namespace confchange = ::go_etcd_io_raft_v3_confchange;

// The initialization of every translated package that the test binary imports, in Go's order.
func<> eo_init() {
  co_await go_etcd_io_raft_v3_quorum::eo_init();
  co_await go_etcd_io_raft_v3_raftpb::eo_init();
  co_await go_etcd_io_raft_v3_tracker::eo_init();
  co_await confchange::eo_init();
}

func<> eo_main() {
  auto tests = slice<testing::InternalTest>::of({
    // quick_test.go
    testing::InternalTest{"TestConfChangeQuick"s, confchange::TestConfChangeQuick},
    // restore_test.go
    testing::InternalTest{"TestRestore"s, confchange::TestRestore},
  });
  testing::testdeps::ImportPath = "go.etcd.io/raft/v3/confchange"s;
  auto m = testing::MainStart(tests);
  auto _eo_call_0 = co_await testing::M::Run(m);
  os::Exit(_eo_call_0);
}
