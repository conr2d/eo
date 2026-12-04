#include "github.com/stretchr/testify/require/package.h"

namespace github_com_stretchr_testify_require {

// Equal asserts that two objects are equal.
void Equal(TestingT t, any expected, any actual, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::Equal(t, expected, actual, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// NotEqual asserts that the specified values are NOT equal.
void NotEqual(TestingT t, any expected, any actual, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::NotEqual(t, expected, actual, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// NoError asserts that a function returned no error (i.e. `nil`).
void NoError(TestingT t, error err, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::NoError(t, err, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// Error asserts that a function returned an error (i.e. not `nil`).
void Error(TestingT t, error err, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::Error(t, err, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// ErrorIs asserts that at least one of the errors in err's chain matches target.
// This is a wrapper for errors.Is.
void ErrorIs(TestingT t, error err, error target, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::ErrorIs(t, err, target, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// Len asserts that the specified object has specific length.
// Len also fails if the object has a type that len() not accept.
void Len(TestingT t, any object, int64_t length, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::Len(t, object, length, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// True asserts that the specified value is true.
void True(TestingT t, bool value, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::True(t, value, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// False asserts that the specified value is false.
void False(TestingT t, bool value, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::False(t, value, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// Zero asserts that i is the zero value for its type.
void Zero(TestingT t, any i, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::Zero(t, i, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// NotZero asserts that i is not the zero value for its type.
void NotZero(TestingT t, any i, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::NotZero(t, i, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// Empty asserts that the given value is "empty".
void Empty(TestingT t, any object, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::Empty(t, object, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// NotEmpty asserts that the specified object is NOT [Empty].
void NotEmpty(TestingT t, any object, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::NotEmpty(t, object, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// Nil asserts that the specified object is nil.
void Nil(TestingT t, any object, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::Nil(t, object, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// NotNil asserts that the specified object is not nil.
void NotNil(TestingT t, any object, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::NotNil(t, object, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// Panics asserts that the code inside the specified PanicTestFunc panics.
auto Panics(TestingT t, assert::PanicTestFunc f, slice<any> msgAndArgs) -> func<> {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (co_await assert::Panics(t, f, msgAndArgs)) {
    co_return;
  }
  t.FailNow();
}

// LessOrEqual asserts that the first element is less than or equal to the second
void LessOrEqual(TestingT t, any e1, any e2, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::LessOrEqual(t, e1, e2, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

// GreaterOrEqual asserts that the first element is greater than or equal to the second
void GreaterOrEqual(TestingT t, any e1, any e2, slice<any> msgAndArgs) {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (assert::GreaterOrEqual(t, e1, e2, msgAndArgs)) {
    return;
  }
  t.FailNow();
}

} // namespace github_com_stretchr_testify_require
