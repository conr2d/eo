#pragma once

#include <eo/fmt.h>
#include <eo/os.h>
#include <eo/strings.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

#include "go.etcd.io/raft/v3/quorum/package.h"
#include "go.etcd.io/raft/v3/tracker/package.h"

using namespace eo;

namespace github_com_conr2d_raft_tests_tracker {

namespace _eo_package = ::github_com_conr2d_raft_tests_tracker;
namespace quorum = ::go_etcd_io_raft_v3_quorum;
namespace tracker = ::go_etcd_io_raft_v3_tracker;

struct rng;

// rng is a linear congruential generator, so that Go and C++ see the same inputs.
struct rng {
  static constexpr std::string_view _eo_name = "main.rng";

  uint64_t state{};

  auto operator==(const rng&) const -> bool = default;

  static auto next(ptr<rng> r) -> uint64_t;
  static auto intn(ptr<rng> r, int64_t n) -> int64_t;

  using _eo_methods = eo::methods<eo::method<&rng::next, "next">, eo::method<&rng::intn, "intn">>;
};

inline strings::Builder out{};

inline func<> eo_init() {
  co_return;
}

} // namespace github_com_conr2d_raft_tests_tracker
