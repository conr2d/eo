#include "github.com/stretchr/testify/assert/package.h"

#include <eo/bufio.h>
#include <eo/bytes.h>
#include <eo/errors.h>
#include <eo/strings.h>
#include <eo/time.h>
#include <eo/unicode.h>
#include <eo/unicode/utf8.h>

namespace github_com_stretchr_testify_assert {

namespace {

  // Go's interface{ Unwrap() error } and interface{ Unwrap() []error }, which unwrapAll switches on.
  struct unwrapper : interface<unwrapper> {
    using interface::interface;
    static constexpr std::string_view _eo_name = "interface { Unwrap() error }";

    auto Unwrap() const -> error;

    using _eo_methods = eo::methods<eo::method<&unwrapper::Unwrap, "Unwrap">>;
  };

  struct multiUnwrapper : interface<multiUnwrapper> {
    using interface::interface;
    static constexpr std::string_view _eo_name = "interface { Unwrap() []error }";

    auto Unwrap() const -> slice<error>;

    using _eo_methods = eo::methods<eo::method<&multiUnwrapper::Unwrap, "Unwrap">>;
  };

  auto unwrapper::Unwrap() const -> error {
    return _eo_call<&unwrapper::Unwrap>();
  }

  auto multiUnwrapper::Unwrap() const -> slice<error> {
    return _eo_call<&multiUnwrapper::Unwrap>();
  }

} // namespace

// ObjectsAreEqual determines if two objects are considered equal.
//
// This function does no assertion of any kind.
auto ObjectsAreEqual(any expected, any actual) -> bool {
  if (expected == nullptr || actual == nullptr) {
    return expected == actual;
  }

  auto [exp, ok] = eo::type_assert_ok<slice<uint8_t>>(expected);
  if (!ok) {
    return reflect::DeepEqual(expected, actual);
  }

  auto [act, ok2] = eo::type_assert_ok<slice<uint8_t>>(actual);
  ok = ok2;
  if (!ok) {
    return false;
  }
  if (exp == nullptr || act == nullptr) {
    return exp == nullptr && act == nullptr;
  }
  return bytes::Equal(exp, act);
}

// CallerInfo returns an array of strings containing the file and line number of each stack frame
// leading from the current test to the assert call that failed. A translated program has no Go call
// sites, so it returns none.
auto CallerInfo() -> slice<std::string> {
  auto callers = slice<std::string>::of({});
  return callers;
}

// Stolen from the `go test` tool.
// isTest tells whether name looks like a test (or benchmark, according to prefix).
// It is a Test (say) if there is a character after Test that is not a lower-case letter.
// We don't want TesticularCancer.
auto isTest(std::string name, std::string prefix) -> bool {
  if (!strings::HasPrefix(name, prefix)) {
    return false;
  }
  if (eo::len(name) == eo::len(prefix)) { // "Test" is ok
    return true;
  }
  auto [r, _] = utf8::DecodeRuneInString(eo::substr(name, eo::len(prefix)));
  return !unicode::IsLower(r);
}

auto messageFromMsgAndArgs(slice<any> msgAndArgs) -> std::string {
  if (eo::len(msgAndArgs) == 0 || msgAndArgs == nullptr) {
    return ""s;
  }
  if (eo::len(msgAndArgs) == 1) {
    auto msg = eo::at(msgAndArgs, 0);
    if (auto [msgAsStr, ok] = eo::type_assert_ok<std::string>(msg); ok) {
      return msgAsStr;
    }
    return fmt::Sprintf("%+v"s, msg);
  }
  if (eo::len(msgAndArgs) > 1) {
    return fmt::Sprintf(eo::type_assert<std::string>(eo::at(msgAndArgs, 0)), eo::spread(eo::subslice(msgAndArgs, 1)));
  }
  return ""s;
}

// Aligns the provided message so that all lines after the first line start at the same location as
// the first line. Assumes that the first line starts at the correct location (after carriage return,
// tab, label, spacer and tab). The longestLabelLen parameter specifies the length of the longest
// label in the output (required because this is the basis on which the alignment occurs).
auto indentMessageLines(std::string message, int64_t longestLabelLen) -> std::string {
  auto outBuf = New<bytes::Buffer>();

  for (auto [i, scanner] = std::tuple{int64_t{0}, bufio::NewScanner(strings::NewReader(message))};
       bufio::Scanner::Scan(scanner);
       i++) {
    // no need to align first line because it starts at the correct location (after the label)
    if (i != 0) {
      // append alignLen+1 spaces to align with "{{longestLabel}}:" before adding tab
      bytes::Buffer::WriteString(outBuf, "\n\t"s + strings::Repeat(" "s, longestLabelLen + 1) + "\t"s);
    }
    bytes::Buffer::WriteString(outBuf, bufio::Scanner::Text(scanner));
  }

  return bytes::Buffer::String(outBuf);
}

// FailNow fails test
auto FailNow(TestingT t, std::string failureMessage, slice<any> msgAndArgs) -> bool {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  Fail(t, failureMessage, msgAndArgs);

  // We cannot extend TestingT with FailNow() and
  // maintain backwards compatibility, so we fallback
  // to panicking when FailNow is not available in
  // TestingT.
  // See issue #263

  if (auto [t2, ok] = eo::type_assert_ok<failNower>(t); ok) {
    t2.FailNow();
  } else {
    panic("test failed and t is missing `FailNow()`"s);
  }
  return false;
}

// Fail reports a failure through
auto Fail(TestingT t, std::string failureMessage, slice<any> msgAndArgs) -> bool {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  auto _eo_call_0 = CallerInfo();
  auto _eo_call_1 = strings::Join(_eo_call_0, "\n\t\t\t"s);
  auto content = slice<labeledContent>::of({
    labeledContent{"Error Trace"s, _eo_call_1},
    labeledContent{"Error"s, failureMessage},
  });

  // Add test name if the Go version supports it
  if (auto [n, ok] = eo::type_assert_ok<namer>(t); ok) {
    auto _eo_call_2 = n.Name();
    content = eo::append(content, {labeledContent{"Test"s, _eo_call_2}});
  }

  auto message = messageFromMsgAndArgs(msgAndArgs);
  if (eo::len(message) > 0) {
    content = eo::append(content, {labeledContent{"Messages"s, message}});
  }

  t.Errorf("\n%s"s, slice<any>::of({""s + labeledOutput(content)}));

  return false;
}

// labeledOutput returns a string consisting of the provided labeledContent. Each labeled output is
// appended in the following manner:
//
//	\t{{label}}:{{align_spaces}}\t{{content}}\n
//
// The initial carriage return is required to undo/erase any padding added by testing.T.Errorf. The
// "\t{{label}}:" is for the label. If a label is shorter than the longest label provided, padding
// spaces are added to make all the labels match in length. Once this alignment is achieved,
// "\t{{content}}\n" is added for the output.
//
// If the content of the labeledOutput contains line breaks, the subsequent lines are aligned so that
// they start at the same location as the first line.
auto labeledOutput(slice<labeledContent> content) -> std::string {
  auto longestLabel = int64_t{0};
  for (const auto& v : content) {
    if (eo::len(v.label) > longestLabel) {
      longestLabel = eo::len(v.label);
    }
  }
  std::string output{};
  for (const auto& v : content) {
    auto _eo_call_0 = strings::Repeat(" "s, longestLabel - eo::len(v.label));
    auto _eo_call_1 = indentMessageLines(v.content, longestLabel);
    output += "\t"s + v.label + ":"s + _eo_call_0 + "\t"s + _eo_call_1 + "\n"s;
  }
  return output;
}

// Equal asserts that two objects are equal.
//
//	assert.Equal(t, 123, 123)
//
// Pointer variable equality is determined based on the equality of the
// referenced values (as opposed to the memory addresses). Function equality
// cannot be determined and will always fail.
auto Equal(TestingT t, any expected, any actual, slice<any> msgAndArgs) -> bool {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (auto err = validateEqualArgs(expected, actual); err != nullptr) {
    return Fail(t, fmt::Sprintf("Invalid operation: %#v == %#v (%s)"s, expected, actual, err), msgAndArgs);
  }

  if (!ObjectsAreEqual(expected, actual)) {
    auto diff = _eo_package::diff(expected, actual);
    std::tie(expected, actual) = formatUnequalValues(expected, actual);
    return Fail(t,
      fmt::Sprintf("Not equal: \n"s + "expected: %s\n"s + "actual  : %s%s"s, expected, actual, diff),
      msgAndArgs);
  }

  return true;
}

// validateEqualArgs checks whether provided arguments can be safely used in the
// Equal/NotEqual functions.
auto validateEqualArgs(any expected, any actual) -> error {
  if (expected == nullptr && actual == nullptr) {
    return nullptr;
  }

  if (isFunction(expected) || isFunction(actual)) {
    return errors::New("cannot take func type as argument"s);
  }
  return nullptr;
}

// formatUnequalValues takes two values of arbitrary types and returns string
// representations appropriate to be presented to the user.
//
// If the values are not of like type, the returned strings will be prefixed
// with the type name, and the value will be enclosed in parentheses similar
// to a type conversion in the Go grammar.
auto formatUnequalValues(any expected, any actual) -> std::tuple<std::string, std::string> {
  auto _eo_call_0 = reflect::TypeOf(expected);
  auto _eo_call_1 = reflect::TypeOf(actual);
  if (_eo_call_0 != _eo_call_1) {
    return {fmt::Sprintf("%T(%s)"s, expected, truncatingFormat(expected)),
      fmt::Sprintf("%T(%s)"s, actual, truncatingFormat(actual))};
  }
  if (eo::type_assert_ok<time::Duration>(expected).second) {
    return {fmt::Sprintf("%v"s, expected), fmt::Sprintf("%v"s, actual)};
  }
  return {truncatingFormat(expected), truncatingFormat(actual)};
}

// truncatingFormat formats the data and truncates it if it's too long.
//
// This helps keep formatted error messages lines from exceeding the
// bufio.MaxScanTokenSize max line length that the go testing framework imposes.
auto truncatingFormat(any data) -> std::string {
  auto value = fmt::Sprintf("%#v"s, data);
  auto max = bufio::MaxScanTokenSize - 100; // Give us some space the type info too if needed.
  if (eo::len(value) > max) {
    value = eo::substr(value, 0, max) + "<... truncated>"s;
  }
  return value;
}

// NotNil asserts that the specified object is not nil.
//
//	assert.NotNil(t, err)
auto NotNil(TestingT t, any object, slice<any> msgAndArgs) -> bool {
  if (!isNil(object)) {
    return true;
  }
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  return Fail(t, "Expected value not to be nil."s, msgAndArgs);
}

// isNil checks if a specified object is nil or not, without Failing.
auto isNil(any object) -> bool {
  if (object == nullptr) {
    return true;
  }

  auto value = reflect::ValueOf(object);
  if (auto _eo_switch = reflect::Value::Kind(value); _eo_switch == reflect::Chan || _eo_switch == reflect::Func ||
      _eo_switch == reflect::Interface || _eo_switch == reflect::Map || _eo_switch == reflect::Ptr ||
      _eo_switch == reflect::Slice || _eo_switch == reflect::UnsafePointer) {
    return reflect::Value::IsNil(value);
  }

  return false;
}

// Nil asserts that the specified object is nil.
//
//	assert.Nil(t, err)
auto Nil(TestingT t, any object, slice<any> msgAndArgs) -> bool {
  if (isNil(object)) {
    return true;
  }
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  return Fail(t, fmt::Sprintf("Expected nil, but got: %#v"s, object), msgAndArgs);
}

// isEmpty gets whether the specified object is considered empty or not.
auto isEmpty(any object) -> bool {
  // get nil case out of the way
  if (object == nullptr) {
    return true;
  }

  return isEmptyValue(reflect::ValueOf(object));
}

// isEmptyValue gets whether the specified reflect.Value is considered empty or not.
auto isEmptyValue(reflect::Value objValue) -> bool {
  if (reflect::Value::IsZero(objValue)) {
    return true;
  }
  // Special cases of non-zero values that we consider empty
  // collection types are empty when they have no element
  // Note: array types are empty when they match their zero-initialized state.
  if (auto _eo_switch = reflect::Value::Kind(objValue);
      _eo_switch == reflect::Chan || _eo_switch == reflect::Map || _eo_switch == reflect::Slice) {
    return reflect::Value::Len(objValue) == 0;
    // non-nil pointers are empty if the value they point to is empty
  } else if (_eo_switch == reflect::Ptr) {
    return isEmptyValue(reflect::Value::Elem(objValue));
  }
  return false;
}

// Empty asserts that the given value is "empty".
auto Empty(TestingT t, any object, slice<any> msgAndArgs) -> bool {
  auto pass = isEmpty(object);
  if (!pass) {
    if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
      h.Helper();
    }
    Fail(t, fmt::Sprintf("Should be empty, but was %v"s, object), msgAndArgs);
  }

