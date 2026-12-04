#pragma once

// The declarations of the test files of package confchange, the _test.go files of
// upstream/raft/confchange that are in package confchange. Go compiles them into the package for go
// test, so they see its unexported names.

#include "go.etcd.io/raft/v3/confchange/package.h"

#include <eo/math/rand.h>
#include <eo/reflect.h>
#include <eo/slices.h>
#include <eo/testing.h>
#include <eo/testing/quick.h>

#include "github.com/stretchr/testify/assert/package.h"
#include "github.com/stretchr/testify/require/package.h"

namespace go_etcd_io_raft_v3_confchange {

namespace assert = ::github_com_stretchr_testify_assert;
namespace require = ::github_com_stretchr_testify_require;

struct confChanges;
struct initialChanges;
struct rndConfChange;

struct confChanges : eo::defined<confChanges, slice<ptr<pb::ConfChangeSingle>>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "confchange.confChanges";

  static auto Generate(confChanges _eo_receiver, ptr<math::rand::Rand> rand, int64_t _eo_arg_1) -> reflect::Value;

  using _eo_methods = eo::methods<eo::method<&confChanges::Generate, "Generate">>;
};

struct initialChanges : eo::defined<initialChanges, slice<ptr<pb::ConfChangeSingle>>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "confchange.initialChanges";

  static auto Generate(initialChanges _eo_receiver, ptr<math::rand::Rand> rand, int64_t _eo_arg_1) -> reflect::Value;

  using _eo_methods = eo::methods<eo::method<&initialChanges::Generate, "Generate">>;
};

struct rndConfChange : eo::defined<rndConfChange, pb::ConfState> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "confchange.rndConfChange";

  // Generate creates a random (valid) ConfState for use with quickcheck.
  static auto Generate(
    ptr<rndConfChange> _eo_receiver, ptr<math::rand::Rand> rand, int64_t _eo_arg_1) -> reflect::Value;

  using _eo_methods = eo::methods<eo::method<&rndConfChange::Generate, "Generate">>;
};

// quick_test.go
auto TestConfChangeQuick(ptr<testing::T> t) -> func<>;
auto genCC(fn<int64_t()> num, fn<uint64_t()> id, fn<pb::ConfChangeType()> typ) -> slice<ptr<pb::ConfChangeSingle>>;

// restore_test.go
auto TestRestore(ptr<testing::T> t) -> func<>;

} // namespace go_etcd_io_raft_v3_confchange
