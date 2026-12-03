// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#pragma once
#include <eo/array.h>
#include <eo/bounds.h>
#include <eo/utf8.h>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

// Go strings are std::string. A Go string is immutable, so copying a std::string is observably the
// same as sharing Go's bytes. These functions translate the operations whose C++ form would differ:
// a byte count of the translated int type, checked indexing that yields a byte, checked slicing,
// and the conversion of an integer to the UTF-8 encoding of a rune.

// The ordinary literal encoding and the source encoding must both be UTF-8, so that "\u00e9" and a
// literal é are Go's bytes.
static_assert(sizeof("\u00e9") == 3 && static_cast<unsigned char>("\u00e9"[0]) == 0xc3 &&
    static_cast<unsigned char>("\u00e9"[1]) == 0xa9,
  "Eo requires UTF-8 as the ordinary literal encoding");
static_assert(sizeof("é") == 3 && static_cast<unsigned char>("é"[0]) == 0xc3 &&
    static_cast<unsigned char>("é"[1]) == 0xa9,
  "Eo requires UTF-8 source files");

namespace eo {

// Defined in <eo/slice.h>, <eo/map.h>, <eo/ptr.h>, and <eo/chan.h>. len and indexing take strings,
// slices, and arrays, and len also takes maps, pointers to arrays, and channels.
template<typename T>
class slice;

template<typename T>
class chan;

template<typename T>
class ptr;

template<typename K, typename V>
class map;

// Go string literals translate to "..."s.
using namespace std::string_literals;

// The helpers are function objects, not function templates. A translation calls them qualified, as
// eo::at(s, i), and a Go function of the same name keeps its spelling. If both were functions, overload
// resolution would silently pick whichever matched better, in either direction. An unqualified call
// that finds both an object and a function is ambiguous, so the collision fails to compile instead.
namespace detail {

  struct len_fn {
    auto operator()(const std::string& s) const -> int64_t {
      return static_cast<int64_t>(s.size());
    }

    template<typename T>
    auto operator()(const slice<T>& s) const -> int64_t {
      return s.size();
    }

    template<typename K, typename V>
    auto operator()(const map<K, V>& m) const -> int64_t {
      return m.size();
    }

    // len(ch): the number of buffered values, 0 for a nil channel and for the channel of a timer or a
    // ticker.
    template<typename T>
    auto operator()(const chan<T>& ch) const -> int64_t {
      return ch.length();
    }

    // len(a) of an array, and len(p) of a pointer to an array, which is the array's length even when
    // p is nil, as Go's constant len is.
    template<go_array A>
    auto operator()(const A&) const -> int64_t {
      return array_length<A>;
    }

    template<go_array A>
    auto operator()(const ptr<A>&) const -> int64_t {
      return array_length<A>;
    }
  };

  struct at_fn {
    // s[i] of a string: a copy of the byte.
    template<go_integer I>
    auto operator()(const std::string& s, I i) const -> uint8_t {
      check_index(i, s.size());
      return static_cast<uint8_t>(s[static_cast<std::size_t>(i)]);
    }

    // s[i] of a slice: the element itself, in the shared backing array, which can be assigned.
    template<typename T, go_integer I>
    auto operator()(const slice<T>& s, I i) const -> T& {
      check_index(i, s.size());
      return s.data()[i];
    }

    // a[i] of an array: the element itself, which can be assigned when a can, or a copy of it when a
    // is a value that is not a variable, such as a call's result. p[i] of a pointer to an array is
    // eo::at(*p, i), which checks p for nil before it checks i, as Go does.
    template<typename T, std::size_t N, go_integer I>
    auto operator()(std::array<T, N>& a, I i) const -> T& {
      check_index(i, N);
      return a[static_cast<std::size_t>(i)];
    }

    template<typename T, std::size_t N, go_integer I>
    auto operator()(const std::array<T, N>& a, I i) const -> const T& {
      check_index(i, N);
      return a[static_cast<std::size_t>(i)];
    }

    template<typename T, std::size_t N, go_integer I>
    auto operator()(std::array<T, N>&& a, I i) const -> T {
      check_index(i, N);
      return std::move(a[static_cast<std::size_t>(i)]);
    }
  };

  struct substr_fn {
    // s[low:high]
    template<go_integer L, go_integer H>
    auto operator()(const std::string& s, L low, H high) const -> std::string {
      check_slice(low, high, s.size());
      auto begin = static_cast<std::size_t>(low);
      return s.substr(begin, static_cast<std::size_t>(high) - begin);
    }

    // s[low:]
    template<go_integer L>
    auto operator()(const std::string& s, L low) const -> std::string {
      return (*this)(s, low, s.size());
    }
  };

  // string(r) for a value r of any integer type: the UTF-8 encoding of r, or of U+FFFD when r is not a
  // valid code point, as Go converts it.
  struct string_from_rune_fn {
    template<go_integer I>
    auto operator()(I r) const -> std::string {
      auto out = std::string{};
      append_rune(out, r);
      return out;
    }
  };

} // namespace detail

inline constexpr detail::len_fn len{};
inline constexpr detail::at_fn at{};
inline constexpr detail::substr_fn substr{};
inline constexpr detail::string_from_rune_fn string_from_rune{};

} // namespace eo
