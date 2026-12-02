// Copyright (c) 2022 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#include <eo/math/rand.h>
#include <eo/panic.h>

#include <random>

namespace eo::math::rand {

thread_local std::mt19937 rng = []() {
  std::mt19937 rng(std::random_device{}());
  rng.discard(700000);
  return rng;
}();

namespace {

  auto next64() -> uint64_t {
    auto high = static_cast<uint64_t>(rng());
    return high << 32 | static_cast<uint64_t>(rng());
  }

} // namespace

auto Int63() -> int64_t {
  return static_cast<int64_t>(next64() >> 1);
}

auto Int() -> int64_t {
  return Int63();
}

auto Intn(int64_t n) -> int64_t {
  if (n <= 0) {
    panic("invalid argument to Intn");
  }
  return std::uniform_int_distribution<int64_t>(0, n - 1)(rng);
}

auto Int63n(int64_t n) -> int64_t {
  if (n <= 0) {
    panic("invalid argument to Int63n");
  }
  return std::uniform_int_distribution<int64_t>(0, n - 1)(rng);
}

// A multiple of 2^-53 in [0, 1), so 1 is never returned, as Go's Float64 guarantees.
auto Float64() -> double {
  return static_cast<double>(next64() >> 11) * 0x1.0p-53;
}

} // namespace eo::math::rand