  return pass;
}

// NotEmpty asserts that the specified object is NOT [Empty].
auto NotEmpty(TestingT t, any object, slice<any> msgAndArgs) -> bool {
  auto pass = !isEmpty(object);
  if (!pass) {
    if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
      h.Helper();
    }
    Fail(t, fmt::Sprintf("Should NOT be empty, but was %v"s, object), msgAndArgs);
  }

  return pass;
}

// getLen tries to get the length of an object.
// It returns (0, false) if impossible.
auto getLen(any x) -> std::tuple<int64_t, bool> {
  int64_t length{};
  bool ok{};
  auto v = reflect::ValueOf(x);
  eo_defer_scope;
  try {
    eo_defer([&] { ok = recover() == nullptr; });
    std::tie(length, ok) = std::tuple<int64_t, bool>{reflect::Value::Len(v), true};
    eo_defer_run;
    return {length, ok};
  } catch (...) {
    eo_defer_panic;
  }
  return {length, ok};
}

// Len asserts that the specified object has specific length.
// Len also fails if the object has a type that len() not accept.
//
//	assert.Len(t, mySlice, 3)
auto Len(TestingT t, any object, int64_t length, slice<any> msgAndArgs) -> bool {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  auto [l, ok] = getLen(object);
  if (!ok) {
    return Fail(t, fmt::Sprintf("\"%v\" could not be applied builtin len()"s, object), msgAndArgs);
  }

  if (l != length) {
    return Fail(t, fmt::Sprintf("\"%v\" should have %d item(s), but has %d"s, object, length, l), msgAndArgs);
  }
  return true;
}

