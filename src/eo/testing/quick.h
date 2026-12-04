// Copyright (c) 2026 Jeeyong Um
// SPDX-License-Identifier: MIT
//
// Go's testing/quick, ported from Go 1.26's quick.go. Copyright 2009 The Go Authors; the Go source
// is under a BSD-style license.
#pragma once

#include <eo/defined.h>
#include <eo/fmt.h>
#include <eo/fn.h>
#include <eo/interface.h>
#include <eo/math/rand.h>
#include <eo/ptr.h>
#include <eo/reflect.h>
#include <eo/slice.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

namespace eo::testing::quick {

struct Generator;
struct Config;
struct SetupError;
struct CheckError;
struct CheckEqualError;

// A Generator can generate random values of its own type.
struct Generator : eo::interface<Generator> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "quick.Generator";

  // Generate returns a random instance of the type on which it is a
  // method using the size as a size hint.
  auto Generate(ptr<math::rand::Rand> rand, int64_t size) const -> reflect::Value;

  using _eo_methods = eo::methods<eo::method<&Generator::Generate, "Generate">>;
};

inline auto Generator::Generate(ptr<math::rand::Rand> rand, int64_t size) const -> reflect::Value {
  return _eo_call<&Generator::Generate>(std::move(rand), size);
}

// Value returns an arbitrary value of the given type.
// If the type implements the [Generator] interface, that will be used.
// Note: To create arbitrary values for structs, all the fields must be exported.
auto Value(reflect::Type t, ptr<math::rand::Rand> rand) -> std::tuple<reflect::Value, bool>;

// A Config structure contains options for running a test.
struct Config {
  static constexpr std::string_view _eo_name = "quick.Config";

  // MaxCount sets the maximum number of iterations.
  // If zero, MaxCountScale is used.
  int64_t MaxCount{};
  // MaxCountScale is a non-negative scale factor applied to the
  // default maximum.
  // A count of zero implies the default, which is usually 100
  // but can be set by the -quickchecks flag.
  double MaxCountScale{};
  // Rand specifies a source of random numbers.
  // If nil, a default pseudo-random source will be used.
  ptr<math::rand::Rand> Rand{};
  // Values specifies a function to generate a slice of
  // arbitrary reflect.Values that are congruent with the
  // arguments to the function being tested.
  // If nil, the top-level Value function is used to generate them.
  fn<void(slice<reflect::Value>, ptr<math::rand::Rand>)> Values{};

  static auto getRand(ptr<Config> c) -> ptr<math::rand::Rand>;
  static auto getMaxCount(ptr<Config> c) -> int64_t;
};

// A SetupError is the result of an error in the way that check is being
// used, independent of the functions being tested.
struct SetupError : eo::defined<SetupError, std::string> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "quick.SetupError";

  static auto Error(SetupError s) -> std::string {
    return std::string{s};
  }

  using _eo_methods = eo::methods<eo::method<&SetupError::Error, "Error">>;
};

// A CheckError is the result of Check finding an error.
struct CheckError {
  static constexpr std::string_view _eo_name = "quick.CheckError";

  int64_t Count{};
  slice<any> In{};

  auto operator==(const CheckError&) const -> bool = default;

  static auto Error(ptr<CheckError> s) -> std::string;

  using _eo_methods = eo::methods<eo::method<&CheckError::Error, "Error">>;
};

// A CheckEqualError is the result [CheckEqual] finding an error.
struct CheckEqualError {
  static constexpr std::string_view _eo_name = "quick.CheckEqualError";

  quick::CheckError CheckError{};
  slice<any> Out1{};
  slice<any> Out2{};

  auto operator==(const CheckEqualError&) const -> bool = default;

  static auto Error(ptr<CheckEqualError> s) -> std::string;

  using _eo_methods = eo::methods<eo::method<&CheckEqualError::Error, "Error">>;
};

namespace detail {

  // The default number of iterations for each check. Go reads it from the -quickchecks flag, which
  // Eo does not register.
  inline int64_t defaultMaxCount = 100;

  inline auto defaultConfig = New<Config>();

  auto arbitraryValues(
    slice<reflect::Value> args, slice<reflect::Type> in, ptr<Config> config, ptr<math::rand::Rand> rand) -> error;

  auto toInterfaces(slice<reflect::Value> values) -> slice<any>;

  // The signature of a function that Check and CheckEqual take: a lambda, which Go's function
  // literal translates to, or an fn.
  template<typename F>
  struct signature : signature<decltype(&F::operator())> {};

  template<typename R, typename... A>
  struct signature<fn<R(A...)>> {
    using result = R;
    using args = std::tuple<A...>;
  };

  template<typename R, typename C, typename... A>
  struct signature<R (C::*)(A...)> {
    using result = R;
    using args = std::tuple<A...>;
  };

  template<typename R, typename C, typename... A>
  struct signature<R (C::*)(A...) const> {
    using result = R;
    using args = std::tuple<A...>;
  };

  template<typename R, typename... A>
  struct signature<R (*)(A...)> {
    using result = R;
    using args = std::tuple<A...>;
  };

  template<typename F>
  using result_t = typename signature<std::remove_cvref_t<F>>::result;

  template<typename F>
  using args_t = typename signature<std::remove_cvref_t<F>>::args;

  template<typename T>
  inline constexpr bool is_tuple = false;

  template<typename... T>
  inline constexpr bool is_tuple<std::tuple<T...>> = true;

