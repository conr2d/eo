// Command testify runs tests that call the assertions of testify's assert and require packages that
// raft's tests call, passing and failing, with go test's -test.v output. normalize.cmake rewrites the
// source positions and the error traces, which the translation does not have.
#include "github.com/conr2d/raft/tests/testify/package.h"

namespace github_com_conr2d_raft_tests_testify {

error errBase = errors::New("base"s);

auto matchString(std::string pat, std::string str) -> std::tuple<bool, error> {
  auto [re, err] = regexp::Compile(pat);
  if (err != nullptr) {
    return {false, err};
  }
  return {regexp::Regexp::MatchString(re, str), nullptr};
}

auto TestPassing(ptr<testing::T> t) -> func<> {
  fmt::Println(assert::Equal(t, int64_t{1}, int64_t{1}, nullptr));
  fmt::Println(assert::Equal(t, slice<uint8_t>{}, slice<uint8_t>{}, nullptr));
  fmt::Println(assert::Equal(t, slice<uint8_t>::of({1, 2}), slice<uint8_t>::of({1, 2}), nullptr));
  fmt::Println(assert::Equal(t,
    entry{.Term = 1, .Index = 2, .Data = eo::bytes_from_string("x"s)},
    entry{.Term = 1, .Index = 2, .Data = eo::bytes_from_string("x"s)},
    nullptr));
  fmt::Println(assert::Equal(t, New<entry>(entry{.Term = 3}), New<entry>(entry{.Term = 3}), nullptr));
  fmt::Println(assert::Equal(t,
    slice<ptr<entry>>::of({New<entry>(entry{.Index = 1}), New<entry>(entry{.Index = 2})}),
    slice<ptr<entry>>::of({New<entry>(entry{.Index = 1}), New<entry>(entry{.Index = 2})}),
    nullptr));
  fmt::Println(assert::Equal(t, map<uint64_t, bool>::of({{1, true}}), map<uint64_t, bool>::of({{1, true}}), nullptr));
  fmt::Println(assert::NotEqual(t, uint64_t{1}, int64_t{1}, nullptr));
  fmt::Println(assert::NotEqual(t, entry{.Term = 1}, entry{.Term = 2}, nullptr));
  auto _eo_call_0 = assert::True(t, true, nullptr);
  auto _eo_call_1 = assert::False(t, false, nullptr);
  fmt::Println(_eo_call_0, _eo_call_1);
  auto _eo_call_2 = assert::Len(t, slice<int64_t>::of({1, 2, 3}), 3, nullptr);
  auto _eo_call_3 = assert::Len(t, "ab"s, 2, nullptr);
  auto _eo_call_4 = assert::Len(t, map<int64_t, int64_t>::of({{1, 1}}), 1, nullptr);
  fmt::Println(_eo_call_2, _eo_call_3, _eo_call_4);
  auto _eo_call_5 = assert::Empty(t, nullptr, nullptr);
  auto _eo_call_6 = assert::Empty(t, slice<int64_t>::of({}), nullptr);
  auto _eo_call_7 = assert::Empty(t, int64_t{0}, nullptr);
  auto _eo_call_8 = assert::Empty(t, ""s, nullptr);
  auto _eo_call_9 = assert::Empty(t, entry{}, nullptr);
  fmt::Println(_eo_call_5, _eo_call_6, _eo_call_7, _eo_call_8, _eo_call_9);
  ptr<entry> nilEntry{};
  auto _eo_call_10 = assert::Empty(t, nilEntry, nullptr);
  auto _eo_call_11 = assert::Empty(t, New<entry>(entry{}), nullptr);
  fmt::Println(_eo_call_10, _eo_call_11);
  auto _eo_call_12 = assert::NotEmpty(t, slice<int64_t>::of({1}), nullptr);
  auto _eo_call_13 = assert::NotEmpty(t, New<entry>(entry{.Term = 1}), nullptr);
  fmt::Println(_eo_call_12, _eo_call_13);
  auto _eo_call_14 = assert::Zero(t, int64_t{0}, nullptr);
  auto _eo_call_15 = assert::Zero(t, entry{}, nullptr);
  auto _eo_call_16 = assert::Zero(t, nullptr, nullptr);
  auto _eo_call_17 = assert::NotZero(t, uint64_t{5}, nullptr);
  fmt::Println(_eo_call_14, _eo_call_15, _eo_call_16, _eo_call_17);
  auto _eo_call_18 = assert::Nil(t, nullptr, nullptr);
  auto _eo_call_19 = assert::Nil(t, nilEntry, nullptr);
  auto _eo_call_20 = assert::Nil(t, slice<uint8_t>{}, nullptr);
  auto _eo_call_21 = assert::NotNil(t, New<entry>(entry{}), nullptr);
  fmt::Println(_eo_call_18, _eo_call_19, _eo_call_20, _eo_call_21);
  auto _eo_call_22 = assert::NoError(t, nullptr, nullptr);
  auto _eo_call_23 = assert::Error(t, errBase, nullptr);
  fmt::Println(_eo_call_22, _eo_call_23);
  fmt::Println(assert::ErrorIs(t, fmt::Errorf("wrapped: %w"s, errBase), errBase, nullptr));
  auto _eo_call_24 = assert::LessOrEqual(t, 0.25, 0.3, nullptr);
  auto _eo_call_25 = assert::LessOrEqual(t, int64_t{2}, int64_t{2}, nullptr);
  auto _eo_call_26 = assert::GreaterOrEqual(t, uint64_t{3}, uint64_t{2}, nullptr);
  fmt::Println(_eo_call_24, _eo_call_25, _eo_call_26);
  fmt::Println(co_await assert::Panics(
    t,
    []() -> func<> {
      panic("x"s);
      co_return;
    },
    nullptr));
  require::Equal(t, int64_t{1}, int64_t{1}, nullptr);
  require::NotEqual(t, int64_t{1}, int64_t{2}, nullptr);
  require::NoError(t, nullptr, nullptr);
  require::Len(t, slice<int64_t>::of({1}), 1, nullptr);
  require::True(t, true, nullptr);
  require::False(t, false, nullptr);
  require::Zero(t, int64_t{0}, nullptr);
  require::Empty(t, slice<int64_t>::of({}), nullptr);
  require::NotEmpty(t, slice<int64_t>::of({1}), nullptr);
  require::Nil(t, nullptr, nullptr);
  co_await require::Panics(
    t,
    []() -> func<> {
      panic("y"s);
      co_return;
    },
    nullptr);
  require::ErrorIs(t, errBase, errBase, nullptr);
  fmt::Println("passing done"s);
  co_return;
}

auto TestFailing(ptr<testing::T> t) -> func<> {
  co_await testing::T::Run(t, "Equal"s, [=](ptr<testing::T> t) mutable -> func<> {
    fmt::Println(assert::Equal(t, int64_t{1}, int64_t{2}, nullptr));
    fmt::Println(assert::Equal(t, uint64_t{1}, int64_t{1}, slice<any>::of({"with %s"s, "args"s})));
    fmt::Println(assert::Equal(t, 1.5, 2.5, slice<any>::of({"one message"s})));
    fmt::Println(assert::NotEqual(t, int64_t{3}, int64_t{3}, nullptr));
    co_return;
  });
  co_await testing::T::Run(t, "Bool"s, [=](ptr<testing::T> t) mutable -> func<> {
    auto _eo_call_0 = assert::True(t, false, nullptr);
    auto _eo_call_1 = assert::False(t, true, slice<any>::of({int64_t{42}}));
    fmt::Println(_eo_call_0, _eo_call_1);
    co_return;
  });
  co_await testing::T::Run(t, "Len"s, [=](ptr<testing::T> t) mutable -> func<> {
    auto _eo_call_0 = assert::Len(t, slice<int64_t>::of({1, 2}), 3, nullptr);
    auto _eo_call_1 = assert::Len(t, int64_t{5}, 1, nullptr);
    fmt::Println(_eo_call_0, _eo_call_1);
    co_return;
  });
  co_await testing::T::Run(t, "Empty"s, [=](ptr<testing::T> t) mutable -> func<> {
    auto _eo_call_0 = assert::Empty(t, slice<int64_t>::of({1}), nullptr);
    auto _eo_call_1 = assert::NotEmpty(t, int64_t{0}, nullptr);
    auto _eo_call_2 = assert::Zero(t, int64_t{7}, nullptr);
    auto _eo_call_3 = assert::NotZero(t, int64_t{0}, nullptr);
    fmt::Println(_eo_call_0, _eo_call_1, _eo_call_2, _eo_call_3);
    co_return;
  });
  co_await testing::T::Run(t, "Nil"s, [=](ptr<testing::T> t) mutable -> func<> {
    auto _eo_call_0 = assert::Nil(t, int64_t{5}, nullptr);
    auto _eo_call_1 = assert::NotNil(t, nullptr, nullptr);
    fmt::Println(_eo_call_0, _eo_call_1);
    co_return;
  });
  co_await testing::T::Run(t, "Errors"s, [=](ptr<testing::T> t) mutable -> func<> {
    auto _eo_call_0 = assert::NoError(t, errBase, nullptr);
    auto _eo_call_1 = assert::Error(t, nullptr, nullptr);
    fmt::Println(_eo_call_0, _eo_call_1);
    fmt::Println(assert::ErrorIs(t, fmt::Errorf("wrapped: %w"s, errors::New("other"s)), errBase, nullptr));
    fmt::Println(assert::ErrorIs(t, nullptr, errBase, nullptr));
    co_return;
  });
  co_await testing::T::Run(t, "Compare"s, [=](ptr<testing::T> t) mutable -> func<> {
    auto _eo_call_0 = assert::LessOrEqual(t, 0.5, 0.3, nullptr);
    auto _eo_call_1 = assert::LessOrEqual(t, int64_t{1}, uint64_t{2}, nullptr);
    auto _eo_call_2 = assert::GreaterOrEqual(t, "a"s, "b"s, nullptr);
    fmt::Println(_eo_call_0, _eo_call_1, _eo_call_2);
    co_return;
  });
  co_await testing::T::Run(t, "Panics"s, [=](ptr<testing::T> t) mutable -> func<> {
    auto _eo_call_0 = co_await assert::Panics(t, nullptr, nullptr);
    if (!_eo_call_0) {
      _eo_call_0 = true;
    }
    fmt::Println(_eo_call_0);
    co_return;
  });
  co_await testing::T::Run(t, "require"s, [=](ptr<testing::T> t) mutable -> func<> {
    eo_defer_scope;
    try {
      auto _eo_defer_arg_0_0 = std::string{"deferred in require"s};
      eo_defer([=] { fmt::Println(_eo_defer_arg_0_0); });
      require::Equal(t, int64_t{1}, int64_t{2}, slice<any>::of({"stops here"s}));
      fmt::Println("unreachable"s);
      eo_defer_run;
    } catch (...) {
      eo_defer_panic;
    }
    co_return;
  });
  co_await testing::T::Run(t, "require Len"s, [=](ptr<testing::T> t) mutable -> func<> {
    require::Len(t, slice<int64_t>::of({}), 1, nullptr);
    fmt::Println("unreachable"s);
    co_return;
  });
  co_await testing::T::Run(t, "require NoError"s, [=](ptr<testing::T> t) mutable -> func<> {
    require::NoError(t, errBase, nullptr);
    fmt::Println("unreachable"s);
    co_return;
  });
}

func<> eo_main() {
  os::Args = eo::append(os::Args, {"-test.v"s});
  auto _eo_list_0 = slice<testing::InternalTest>::of({
    testing::InternalTest{"TestPassing"s, TestPassing},
    testing::InternalTest{"TestFailing"s, TestFailing},
  });
  co_await testing::Main(matchString, _eo_list_0, nullptr, nullptr);
}

} // namespace github_com_conr2d_raft_tests_testify

func<> eo_main() {
  co_await github_com_conr2d_raft_tests_testify::eo_main();
}