// True asserts that the specified value is true.
//
//	assert.True(t, myBool)
auto True(TestingT t, bool value, slice<any> msgAndArgs) -> bool {
  if (!value) {
    if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
      h.Helper();
    }
    return Fail(t, "Should be true"s, msgAndArgs);
  }

  return true;
}

// False asserts that the specified value is false.
//
//	assert.False(t, myBool)
auto False(TestingT t, bool value, slice<any> msgAndArgs) -> bool {
  if (value) {
    if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
      h.Helper();
    }
    return Fail(t, "Should be false"s, msgAndArgs);
  }

  return true;
}

// NotEqual asserts that the specified values are NOT equal.
//
//	assert.NotEqual(t, obj1, obj2)
//
// Pointer variable equality is determined based on the equality of the
// referenced values (as opposed to the memory addresses).
auto NotEqual(TestingT t, any expected, any actual, slice<any> msgAndArgs) -> bool {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (auto err = validateEqualArgs(expected, actual); err != nullptr) {
    return Fail(t, fmt::Sprintf("Invalid operation: %#v != %#v (%s)"s, expected, actual, err), msgAndArgs);
  }

  if (ObjectsAreEqual(expected, actual)) {
    return Fail(t, fmt::Sprintf("Should not be: %#v\n"s, actual), msgAndArgs);
  }

  return true;
}

