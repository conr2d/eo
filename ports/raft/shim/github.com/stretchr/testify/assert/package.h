#pragma once

// github.com/stretchr/testify/assert at v1.11.1, the version that raft's tests require: the
// assertions that the tests call, written by hand from assertions.go and assertion_compare.go.
//
// - CallerInfo returns no frames, because a translated program has no Go call sites (see
//   <eo/runtime/callers.h>), so the "Error Trace" of a failure is empty.
// - diff returns "", where testify prints a unified diff of the two values as go-spew dumps them,
//   which is not ported.
// - compare reads a value of a defined type by its kind, with reflect's Int, Uint, Float, and String,
//   where testify converts it with Value.Convert. It does not compare time.Time or []byte.
//
// Not covered: the rest of the package, and the Format variants, such as Equalf.

#include <eo/core.h>
#include <eo/fmt.h>
#include <eo/reflect.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

namespace github_com_stretchr_testify_assert {

namespace _eo_package = ::github_com_stretchr_testify_assert;

struct TestingT;
struct tHelper;
struct failNower;
struct namer;
struct labeledContent;

// TestingT is an interface wrapper around *testing.T
struct TestingT : interface<TestingT> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "assert.TestingT";

  auto Errorf(std::string format, slice<any> args) const -> void;

  using _eo_methods = eo::methods<eo::method<&TestingT::Errorf, "Errorf">>;
};

struct tHelper : interface<tHelper> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "assert.tHelper";

  auto Helper() const -> void;

  using _eo_methods = eo::methods<eo::method<&tHelper::Helper, "Helper">>;
};

struct failNower : interface<failNower> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "assert.failNower";

  auto FailNow() const -> void;

  using _eo_methods = eo::methods<eo::method<&failNower::FailNow, "FailNow">>;
};

// Go's interface{ Name() string }, which Fail asserts to.
struct namer : interface<namer> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "interface { Name() string }";

  auto Name() const -> std::string;

  using _eo_methods = eo::methods<eo::method<&namer::Name, "Name">>;
};

// PanicTestFunc defines a func that should be passed to the assert.Panics and assert.NotPanics
// methods, and represents a simple func that takes no arguments, and returns nothing. It is a
// coroutine, because raft's tests pass functions that call coroutines, such as MemoryStorage.Term.
using PanicTestFunc = fn<func<>()>;

struct labeledContent {
  static constexpr std::string_view _eo_name = "assert.labeledContent";

  std::string label{};
  std::string content{};

  auto operator==(const labeledContent&) const -> bool = default;
};

using compareResult = int64_t;

inline constexpr compareResult compareLess = -1;
inline constexpr compareResult compareEqual = 0;
inline constexpr compareResult compareGreater = 1;

auto ObjectsAreEqual(any expected, any actual) -> bool;
auto CallerInfo() -> slice<std::string>;
auto isTest(std::string name, std::string prefix) -> bool;
auto messageFromMsgAndArgs(slice<any> msgAndArgs) -> std::string;
auto indentMessageLines(std::string message, int64_t longestLabelLen) -> std::string;
auto FailNow(TestingT t, std::string failureMessage, slice<any> msgAndArgs) -> bool;
auto Fail(TestingT t, std::string failureMessage, slice<any> msgAndArgs) -> bool;
auto labeledOutput(slice<labeledContent> content) -> std::string;
auto Equal(TestingT t, any expected, any actual, slice<any> msgAndArgs) -> bool;
auto validateEqualArgs(any expected, any actual) -> error;
auto formatUnequalValues(any expected, any actual) -> std::tuple<std::string, std::string>;
auto truncatingFormat(any data) -> std::string;
auto NotNil(TestingT t, any object, slice<any> msgAndArgs) -> bool;
auto isNil(any object) -> bool;
auto Nil(TestingT t, any object, slice<any> msgAndArgs) -> bool;
auto isEmpty(any object) -> bool;
auto isEmptyValue(reflect::Value objValue) -> bool;
auto Empty(TestingT t, any object, slice<any> msgAndArgs) -> bool;
auto NotEmpty(TestingT t, any object, slice<any> msgAndArgs) -> bool;
auto getLen(any x) -> std::tuple<int64_t, bool>;
auto Len(TestingT t, any object, int64_t length, slice<any> msgAndArgs) -> bool;
auto True(TestingT t, bool value, slice<any> msgAndArgs) -> bool;
auto False(TestingT t, bool value, slice<any> msgAndArgs) -> bool;
auto NotEqual(TestingT t, any expected, any actual, slice<any> msgAndArgs) -> bool;
auto didPanic(PanicTestFunc f) -> func<std::tuple<bool, any, std::string>>;
auto Panics(TestingT t, PanicTestFunc f, slice<any> msgAndArgs) -> func<bool>;
auto NoError(TestingT t, error err, slice<any> msgAndArgs) -> bool;
auto Error(TestingT t, error err, slice<any> msgAndArgs) -> bool;
auto Zero(TestingT t, any i, slice<any> msgAndArgs) -> bool;
auto NotZero(TestingT t, any i, slice<any> msgAndArgs) -> bool;
auto diff(any expected, any actual) -> std::string;
auto isFunction(any arg) -> bool;
auto ErrorIs(TestingT t, error err, error target, slice<any> msgAndArgs) -> bool;
auto unwrapAll(error err) -> slice<error>;
auto buildErrorChainString(error err, bool withType) -> std::string;
auto compare(any obj1, any obj2, reflect::Kind kind) -> std::tuple<compareResult, bool>;
auto LessOrEqual(TestingT t, any e1, any e2, slice<any> msgAndArgs) -> bool;
auto GreaterOrEqual(TestingT t, any e1, any e2, slice<any> msgAndArgs) -> bool;
auto compareTwoValues(TestingT t,
  any e1,
  any e2,
  slice<compareResult> allowedComparesResults,
  std::string failMessage,
  slice<any> msgAndArgs) -> bool;
auto containsValue(slice<compareResult> values, compareResult value) -> bool;

inline auto TestingT::Errorf(std::string format, slice<any> args) const -> void {
  return _eo_call<&TestingT::Errorf>(format, args);
}

inline auto tHelper::Helper() const -> void {
  return _eo_call<&tHelper::Helper>();
}

inline auto failNower::FailNow() const -> void {
  return _eo_call<&failNower::FailNow>();
}

inline auto namer::Name() const -> std::string {
  return _eo_call<&namer::Name>();
}

} // namespace github_com_stretchr_testify_assert
