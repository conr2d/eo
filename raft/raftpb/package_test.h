#pragma once

// The declarations of the test files of package raftpb, the _test.go files of upstream/raft/raftpb
// that are in package raftpb. Go compiles them into the package for go test, so they see its
// unexported names.

#include "go.etcd.io/raft/v3/raftpb/package.h"

#include <eo/reflect.h>
#include <eo/testing.h>

#include "github.com/stretchr/testify/assert/package.h"
#include "github.com/stretchr/testify/require/package.h"

namespace go_etcd_io_raft_v3_raftpb {

namespace assert = ::github_com_stretchr_testify_assert;
namespace require = ::github_com_stretchr_testify_require;

// confchange_test.go
auto TestLeaveJoint(ptr<testing::T> t) -> func<>;

// confstate_test.go
auto TestConfState_Equivalent(ptr<testing::T> t) -> func<>;

// raft_test.go
auto TestProtoMemorySizes(ptr<testing::T> t) -> func<>;

} // namespace go_etcd_io_raft_v3_raftpb
