// The testing package: logs, errors, Fatal and Skip with deferred calls, a skip after a failure,
// subtests with rewritten, duplicate, and empty names, a failing nested subtest, cleanups, Helper, a
// subtest that calls FailNow on its parent, a helper that takes a testing.TB, cleanups that call
// Goexit and FailNow, a test's context, and the -test.v and -test.skip flags, which main adds to
// os.Args.
// normalize.cmake rewrites Go's source positions and the durations.
#include <eo/context.h>
#include <eo/fmt.h>
#include <eo/os.h>
#include <eo/regexp.h>
#include <eo/testing.h>

#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

auto matchString(std::string pat, std::string str) -> std::tuple<bool, error> {
  auto [re, err] = regexp::Compile(pat);
  if (err != nullptr) {
    return {false, err};
  }
  return {regexp::Regexp::MatchString(re, str), nullptr};
}

auto TestPass(ptr<testing::T> t) -> func<> {
  testing::T::Log(t, slice<any>::of({"one"s, int64_t{2}}));
  testing::T::Logf(t, "multi\nline %d"s, slice<any>::of({int64_t{3}}));
  testing::T::Logf(t, "no newline added\n"s, slice<any>{});
  co_return;
}

auto TestErrors(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  try {
    auto _eo_defer_arg_0_0 = std::string{"deferred in TestErrors"s};
    eo_defer([=] { fmt::Println(_eo_defer_arg_0_0); });
    testing::T::Error(t, slice<any>::of({"first"s, "error"s}));
    testing::T::Errorf(t, "second %q"s, slice<any>::of({"error"s}));
    fmt::Println("failed:"s, testing::T::Failed(t));
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

auto TestFatal(ptr<testing::T> t) -> func<> {
  eo_defer_scope;
  try {
    auto _eo_defer_arg_0_0 = std::string{"deferred after Fatal"s};
    eo_defer([=] { fmt::Println(_eo_defer_arg_0_0); });
    testing::T::Fatalf(t, "stop %d"s, slice<any>::of({int64_t{1}}));
    fmt::Println("unreachable"s);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

auto TestSkip(ptr<testing::T> t) -> func<> {
  testing::T::Skip(t, slice<any>::of({"skipping"s, "now"s}));
  fmt::Println("unreachable"s);
  co_return;
}

auto TestSkipAfterFail(ptr<testing::T> t) -> func<> {
  testing::T::Error(t, slice<any>::of({"fail first"s}));
  testing::T::SkipNow(t);
  co_return;
}

auto TestSubtests(ptr<testing::T> t) -> func<> {
  testing::T::Cleanup(t, [=]() mutable -> func<> {
    fmt::Println("cleanup 1 of"s, testing::T::Name(t));
    co_return;
  });
  testing::T::Cleanup(t, [=]() mutable -> func<> {
    fmt::Println("cleanup 2 of"s, testing::T::Name(t));
    co_return;
  });
  auto ok = co_await testing::T::Run(t, "a b"s, [=](ptr<testing::T> t) mutable -> func<> {
    fmt::Println("in"s, testing::T::Name(t));
    co_return;
  });
  fmt::Println("a b ok:"s, ok);
  co_await testing::T::Run(t, "dup"s, [=](ptr<testing::T> t) mutable -> func<> {
    fmt::Println("in"s, testing::T::Name(t));
    co_return;
  });
  co_await testing::T::Run(t, "dup"s, [=](ptr<testing::T> t) mutable -> func<> {
    fmt::Println("in"s, testing::T::Name(t));
    co_return;
  });
  co_await testing::T::Run(t, "dup#01"s, [=](ptr<testing::T> t) mutable -> func<> {
    fmt::Println("in"s, testing::T::Name(t));
    co_return;
  });
  co_await testing::T::Run(t, ""s, [=](ptr<testing::T> t) mutable -> func<> {
    fmt::Println("in"s, testing::T::Name(t));
    co_return;
  });
  co_await testing::T::Run(t, "tab\tandé"s, [=](ptr<testing::T> t) mutable -> func<> {
    fmt::Println("in"s, testing::T::Name(t));
    co_return;
  });
  ok = co_await testing::T::Run(t, "fails"s, [=](ptr<testing::T> t) mutable -> func<> {
    testing::T::Cleanup(t, [=]() mutable -> func<> {
      fmt::Println("cleanup of"s, testing::T::Name(t));
      co_return;
    });
    co_await testing::T::Run(t, "nested"s, [=](ptr<testing::T> t) mutable -> func<> {
      testing::T::Log(t, slice<any>::of({"nested log"s}));
      testing::T::Fatal(t, slice<any>::of({"nested fatal"s}));
      co_return;
    });
    testing::T::Log(t, slice<any>::of({"after nested"s}));
  });
  fmt::Println("fails ok:"s, ok);
  co_await testing::T::Run(t, "excluded"s, [=](ptr<testing::T> t) mutable -> func<> {
    fmt::Println("unreachable"s);
    co_return;
  });
  testing::T::Log(t, slice<any>::of({"end of subtests"s}));
}

auto TestHelper(ptr<testing::T> t) -> func<> {
  auto helper = [=]() mutable {
    testing::T::Helper(t);
    testing::T::Log(t, slice<any>::of({"from helper"s}));
  };
  helper();
  co_return;
}

auto TestFailNowParent(ptr<testing::T> t) -> func<> {
  co_await testing::T::Run(t, "child"s, [=](ptr<testing::T> c) mutable -> func<> {
    testing::T::FailNow(t);
    co_return;
  });
  fmt::Println("unreachable"s);
}

struct reporter;
struct helper;

// reporter and helper are interfaces that a *testing.T implements, as testify's TestingT.
struct reporter : interface<reporter> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "main.reporter";

  auto Errorf(std::string format, slice<any> args) const -> void;

  using _eo_methods = eo::methods<eo::method<&reporter::Errorf, "Errorf">>;
};

struct helper : interface<helper> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "main.helper";

  auto Helper() const -> void;

  using _eo_methods = eo::methods<eo::method<&helper::Helper, "Helper">>;
};

auto reporter::Errorf(std::string format, slice<any> args) const -> void {
  return _eo_call<&reporter::Errorf>(format, args);
}

auto helper::Helper() const -> void {
  return _eo_call<&helper::Helper>();
}

void report(reporter r) {
  if (auto [h, ok] = eo::type_assert_ok<helper>(r); ok) {
    h.Helper();
  }
  r.Errorf("via %s"s, slice<any>::of({"interface"s}));
}

auto TestInterface(ptr<testing::T> t) -> func<> {
  report(t);
  co_return;
}

// check reports through a testing.TB.
void check(testing::TB tb, bool ok, std::string what) {
  tb.Helper();
  if (!ok) {
    auto _eo_call_0 = tb.Name();
    tb.Errorf("%s: check failed in %s"s, slice<any>::of({what, _eo_call_0}));
  }
  tb.Cleanup([=]() mutable -> func<> {
    auto _eo_call_0 = tb.Name();
    auto _eo_call_1 = tb.Failed();
    fmt::Println("cleanup through TB of"s, _eo_call_0, _eo_call_1);
    co_return;
  });
}

auto TestTB(ptr<testing::T> t) -> func<> {
  check(t, true, "first"s);
  check(t, false, "second"s);
  co_return;
}

// A cleanup that calls Goexit: the remaining cleanups still run, and the test passes.
auto TestCleanupGoexit(ptr<testing::T> t) -> func<> {
  testing::T::Cleanup(t, [=]() mutable -> func<> {
    fmt::Println("cleanup after goexit"s);
    co_return;
  });
  testing::T::Cleanup(t, [=]() mutable -> func<> {
    runtime::Goexit();
    co_return;
  });
  co_return;
}

// A cleanup that calls FailNow while the test panics: the Goexit replaces the panic, and the test
// fails without ending the program.
auto TestCleanupFailNowPanic(ptr<testing::T> t) -> func<> {
  testing::T::Cleanup(t, [=]() mutable -> func<> {
    fmt::Println("cleanup after FailNow"s);
    co_return;
  });
  testing::T::Cleanup(t, [=]() mutable -> func<> {
    testing::T::FailNow(t);
    co_return;
  });
  panic("replaced"s);
  co_return;
}

// The context of a test is canceled just before its cleanups run, and a subtest has its own.
auto TestContext(ptr<testing::T> t) -> func<> {
  auto ctx = testing::T::Context(t);
  fmt::Println("err before cleanup:"s, ctx.Err());
  testing::T::Cleanup(t, [=]() mutable -> func<> {
    co_await *ctx.Done();
    auto _eo_call_0 = ctx.Err();
    auto _eo_call_1 = testing::T::Context(t).Err();
    fmt::Println("err in cleanup:"s, _eo_call_0, _eo_call_1);
  });
  auto sub = New<context::Context>();
  co_await testing::T::Run(t, "sub"s, [=](ptr<testing::T> t) mutable -> func<> {
    *sub = testing::T::Context(t);
    auto _eo_call_2 = (*sub).Err();
    auto _eo_call_3 = ctx.Err();
    fmt::Println("sub err:"s, _eo_call_2, _eo_call_3);
    co_return;
  });
  auto _eo_call_4 = (*sub).Err();
  auto _eo_call_5 = ctx.Err();
  fmt::Println("sub err after sub:"s, _eo_call_4, _eo_call_5);
  testing::TB tb = t;
  fmt::Println("TB err:"s, tb.Context().Err());
  auto done = eo::make_chan<empty_struct>();
  go([=]() mutable -> func<> {
    co_await *ctx.Done();
    fmt::Println("goroutine saw"s, ctx.Err());
    done.close();
  });
  testing::T::Cleanup(t, [=]() mutable -> func<> { co_await *done; });
  co_return;
}

auto TestLast(ptr<testing::T> t) -> func<> {
  fmt::Println("last ran"s);
  co_return;
}

func<> eo_main() {
  os::Args = eo::append(os::Args, {"-test.v"s, "-test.skip=TestSubtests/excluded"s});
  auto _eo_list_0 = slice<testing::InternalTest>::of({
    testing::InternalTest{"TestPass"s, TestPass},
    testing::InternalTest{"TestErrors"s, TestErrors},
    testing::InternalTest{"TestFatal"s, TestFatal},
    testing::InternalTest{"TestSkip"s, TestSkip},
    testing::InternalTest{"TestSkipAfterFail"s, TestSkipAfterFail},
    testing::InternalTest{"TestSubtests"s, TestSubtests},
    testing::InternalTest{"TestHelper"s, TestHelper},
    testing::InternalTest{"TestFailNowParent"s, TestFailNowParent},
    testing::InternalTest{"TestInterface"s, TestInterface},
    testing::InternalTest{"TestTB"s, TestTB},
    testing::InternalTest{"TestCleanupGoexit"s, TestCleanupGoexit},
    testing::InternalTest{"TestCleanupFailNowPanic"s, TestCleanupFailNowPanic},
    testing::InternalTest{"TestContext"s, TestContext},
    testing::InternalTest{"TestLast"s, TestLast},
  });
  co_await testing::Main(matchString, _eo_list_0, nullptr, nullptr);
}
