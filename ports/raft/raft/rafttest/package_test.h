#pragma once

// The declarations of the test files of package rafttest, the _test.go files of upstream/raft/rafttest
// that are in package rafttest. Go compiles them into the package for go test, so they see its
// unexported names.

#include "go.etcd.io/raft/v3/rafttest/package.h"

#include <eo/testing.h>

#include "github.com/stretchr/testify/assert/package.h"

namespace go_etcd_io_raft_v3_rafttest {

namespace assert = ::github_com_stretchr_testify_assert;

// network_test.go
auto TestNetworkDrop(ptr<testing::T> t) -> func<>;
auto TestNetworkDelay(ptr<testing::T> t) -> func<>;

// node_bench_test.go
auto BenchmarkProposal3Nodes(ptr<testing::B> b) -> func<>;

// node_test.go
auto TestBasicProgress(ptr<testing::T> t) -> func<>;
auto TestRestart(ptr<testing::T> t) -> func<>;
auto TestPause(ptr<testing::T> t) -> func<>;
auto waitLeader(slice<ptr<node>> ns) -> func<int64_t>;
auto waitCommitConverge(slice<ptr<node>> ns, uint64_t target) -> func<bool>;

} // namespace go_etcd_io_raft_v3_rafttest