// didPanic returns true if the function passed to it panics. Otherwise, it returns false. The stack
// is empty: a translated program has no Go stack to print.
auto didPanic(PanicTestFunc f) -> func<std::tuple<bool, any, std::string>> {
  bool didPanic{};
  any message{};
  std::string stack{};
  didPanic = true;

  eo_defer_scope;
  try {
    eo_defer([&] { message = recover(); });

    // call the target function
    co_await f();
    didPanic = false;

    eo_defer_run;
    co_return std::tuple<bool, any, std::string>{didPanic, message, stack};
  } catch (...) {
    eo_defer_panic;
  }
  co_return std::tuple<bool, any, std::string>{didPanic, message, stack};
}

// Panics asserts that the code inside the specified PanicTestFunc panics.
//
//	assert.Panics(t, func(){ GoCrazy() })
auto Panics(TestingT t, PanicTestFunc f, slice<any> msgAndArgs) -> func<bool> {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }

  if (auto [funcDidPanic, panicValue, _] = co_await didPanic(f); !funcDidPanic) {
    co_return Fail(t, fmt::Sprintf("func %#v should panic\n\tPanic value:\t%#v"s, f, panicValue), msgAndArgs);
  }

  co_return true;
}

// NoError asserts that a function returned no error (i.e. `nil`).
auto NoError(TestingT t, error err, slice<any> msgAndArgs) -> bool {
  if (err != nullptr) {
    if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
      h.Helper();
    }
    return Fail(t, fmt::Sprintf("Received unexpected error:\n%+v"s, err), msgAndArgs);
  }

  return true;
}

