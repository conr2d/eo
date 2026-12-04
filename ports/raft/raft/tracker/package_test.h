#pragma once

// The declarations of the test files of package tracker, the _test.go files of upstream/raft/tracker
// that are in package tracker. Go compiles them into the package for go test, so they see its
// unexported names.

#include "go.etcd.io/raft/v3/tracker/package.h"

#include <eo/testing.h>

#include "github.com/stretchr/testify/assert/package.h"
#include "github.com/stretchr/testify/require/package.h"

namespace go_etcd_io_raft_v3_tracker {

namespace assert = ::github_com_stretchr_testify_assert;
namespace require = ::github_com_stretchr_testify_require;

// inflights_test.go
auto TestInflightsAdd(ptr<testing::T> t) -> func<>;
auto TestInflightFreeTo(ptr<testing::T> t) -> func<>;
auto TestInflightsFull(ptr<testing::T> t) -> func<>;
auto TestInflightsReset(ptr<testing::T> t) -> func<>;
auto inflightsBuffer(slice<uint64_t> indices, slice<uint64_t> sizes) -> slice<inflight>;

// progress_test.go
auto TestProgressString(ptr<testing::T> t) -> func<>;
auto TestProgressIsPaused(ptr<testing::T> t) -> func<>;
auto TestProgressResume(ptr<testing::T> t) -> func<>;
auto TestProgressBecomeProbe(ptr<testing::T> t) -> func<>;
auto TestProgressBecomeReplicate(ptr<testing::T> t) -> func<>;
auto TestProgressBecomeSnapshot(ptr<testing::T> t) -> func<>;
auto TestProgressUpdate(ptr<testing::T> t) -> func<>;
auto TestProgressMaybeDecr(ptr<testing::T> t) -> func<>;

} // namespace go_etcd_io_raft_v3_tracker