  template<typename Args, std::size_t... I>
  auto in_types(std::index_sequence<I...>) -> slice<reflect::Type> {
    return slice<reflect::Type>::of({reflect::TypeFor<std::tuple_element_t<I, Args>>()...});
  }

  // The argument of type A that Go's Value.Call passes for x: x itself, or x converted to A when it
  // is assignable to A, as a []T is to a defined slice type over []T.
  template<typename A>
  auto call_arg(reflect::Value x) -> A {
    if constexpr (!eo::detail::go_type<A>) {
      // Value makes no value of a type that an interface cannot hold, such as a channel, so Check
      // returns its SetupError before any call.
      eo::panic("testing/quick: no argument of type " + reflect::TypeFor<A>().String());
    }
    auto t = reflect::TypeFor<A>();
    auto xt = reflect::Value::Type(x);
    if (!xt.AssignableTo(t)) {
      eo::panic("reflect: Call using " + xt.String() + " as type " + t.String());
    }
    if constexpr (eo::detail::go_type<A>) {
      auto slot = reflect::Value::Elem(reflect::New(t));
      reflect::Value::Set(slot, x);
      return std::get<0>(reflect::TypeAssert<A>(slot));
    } else {
      return A{};
    }
  }

  // Go's toInterfaces of the results of f.Call(args).
  template<typename F, std::size_t... I>
  auto call(F& f, slice<reflect::Value> args, std::index_sequence<I...>) -> slice<any> {
    using A = args_t<F>;
    using R = result_t<F>;
    if constexpr (std::is_void_v<R>) {
      f(call_arg<std::tuple_element_t<I, A>>(eo::at(args, I))...);
      return slice<any>::of({});
    } else if constexpr (is_tuple<R>) {
      auto out = f(call_arg<std::tuple_element_t<I, A>>(eo::at(args, I))...);
      return std::apply([](auto&... r) { return slice<any>::of({any(r)...}); }, out);
    } else {
      return slice<any>::of({any(f(call_arg<std::tuple_element_t<I, A>>(eo::at(args, I))...))});
    }
  }

} // namespace detail

// Check looks for an input to f, any function that returns bool,
// such that f returns false. It calls f repeatedly, with arbitrary
// values for each argument. If f returns false on a given input,
// Check returns that input as a *[CheckError].
// For example:
//
//	func TestOddMultipleOfThree(t *testing.T) {
//		f := func(x int) bool {
//			y := OddMultipleOfThree(x)
//			return y%2 == 1 && y%3 == 0
//		}
//		if err := quick.Check(f, nil); err != nil {
//			t.Error(err)
//		}
//	}
template<typename F>
auto Check(F f, ptr<Config> config) -> error {
  if (config == nullptr) {
    config = detail::defaultConfig;
  }

  using R = detail::result_t<F>;
  if constexpr (std::is_void_v<R> || detail::is_tuple<R>) {
    return SetupError{"function does not return one value"};
  } else if constexpr (!std::is_same_v<R, bool>) {
    return SetupError{"function does not return a bool"};
  } else {
    using A = detail::args_t<F>;
    constexpr auto n = std::tuple_size_v<A>;
    auto in = detail::in_types<A>(std::make_index_sequence<n>{});
    auto arguments = eo::make_slice<reflect::Value>(n);
    auto rand = Config::getRand(config);
    auto maxCount = Config::getMaxCount(config);

    for (int64_t i = 0; i < maxCount; i++) {
      auto err = detail::arbitraryValues(arguments, in, config, rand);
      if (err != nullptr) {
        return err;
      }

      auto out = detail::call(f, arguments, std::make_index_sequence<n>{});
      if (!std::get<0>(eo::type_assert_ok<bool>(eo::at(out, 0)))) {
        return New<CheckError>(CheckError{i + 1, detail::toInterfaces(arguments)});
      }
    }

    return nullptr;
  }
}

// CheckEqual looks for an input on which f and g return different results.
// It calls f and g repeatedly with arbitrary values for each argument.
// If f and g return different answers, CheckEqual returns a *[CheckEqualError]
// describing the input and the outputs.
template<typename F, typename G>
auto CheckEqual(F f, G g, ptr<Config> config) -> error {
  if (config == nullptr) {
    config = detail::defaultConfig;
  }

  using X = std::tuple<detail::result_t<F>, detail::args_t<F>>;
  using Y = std::tuple<detail::result_t<G>, detail::args_t<G>>;
  if constexpr (!std::is_same_v<X, Y>) {
    return SetupError{"functions have different types"};
  } else {
    using A = detail::args_t<F>;
    constexpr auto n = std::tuple_size_v<A>;
    auto in = detail::in_types<A>(std::make_index_sequence<n>{});
    auto arguments = eo::make_slice<reflect::Value>(n);
    auto rand = Config::getRand(config);
    auto maxCount = Config::getMaxCount(config);

    for (int64_t i = 0; i < maxCount; i++) {
      auto err = detail::arbitraryValues(arguments, in, config, rand);
      if (err != nullptr) {
        return err;
      }

      auto xOut = detail::call(f, arguments, std::make_index_sequence<n>{});
      auto yOut = detail::call(g, arguments, std::make_index_sequence<n>{});

      if (!reflect::DeepEqual(xOut, yOut)) {
        return New<CheckEqualError>(CheckEqualError{CheckError{i + 1, detail::toInterfaces(arguments)}, xOut, yOut});
      }
    }

    return nullptr;
  }
}

} // namespace eo::testing::quick