// Error asserts that a function returned an error (i.e. not `nil`).
auto Error(TestingT t, error err, slice<any> msgAndArgs) -> bool {
  if (err == nullptr) {
    if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
      h.Helper();
    }
    return Fail(t, "An error is expected but got nil."s, msgAndArgs);
  }

  return true;
}

// Zero asserts that i is the zero value for its type.
auto Zero(TestingT t, any i, slice<any> msgAndArgs) -> bool {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (i != nullptr && !reflect::DeepEqual(i, reflect::Value::Interface(reflect::Zero(reflect::TypeOf(i))))) {
    return Fail(t, fmt::Sprintf("Should be zero, but was %v"s, i), msgAndArgs);
  }
  return true;
}

// NotZero asserts that i is not the zero value for its type.
auto NotZero(TestingT t, any i, slice<any> msgAndArgs) -> bool {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (i == nullptr || reflect::DeepEqual(i, reflect::Value::Interface(reflect::Zero(reflect::TypeOf(i))))) {
    return Fail(t, fmt::Sprintf("Should not be zero, but was %v"s, i), msgAndArgs);
  }
  return true;
}

// diff returns a diff of both values as long as both are of the same type and are a struct, map,
// slice, array or string. Otherwise it returns an empty string. The diff of go-spew's dumps is not
// ported, so it returns "".
auto diff(any expected, any actual) -> std::string {
  return ""s;
}

auto isFunction(any arg) -> bool {
  if (arg == nullptr) {
    return false;
  }
  return reflect::TypeOf(arg).Kind() == reflect::Func;
}

// ErrorIs asserts that at least one of the errors in err's chain matches target.
// This is a wrapper for errors.Is.
auto ErrorIs(TestingT t, error err, error target, slice<any> msgAndArgs) -> bool {
  if (auto [h, ok] = eo::type_assert_ok<tHelper>(t); ok) {
    h.Helper();
  }
  if (errors::Is(err, target)) {
    return true;
  }

  std::string expectedText{};
  if (target != nullptr) {
    expectedText = target.Error();
    if (err == nullptr) {
      return Fail(t, fmt::Sprintf("Expected error with %q in chain but got nil."s, expectedText), msgAndArgs);
    }
  }

  auto chain = buildErrorChainString(err, false);

  return Fail(t,
    fmt::Sprintf("Target error should be in err chain:\n"s + "expected: %q\n"s + "in chain: %s"s, expectedText, chain),
    msgAndArgs);
}

auto unwrapAll(error err) -> slice<error> {
  slice<error> errs{};
  errs = eo::append(errs, {err});
  if (auto [x, ok] = eo::type_assert_ok<unwrapper>(err); ok) {
    err = x.Unwrap();
    if (err == nullptr) {
      return errs;
    }
    auto _eo_call_0 = unwrapAll(err);
    errs = eo::append_slice(errs, _eo_call_0);
  } else if (auto [x, ok] = eo::type_assert_ok<multiUnwrapper>(err); ok) {
    for (auto err : x.Unwrap()) {
      auto _eo_call_1 = unwrapAll(err);
      errs = eo::append_slice(errs, _eo_call_1);
    }
  }
  return errs;
}

auto buildErrorChainString(error err, bool withType) -> std::string {
  if (err == nullptr) {
    return ""s;
  }

  std::string chain{};
  auto errs = unwrapAll(err);
  for (auto i = int64_t{0}; i < eo::len(errs); i++) {
    if (i != 0) {
      chain += "\n\t"s;
    }
    chain += fmt::Sprintf("%q"s, eo::at(errs, i).Error());
    if (withType) {
      chain += fmt::Sprintf(" (%T)"s, eo::at(errs, i));
    }
  }
  return chain;
}

} // namespace github_com_stretchr_testify_assert
