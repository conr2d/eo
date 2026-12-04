// Copyright (c) 2022 Jeeyong Um
// SPDX-License-Identifier: MIT
//
#pragma once

#include <eo/core.h>
#include <eo/interface.h>
#include <eo/ptr.h>
#include <eo/slice.h>

#include <array>
#include <cstdint>
#include <string_view>
#include <tuple>

namespace eo::math::rand {

// Go's top-level functions of math/rand, which use a source seeded at random, as Go's do since Go
// 1.20, so their sequence is not Go's.
auto Int63() -> int64_t;

auto Int() -> int64_t;

auto Intn(int64_t n) -> int64_t;

auto Int63n(int64_t n) -> int64_t;

auto Float64() -> double;

struct Source;
struct Source64;

// Go's rand.Source.
struct Source : eo::interface<Source> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "rand.Source";

  auto Int63() const -> int64_t;
  void Seed(int64_t seed) const;

  using _eo_methods = eo::methods<eo::method<&Source::Int63, "Int63">, eo::method<&Source::Seed, "Seed">>;
};

// Go's rand.Source64.
struct Source64 : eo::interface<Source64> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "rand.Source64";

  auto Int63() const -> int64_t;
  void Seed(int64_t seed) const;
  auto Uint64() const -> uint64_t;

  using _eo_methods = eo::methods<eo::method<&Source64::Int63, "Int63">,
    eo::method<&Source64::Seed, "Seed">,
    eo::method<&Source64::Uint64, "Uint64">>;
};

inline auto Source::Int63() const -> int64_t {
  return _eo_call<&Source::Int63>();
}

inline void Source::Seed(int64_t seed) const {
  return _eo_call<&Source::Seed>(seed);
}

inline auto Source64::Int63() const -> int64_t {
  return _eo_call<&Source64::Int63>();
}

inline void Source64::Seed(int64_t seed) const {
  return _eo_call<&Source64::Seed>(seed);
}

inline auto Source64::Uint64() const -> uint64_t {
  return _eo_call<&Source64::Uint64>();
}

namespace detail {

  inline constexpr int64_t rngLen = 607;
  inline constexpr int64_t rngTap = 273;

} // namespace detail

// Go's rand.rngSource, the additive lagged Fibonacci generator of Go's rng.go, which NewSource
// returns. It gives Go's sequence for every seed.
struct rngSource {
  static constexpr std::string_view _eo_name = "rand.rngSource";

  int64_t tap{}; // index into vec
  int64_t feed{}; // index into vec
  std::array<int64_t, detail::rngLen> vec{}; // current feedback register

  auto operator==(const rngSource&) const -> bool = default;

  static void Seed(ptr<rngSource> rng, int64_t seed);
  static auto Int63(ptr<rngSource> rng) -> int64_t;
  static auto Uint64(ptr<rngSource> rng) -> uint64_t;

  using _eo_methods = eo::methods<eo::method<&rngSource::Seed, "Seed">,
    eo::method<&rngSource::Int63, "Int63">,
    eo::method<&rngSource::Uint64, "Uint64">>;
};

// Go's rand.Rand. Its methods are static members that take the *Rand as their first parameter, as
// for a translated type: r.Intn(n) is rand::Rand::Intn(r, n).
struct Rand {
  static constexpr std::string_view _eo_name = "rand.Rand";

  Source src{};
  Source64 s64{}; // non-nil if src is source64

  // readVal contains remainder of 63-bit integer used for bytes
  // generation during most recent Read call.
  // It is saved so next Read call can start where the previous
  // one finished.
  int64_t readVal{};
  // readPos indicates the number of low-order bytes of readVal
  // that are still valid.
  int8_t readPos{};

  auto operator==(const Rand&) const -> bool = default;

  static void Seed(ptr<Rand> r, int64_t seed);
  static auto Int63(ptr<Rand> r) -> int64_t;
  static auto Uint32(ptr<Rand> r) -> uint32_t;
  static auto Uint64(ptr<Rand> r) -> uint64_t;
  static auto Int31(ptr<Rand> r) -> int32_t;
  static auto Int(ptr<Rand> r) -> int64_t;
  static auto Int63n(ptr<Rand> r, int64_t n) -> int64_t;
  static auto Int31n(ptr<Rand> r, int32_t n) -> int32_t;
  static auto Intn(ptr<Rand> r, int64_t n) -> int64_t;
  static auto Float64(ptr<Rand> r) -> double;
  static auto Float32(ptr<Rand> r) -> float;
  static auto Perm(ptr<Rand> r, int64_t n) -> slice<int64_t>;
  static auto Read(ptr<Rand> r, slice<uint8_t> p) -> std::tuple<int64_t, error>;

  using _eo_methods = eo::methods<eo::method<&Rand::Seed, "Seed">,
    eo::method<&Rand::Int63, "Int63">,
    eo::method<&Rand::Uint32, "Uint32">,
    eo::method<&Rand::Uint64, "Uint64">,
    eo::method<&Rand::Int31, "Int31">,
    eo::method<&Rand::Int, "Int">,
    eo::method<&Rand::Int63n, "Int63n">,
    eo::method<&Rand::Int31n, "Int31n">,
    eo::method<&Rand::Intn, "Intn">,
    eo::method<&Rand::Float64, "Float64">,
    eo::method<&Rand::Float32, "Float32">,
    eo::method<&Rand::Perm, "Perm">,
    eo::method<&Rand::Read, "Read">>;
};

// Go's rand.NewSource: a Source seeded with seed, which gives Go's sequence for it.
auto NewSource(int64_t seed) -> Source;

// Go's rand.New.
auto New(Source src) -> ptr<Rand>;

} // namespace eo::math::rand
