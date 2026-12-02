// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#pragma once
#include <eo/cmp.h>
#include <eo/core.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>

// Go's slices package, in part: the functions that ported code has needed so far. Each takes its
// slice as a slice<E>, which a slice of a defined type converts to. A slice<E> result is converted
// back to the defined type, as for eo::append.
namespace eo::slices {

// slices.IndexFunc(s, f): the index of the first element for which f is true, or -1.
template<typename E, typename F>
auto IndexFunc(slice<E> s, F f) -> int64_t {
  for (auto i = int64_t{0}; i < eo::len(s); ++i) {
    if (f(eo::at(s, i))) {
      return i;
    }
  }
  return -1;
}

// slices.Index(s, v): the index of the first element equal to v, or -1.
template<typename E>
auto Index(slice<E> s, const std::type_identity_t<E>& v) -> int64_t {
  return IndexFunc(std::move(s), [&](const E& e) { return v == e; });
}

// slices.ContainsFunc(s, f): whether f is true for some element.
template<typename E, typename F>
auto ContainsFunc(slice<E> s, F f) -> bool {
  return IndexFunc(std::move(s), std::move(f)) >= 0;
}

// slices.Contains(s, v): whether some element equals v.
template<typename E>
auto Contains(slice<E> s, const std::type_identity_t<E>& v) -> bool {
  return Index(std::move(s), v) >= 0;
}

// slices.Equal(s1, s2): whether s1 and s2 have the same length and equal elements, in order. A nil
// slice equals an empty one, and a NaN element equals nothing.
template<typename E>
auto Equal(slice<E> s1, slice<E> s2) -> bool {
  if (eo::len(s1) != eo::len(s2)) {
    return false;
  }
  for (auto i = int64_t{0}; i < eo::len(s1); ++i) {
    if (eo::at(s1, i) != eo::at(s2, i)) {
      return false;
    }
  }
  return true;
}

// slices.EqualFunc(s1, s2, eq): as Equal, with eq comparing each pair of elements, in order.
template<typename E1, typename E2, typename F>
auto EqualFunc(slice<E1> s1, slice<E2> s2, F eq) -> bool {
  if (eo::len(s1) != eo::len(s2)) {
    return false;
  }
  for (auto i = int64_t{0}; i < eo::len(s1); ++i) {
    if (!eq(eo::at(s1, i), eo::at(s2, i))) {
      return false;
    }
  }
  return true;
}

// slices.CompareFunc(s1, s2, cmp): compares the elements in order with cmp until one pair differs,
// and then a shorter slice is less than a longer one.
template<typename E1, typename E2, typename F>
auto CompareFunc(slice<E1> s1, slice<E2> s2, F cmp) -> int64_t {
  for (auto i = int64_t{0}; i < eo::len(s1); ++i) {
    if (i >= eo::len(s2)) {
      return +1;
    }
    if (auto c = static_cast<int64_t>(cmp(eo::at(s1, i), eo::at(s2, i))); c != 0) {
      return c;
    }
  }
  if (eo::len(s1) < eo::len(s2)) {
    return -1;
  }
  return 0;
}

// slices.Compare(s1, s2): as CompareFunc with cmp.Compare, so NaNs compare as cmp.Compare's do.
template<cmp::Ordered E>
auto Compare(slice<E> s1, slice<E> s2) -> int64_t {
  return CompareFunc(std::move(s1), std::move(s2), [](const E& a, const E& b) { return cmp::Compare(a, b); });
}

// slices.Clone(s): a copy of s in a new array, or nil when s is nil. An empty s gives an empty slice
// that is not nil.
template<typename E>
auto Clone(slice<E> s) -> slice<E> {
  if (s == nullptr) {
    return nullptr;
  }
  return eo::append_slice(slice<E>::of({}), s);
}

// slices.Grow(s, n): s with room for n more elements past its length, in a new array when its
// capacity is short. A negative n panics with Go's message, "cannot be negative".
template<typename E>
auto Grow(slice<E> s, int64_t n) -> slice<E> {
  if (n < 0) {
    panic(std::string{"cannot be negative"});
  }
  if (n -= eo::cap(s) - eo::len(s); n > 0) {
    s = eo::subslice(eo::append_slice(eo::subslice(s, 0, eo::cap(s)), eo::make_slice<E>(n)), 0, eo::len(s));
  }
  return s;
}

// slices.Clip(s): s[:len(s):len(s)], which shares s's array but has no capacity past its length, so
// an append to it copies the elements into a new array. A nil s stays nil.
template<typename E>
auto Clip(slice<E> s) -> slice<E> {
  return eo::subslice(s, 0, eo::len(s), eo::len(s));
}

// slices.Delete(s, i, j): removes s[i:j] in place, zeroes the elements between the new length and
// the old one, and returns s shortened. Bounds outside s panic as s[i:j:len(s)] does.
template<typename E>
auto Delete(slice<E> s, int64_t i, int64_t j) -> slice<E> {
  static_cast<void>(eo::subslice(s, i, j, eo::len(s)));
  if (i == j) {
    return s;
  }
  auto oldlen = eo::len(s);
  s = eo::append_slice(eo::subslice(s, 0, i), eo::subslice(s, j));
  eo::clear(eo::subslice(s, eo::len(s), oldlen));
  return s;
}

// slices.DeleteFunc(s, del): removes in place every element for which del is true, keeping the order
// of the others, zeroes the elements between the new length and the old one, and returns s
// shortened. del is called once per element, in order.
template<typename E, typename F>
auto DeleteFunc(slice<E> s, F del) -> slice<E> {
  // One function value serves the search and the loop, as in Go.
  auto i = IndexFunc(s, std::ref(del));
  if (i == -1) {
    return s;
  }
  for (auto j = i + 1; j < eo::len(s); ++j) {
    if (auto v = eo::at(s, j); !del(v)) {
      eo::at(s, i) = std::move(v);
      ++i;
    }
  }
  eo::clear(eo::subslice(s, i));
  return eo::subslice(s, 0, i);
}

// slices.Sort(s): sorts s in place in increasing order, as cmp.Less orders the elements, so a NaN
// sorts before any other number. Elements that are not less than each other, such as 0.0 and -0.0,
// can end in another order than Go's, which Go leaves unspecified too.
template<cmp::Ordered E>
void Sort(slice<E> s) {
  std::sort(s.begin(), s.end(), [](const E& a, const E& b) { return cmp::Less(a, b); });
}

// slices.SortFunc(s, cmp): sorts s in place by cmp, which returns a negative number, zero, or a
// positive number. Go leaves the order of equal elements unspecified, and so does Eo, whose order can
// differ from Go's. cmp must be a strict weak order, as Go requires for a meaningful result.
template<typename E, typename F>
void SortFunc(slice<E> s, F cmp) {
  std::sort(s.begin(), s.end(), [&](const E& a, const E& b) { return cmp(a, b) < 0; });
}

// slices.SortStableFunc(s, cmp): sorts s in place by cmp, keeping equal elements in their order.
template<typename E, typename F>
void SortStableFunc(slice<E> s, F cmp) {
  std::stable_sort(s.begin(), s.end(), [&](const E& a, const E& b) { return cmp(a, b) < 0; });
}

} // namespace eo::slices
