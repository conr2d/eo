#pragma once

#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/os.h>
#include <eo/slices.h>
#include <eo/strconv.h>
#include <eo/strings.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

#include "github.com/conr2d/raft/tests/datadriven/package.h"
#include "go.etcd.io/raft/v3/confchange/package.h"
#include "go.etcd.io/raft/v3/quorum/package.h"
#include "go.etcd.io/raft/v3/raftpb/package.h"
#include "go.etcd.io/raft/v3/tracker/package.h"

using namespace eo;

namespace github_com_conr2d_raft_tests_confchange {

namespace _eo_package = ::github_com_conr2d_raft_tests_confchange;
namespace datadriven = ::github_com_conr2d_raft_tests_datadriven;
namespace confchange = ::go_etcd_io_raft_v3_confchange;
namespace quorum = ::go_etcd_io_raft_v3_quorum;
namespace pb = ::go_etcd_io_raft_v3_raftpb;
namespace tracker = ::go_etcd_io_raft_v3_tracker;

struct rng;

// rng is a linear congruential generator, so that Go and C++ see the same inputs.
struct rng {
  static constexpr std::string_view _eo_name = "main.rng";

  uint64_t state{};

  auto operator==(const rng&) const -> bool = default;

  static auto next(ptr<rng> r) -> uint64_t;
  static auto intn(ptr<rng> r, int64_t n) -> int64_t;
  // perm returns a permutation of [0, n), as rand.Perm does.
  static auto perm(ptr<rng> r, int64_t n) -> slice<int64_t>;

  using _eo_methods =
    eo::methods<eo::method<&rng::next, "next">, eo::method<&rng::intn, "intn">, eo::method<&rng::perm, "perm">>;
};

inline func<> eo_init() {
  co_return;
}

} // namespace github_com_conr2d_raft_tests_confchange
