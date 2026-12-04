#pragma once

// The declarations of the test files of package quorum, the _test.go files of upstream/raft/quorum
// that are in package quorum. Go compiles them into the package for go test, so they see its
// unexported names.

#include "go.etcd.io/raft/v3/quorum/package.h"

#include <eo/math/rand.h>
#include <eo/reflect.h>
#include <eo/testing.h>
#include <eo/testing/quick.h>

#include "github.com/stretchr/testify/require/package.h"

namespace go_etcd_io_raft_v3_quorum {

namespace require = ::github_com_stretchr_testify_require;

struct idxMap;
struct memberMap;

struct idxMap : eo::defined<idxMap, map<uint64_t, Index>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "quorum.idxMap";

  static auto Generate(idxMap _eo_receiver, ptr<math::rand::Rand> rand, int64_t size) -> reflect::Value;

  using _eo_methods = eo::methods<eo::method<&idxMap::Generate, "Generate">>;
};

struct memberMap : eo::defined<memberMap, map<uint64_t, eo::empty_struct>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "quorum.memberMap";

  static auto Generate(memberMap _eo_receiver, ptr<math::rand::Rand> rand, int64_t size) -> reflect::Value;

  using _eo_methods = eo::methods<eo::method<&memberMap::Generate, "Generate">>;
};

// bench_test.go
auto BenchmarkMajorityConfig_CommittedIndex(ptr<testing::B> b) -> func<>;

// majority_test.go
auto TestDescribe(ptr<testing::T> t) -> func<>;

// quick_test.go
// TestQuick uses quickcheck to heuristically assert that the main
// implementation of (MajorityConfig).CommittedIndex agrees with a "dumb"
// alternative version.
auto TestQuick(ptr<testing::T> t) -> func<>;
// smallRandIdxMap returns a reasonably sized map of ids to commit indexes.
auto smallRandIdxMap(ptr<math::rand::Rand> rand, int64_t _eo_arg_1) -> map<uint64_t, Index>;
// This is an alternative implementation of (MajorityConfig).CommittedIndex(l).
auto alternativeMajorityCommittedIndex(MajorityConfig c, AckedIndexer l) -> Index;

} // namespace go_etcd_io_raft_v3_quorum
