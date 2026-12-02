// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#pragma once
#include <eo/defined.h>

#include <bit>
#include <concepts>
#include <cstdint>
#include <string>
#include <type_traits>

// Go's builtins min and max.
namespace eo {

namespace detail {

  template<typename T>
  struct minmax_underlying {
    using type = T;
  };

  template<defined_type T>
  struct minmax_underlying<T> {
    using type = typename T::_eo_underlying;
  };

  template<typename T>
  using minmax_underlying_t = typename minmax_underlying<T>::type;

  // The types that Go's min and max take: the integer, floating-point, and string types, and the
  // defined types whose underlying type is one of them.
  template<typename T>
  concept minmax_ordered = (std::integral<minmax_underlying_t<T>> && !std::same_as<minmax_underlying_t<T>, bool>) ||
    std::floating_point<minmax_underlying_t<T>> || std::same_as<minmax_underlying_t<T>, std::string>;

  template<typename T>
  auto minmax_value(const T& x) -> decltype(auto) {
    if constexpr (defined_type<T>) {
      return detail::underlying(x);
    } else {
      return (x);
    }
  }

  template<std::floating_point F>
  using float_bits_t = std::conditional_t<sizeof(F) == 4, uint32_t, uint64_t>;

  // Go's runtime.fmin: a NaN if either is a NaN, and -0 if either is -0 and the other is ±0.
  template<std::floating_point F>
  auto fmin(F x, F y) -> F {
    if (y != y || y < x) {
      return y;
    }
    if (x != x || x < y || x != 0) {
      return x;
    }
    using U = float_bits_t<F>;
    return std::bit_cast<F>(static_cast<U>(std::bit_cast<U>(x) | std::bit_cast<U>(y)));
  }

  // Go's runtime.fmax: a NaN if either is a NaN, and +0 if either is +0 and the other is ±0.
  template<std::floating_point F>
  auto fmax(F x, F y) -> F {
    if (y != y || y > x) {
      return y;
    }
    if (x != x || x > y || x != 0) {
      return x;
    }
    using U = float_bits_t<F>;
    return std::bit_cast<F>(static_cast<U>(std::bit_cast<U>(x) & std::bit_cast<U>(y)));
  }

  template<bool Max>
  struct minmax_fn {
    // min(x, y...) and max(x, y...): Go folds the arguments from the left, so the result is the
    // first of the smallest, or largest, arguments.
    template<minmax_ordered T, typename... Ts>
      requires(std::same_as<T, Ts> && ...)
    auto operator()(const T& x, const Ts&... ys) const -> T {
      auto r = x;
      ((r = step(r, ys)), ...);
      return r;
    }

  private:
    template<typename T>
    static auto step(const T& r, const T& a) -> T {
      using U = minmax_underlying_t<T>;
      if constexpr (std::floating_point<U>) {
        auto v = Max ? detail::fmax(minmax_value(r), minmax_value(a)) : detail::fmin(minmax_value(r), minmax_value(a));
        return T(v);
      } else {
        auto less = Max ? minmax_value(r) < minmax_value(a) : minmax_value(a) < minmax_value(r);
        return less ? a : r;
      }
    }
  };

} // namespace detail

inline constexpr detail::minmax_fn<false> min{};
inline constexpr detail::minmax_fn<true> max{};

} // namespace eo
