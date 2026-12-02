#pragma once

// github.com/stretchr/testify/require at v1.11.1: the assertions that raft's tests call, written by
// hand from require.go and requirements.go. Each calls the assertion of package assert and, when it
// fails, t.FailNow(). See assert/package.h for what differs from testify.
//
// Not covered: the rest of the package, and the Format variants, such as Equalf.

#include "github.com/stretchr/testify/assert/package.h"

#include <eo/core.h>

#include <cstdint>
#include <string>
#include <string_view>

using namespace eo;

namespace github_com_stretchr_testify_require {

namespace _eo_package = ::github_com_stretchr_testify_require;
namespace assert = ::github_com_stretchr_testify_assert;

struct TestingT;
struct tHelper;

// TestingT is an interface wrapper around *testing.T
struct TestingT : interface<TestingT> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "require.TestingT";

  auto Errorf(std::string format, slice<any> args) const -> void;
  auto FailNow() const -> void;

  using _eo_methods = eo::methods<eo::method<&TestingT::Errorf, "Errorf">, eo::method<&TestingT::FailNow, "FailNow">>;
};

struct tHelper : interface<tHelper> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "interface { Helper() }";

  auto Helper() const -> void;

  using _eo_methods = eo::methods<eo::method<&tHelper::Helper, "Helper">>;
};

void Equal(TestingT t, any expected, any actual, slice<any> msgAndArgs);
void NotEqual(TestingT t, any expected, any actual, slice<any> msgAndArgs);
void NoError(TestingT t, error err, slice<any> msgAndArgs);
void Error(TestingT t, error err, slice<any> msgAndArgs);
void ErrorIs(TestingT t, error err, error target, slice<any> msgAndArgs);
void Len(TestingT t, any object, int64_t length, slice<any> msgAndArgs);
void True(TestingT t, bool value, slice<any> msgAndArgs);
void False(TestingT t, bool value, slice<any> msgAndArgs);
void Zero(TestingT t, any i, slice<any> msgAndArgs);
void NotZero(TestingT t, any i, slice<any> msgAndArgs);
void Empty(TestingT t, any object, slice<any> msgAndArgs);
void NotEmpty(TestingT t, any object, slice<any> msgAndArgs);
void Nil(TestingT t, any object, slice<any> msgAndArgs);
void NotNil(TestingT t, any object, slice<any> msgAndArgs);
auto Panics(TestingT t, assert::PanicTestFunc f, slice<any> msgAndArgs) -> func<>;
void LessOrEqual(TestingT t, any e1, any e2, slice<any> msgAndArgs);
void GreaterOrEqual(TestingT t, any e1, any e2, slice<any> msgAndArgs);

inline auto TestingT::Errorf(std::string format, slice<any> args) const -> void {
  return _eo_call<&TestingT::Errorf>(format, args);
}

inline auto TestingT::FailNow() const -> void {
  return _eo_call<&TestingT::FailNow>();
}

inline auto tHelper::Helper() const -> void {
  return _eo_call<&tHelper::Helper>();
}

} // namespace github_com_stretchr_testify_require
