// Copyright (c) 2022 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#pragma once

#include <eo/core.h>

#include <cstdint>

namespace eo::math::rand {

// Go's top-level functions of math/rand, which use a source seeded at random, as Go's do since Go
// 1.20, so their sequence is not Go's.
auto Int63() -> int64_t;

auto Int() -> int64_t;

auto Intn(int64_t n) -> int64_t;

auto Int63n(int64_t n) -> int64_t;

auto Float64() -> double;

} // namespace eo::math::rand
