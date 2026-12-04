// The main function of the test binary of package tracker, as go test generates it in _testmain.go: the
// tests of the test files that are translated, in the order of their files and then of their source.
#include "go.etcd.io/raft/v3/tracker/package_test.h"

#include <eo/os.h>

namespace tracker = ::go_etcd_io_raft_v3_tracker;

// The initialization of every translated package that the test binary imports, in Go's order.
func<> eo_init() {
  co_await go_etcd_io_raft_v3_quorum::eo_init();
  co_await go_etcd_io_raft_v3_raftpb::eo_init();
  co_await tracker::eo_init();
}

func<> eo_main() {
  auto tests = slice<testing::InternalTest>::of({
    // inflights_test.go
    testing::InternalTest{"TestInflightsAdd"s, tracker::TestInflightsAdd},
    testing::InternalTest{"TestInflightFreeTo"s, tracker::TestInflightFreeTo},
    testing::InternalTest{"TestInflightsFull"s, tracker::TestInflightsFull},
    testing::InternalTest{"TestInflightsReset"s, tracker::TestInflightsReset},
    // progress_test.go
    testing::InternalTest{"TestProgressString"s, tracker::TestProgressString},
    testing::InternalTest{"TestProgressIsPaused"s, tracker::TestProgressIsPaused},
    testing::InternalTest{"TestProgressResume"s, tracker::TestProgressResume},
    testing::InternalTest{"TestProgressBecomeProbe"s, tracker::TestProgressBecomeProbe},
    testing::InternalTest{"TestProgressBecomeReplicate"s, tracker::TestProgressBecomeReplicate},
    testing::InternalTest{"TestProgressBecomeSnapshot"s, tracker::TestProgressBecomeSnapshot},
    testing::InternalTest{"TestProgressUpdate"s, tracker::TestProgressUpdate},
    testing::InternalTest{"TestProgressMaybeDecr"s, tracker::TestProgressMaybeDecr},
  });
  testing::testdeps::ImportPath = "go.etcd.io/raft/v3/tracker"s;
  auto m = testing::MainStart(tests);
  auto _eo_call_0 = co_await testing::M::Run(m);
  os::Exit(_eo_call_0);
}
