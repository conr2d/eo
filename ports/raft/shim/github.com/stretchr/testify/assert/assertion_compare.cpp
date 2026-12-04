#include "github.com/stretchr/testify/assert/package.h"

namespace github_com_stretchr_testify_assert {

namespace {

  // cmp3 compares two values of one ordered type, as each case of testify's compare does.
  template<typename T>
  auto cmp3(T obj1, T obj2) -> std::tuple<compareResult, bool> {
    if (obj1 > obj2) {
      return {compareGreater, true};
    }
    if (obj1 == obj2) {
      return {compareEqual, true};
    }
    if (obj1 < obj2) {
      return {compareLess, true};
    }
    return {compareEqual, false};
  }

} // namespace

// compare compares two values of the kind kind. testify asserts each to the basic type of its kind
// and converts a value of a defined type with Value.Convert; this reads both by their kind with
// reflect's Int, Uint, Float, and String, which gives the same order. time.Time and []byte, which
// testify also compares, are not covered.
auto compare(any obj1, any obj2, reflect::Kind kind) -> std::tuple<compareResult, bool> {
  auto obj1Value = reflect::ValueOf(obj1);
  auto obj2Value = reflect::ValueOf(obj2);

  if (auto _eo_switch = kind; _eo_switch == reflect::Int || _eo_switch == reflect::Int8 ||
      _eo_switch == reflect::Int16 || _eo_switch == reflect::Int32 || _eo_switch == reflect::Int64) {
    auto _eo_call_0 = reflect::Value::Int(obj1Value);
    auto _eo_call_1 = reflect::Value::Int(obj2Value);
    return cmp3(_eo_call_0, _eo_call_1);
  } else if (_eo_switch == reflect::Uint || _eo_switch == reflect::Uint8 || _eo_switch == reflect::Uint16 ||
    _eo_switch == reflect::Uint32 || _eo_switch == reflect::Uint64 || _eo_switch == reflect::Uintptr) {
    auto _eo_call_0 = reflect::Value::Uint(obj1Value);
    auto _eo_call_1 = reflect::Value::Uint(obj2Value);
    return cmp3(_eo_call_0, _eo_call_1);
  } else if (_eo_switch == reflect::Float32 || _eo_switch == reflect::Float64) {
    auto _eo_call_0 = reflect::Value::Float(obj1Value);
    auto _eo_call_1 = reflect::Value::Float(obj2Value);
    return cmp3(_eo_call_0, _eo_call_1);
  } else if (_eo_switch == reflect::String) {
    auto _eo_call_0 = reflect::Value::String(obj1Value);
    auto _eo_call_1 = reflect::Value::String(obj2Value);
    return cmp3(_eo_call_0, _eo_call_1);
  }

  return {compareEqual, false};
}

// GreaterOrEqual asserts that the first element is greater than or equal to the second
//
//	assert.GreaterOrEqual(t, 2, 1)
//	assert.GreaterOrEqual(t, 2, 2)
//	assert.GreaterOrEqual(t, "b", "a")
//	assert.GreaterOrEqual(t, "b", "b")
auto GreaterOrEqual(TestingT t, any e1, any e2, slice<any> msgAndArgs) -> bool {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  auto failMessage = fmt::Sprintf("\"%v\" is not greater than or equal to \"%v\""s, e1, e2);
  return compareTwoValues(t, e1, e2, slice<compareResult>::of({compareGreater, compareEqual}), failMessage, msgAndArgs);
}

// LessOrEqual asserts that the first element is less than or equal to the second
//
//	assert.LessOrEqual(t, 1, 2)
//	assert.LessOrEqual(t, 2, 2)
//	assert.LessOrEqual(t, "a", "b")
//	assert.LessOrEqual(t, "b", "b")
auto LessOrEqual(TestingT t, any e1, any e2, slice<any> msgAndArgs) -> bool {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  auto failMessage = fmt::Sprintf("\"%v\" is not less than or equal to \"%v\""s, e1, e2);
  return compareTwoValues(t, e1, e2, slice<compareResult>::of({compareLess, compareEqual}), failMessage, msgAndArgs);
}

auto compareTwoValues(TestingT t,
  any e1,
  any e2,
  slice<compareResult> allowedComparesResults,
  std::string failMessage,
  slice<any> msgAndArgs) -> bool {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }

  auto e1Kind = reflect::Value::Kind(reflect::ValueOf(e1));
  auto e2Kind = reflect::Value::Kind(reflect::ValueOf(e2));
  if (e1Kind != e2Kind) {
    return Fail(t, "Elements should be the same type"s, msgAndArgs);
  }

  auto [compareResult, isComparable] = compare(e1, e2, e1Kind);
  if (!isComparable) {
    return Fail(t, fmt::Sprintf("Can not compare type \"%T\""s, e1), msgAndArgs);
  }

  if (!containsValue(allowedComparesResults, compareResult)) {
    return Fail(t, failMessage, msgAndArgs);
  }

  return true;
}

auto containsValue(slice<compareResult> values, compareResult value) -> bool {
  for (auto v : values) {
    if (v == value) {
      return true;
    }
  }

  return false;
}

} // namespace github_com_stretchr_testify_assert
