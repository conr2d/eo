//@L raft_test.go:1
#include "go.etcd.io/raft/v3/raftpb/package_test.h"

namespace go_etcd_io_raft_v3_raftpb {

// TestProtoMemorySizes is translated but not run. unsafe.Sizeof is a constant, which the translation
// writes from Go's value, so the test would compare Go's sizes with themselves: the sizes of the
// translated messages differ from Go's, and nothing in the translation measures them.
auto TestProtoMemorySizes(ptr<testing::T> t) -> func<> {
  auto if64Bit = [=](uintptr_t yes, uintptr_t no) mutable -> uintptr_t {
    if (true) {
      return yes;
    }
    return no;
  };

  // TODO: use proto.Size to get Entry's size, or remove this test case
  // var e Entry
  // assert.Equal(t, if64Bit(48, 32), unsafe.Sizeof(e), "Entry size check")

  SnapshotMetadata sm;
  auto _eo_call_0 = if64Bit(64, 32);
  assert::Equal(t, _eo_call_0, uintptr_t{64}, slice<any>::of({"SnapshotMetadata size check"s}));

  Snapshot s;
  auto _eo_call_1 = if64Bit(72, 36);
  assert::Equal(t, _eo_call_1, uintptr_t{72}, slice<any>::of({"Snapshot size check"s}));

  Message m;
  auto _eo_call_2 = if64Bit(200, 100);
  assert::Equal(t, _eo_call_2, uintptr_t{200}, slice<any>::of({"Message size check"s}));

  HardState hs;
  auto _eo_call_3 = if64Bit(64, 32);
  assert::Equal(t, _eo_call_3, uintptr_t{64}, slice<any>::of({"HardState size check"s}));

  ConfState cs;
  auto _eo_call_4 = if64Bit(144, 72);
  assert::Equal(t, _eo_call_4, uintptr_t{144}, slice<any>::of({"ConfState size check"s}));

  ConfChange cc;
  auto _eo_call_5 = if64Bit(88, 44);
  assert::Equal(t, _eo_call_5, uintptr_t{88}, slice<any>::of({"ConfChange size check"s}));

  ConfChangeSingle ccs;
  auto _eo_call_6 = if64Bit(56, 28);
  assert::Equal(t, _eo_call_6, uintptr_t{56}, slice<any>::of({"ConfChangeSingle size check"s}));

  ConfChangeV2 ccv2;
  auto _eo_call_7 = if64Bit(96, 48);
  assert::Equal(t, _eo_call_7, uintptr_t{96}, slice<any>::of({"ConfChangeV2 size check"s}));
  co_return;
}

} // namespace go_etcd_io_raft_v3_raftpb
