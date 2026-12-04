// The main function of the test binary of package raftpb, as go test generates it in _testmain.go: the
// tests of the test files that are translated, in the order of their files and then of their source.
// TestProtoMemorySizes of raft_test.go is left out (see raft/raftpb/raft_test.cpp).
#include "go.etcd.io/raft/v3/raftpb/package_test.h"

#include <eo/os.h>

namespace raftpb = ::go_etcd_io_raft_v3_raftpb;

// The initialization of every translated package that the test binary imports, in Go's order.
func<> eo_init() {
  co_await raftpb::eo_init();
}

func<> eo_main() {
  auto tests = slice<testing::InternalTest>::of({
    // confchange_test.go
    testing::InternalTest{"TestLeaveJoint"s, raftpb::TestLeaveJoint},
    // confstate_test.go
    testing::InternalTest{"TestConfState_Equivalent"s, raftpb::TestConfState_Equivalent},
  });
  testing::testdeps::ImportPath = "go.etcd.io/raft/v3/raftpb"s;
  auto m = testing::MainStart(tests);
  auto _eo_call_0 = co_await testing::M::Run(m);
  os::Exit(_eo_call_0);
}
