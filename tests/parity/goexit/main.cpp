// runtime.Goexit: in a goroutine, through deferred calls that cannot recover it, through nested
// functions, through a panic raised during it and recovered in the same function or in a caller, from
// inside fmt's recover of a String method, and through sync.OnceFunc, whose panic(nil) replaces it.
// The main goroutine then calls Goexit, and another goroutine ends the program.
#include <eo/fmt.h>
#include <eo/os.h>
#include <eo/sync.h>

#include <cstdint>
#include <string>
#include <string_view>

using namespace eo;

struct loud;

struct loud {
  static constexpr std::string_view _eo_name = "main.loud";

  auto operator==(const loud&) const -> bool = default;

  static auto String(loud _eo_receiver) -> std::string;

  using _eo_methods = eo::methods<eo::method<&loud::String, "String">>;
};

// String ends the goroutine that prints a loud, from inside fmt, whose recover does not stop it.
auto loud::String(loud _eo_receiver) -> std::string {
  runtime::Goexit();
  return "loud"s;
}

// run starts f in a goroutine and waits until the goroutine ends.
auto run(std::string name, fn<void()> f) -> func<> {
  auto done = eo::make_chan<bool>();
  go([=]() mutable -> func<> {
    eo_defer_scope;
    try {
      auto _eo_defer_arg_0_0 = done;
      eo_defer([=]() mutable { _eo_defer_arg_0_0.close(); });
      auto _eo_defer_arg_1_0 = name;
      auto _eo_defer_arg_1_1 = std::string{"ended"s};
      eo_defer([=] { fmt::Println(_eo_defer_arg_1_0, _eo_defer_arg_1_1); });
      f();
      fmt::Println("unreachable"s);
      eo_defer_run;
    } catch (...) {
      eo_defer_panic;
    }
    co_return;
  });
  co_await *done;
}

void deferred() {
  eo_defer_scope;
  try {
    eo_defer([&] { fmt::Println("recover:"s, recover()); });
    auto _eo_defer_arg_1_0 = std::string{"deferred"s};
    eo_defer([=] { fmt::Println(_eo_defer_arg_1_0); });
    runtime::Goexit();
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
}

void nested() {
  eo_defer_scope;
  try {
    auto _eo_defer_arg_0_0 = std::string{"outer deferred"s};
    eo_defer([=] { fmt::Println(_eo_defer_arg_0_0); });
    [&]() {
      eo_defer_scope;
      try {
        auto _eo_defer_arg_0_0 = std::string{"inner deferred"s};
        eo_defer([=] { fmt::Println(_eo_defer_arg_0_0); });
        runtime::Goexit();
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
    }();
    fmt::Println("unreachable"s);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
}

// A deferred call panics during the Goexit, and a later one recovers the panic: the Goexit goes on.
void panicDuring() {
  eo_defer_scope;
  try {
    auto _eo_defer_arg_0_0 = std::string{"still exiting"s};
    eo_defer([=] { fmt::Println(_eo_defer_arg_0_0); });
    eo_defer([&] { fmt::Println("recovered:"s, recover()); });
    eo_defer([&] { panic("during goexit"s); });
    runtime::Goexit();
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
}

// The same, with the panic recovered by a calling function.
void panicDuringCaller() {
  eo_defer_scope;
  try {
    auto _eo_defer_arg_0_0 = std::string{"caller still exiting"s};
    eo_defer([=] { fmt::Println(_eo_defer_arg_0_0); });
    eo_defer([&] { fmt::Println("caller recovered:"s, recover()); });
    [&]() {
      eo_defer_scope;
      try {
        auto _eo_defer_arg_0_0 = std::string{"callee deferred"s};
        eo_defer([=] { fmt::Println(_eo_defer_arg_0_0); });
        eo_defer([&] { panic("during goexit in callee"s); });
        runtime::Goexit();
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
    }();
    fmt::Println("unreachable"s);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
}

// A deferred call calls Goexit during a panic, and a later one panics: the caller recovers that
// panic, and the Goexit goes on.
void goexitDuringPanic() {
  eo_defer_scope;
  try {
    auto _eo_defer_arg_0_0 = std::string{"caller of panicking callee still exiting"s};
    eo_defer([=] { fmt::Println(_eo_defer_arg_0_0); });
    eo_defer([&] { fmt::Println("caller recovered:"s, recover()); });
    [&]() {
      eo_defer_scope;
      try {
        eo_defer([&] { panic("after goexit"s); });
        eo_defer([&] { runtime::Goexit(); });
        panic("before goexit"s);
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
    }();
    fmt::Println("unreachable"s);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
}

// A panic in a function that a deferred call calls during a Goexit, recovered in that function: the
// deferred call goes on, as in Go, and so does the Goexit after it.
void recoveredBelow() {
  eo_defer_scope;
  try {
    eo_defer([&] {
      [&]() {
        eo_defer_scope;
        try {
          eo_defer([&] { fmt::Println("recovered below:"s, recover()); });
          panic("below"s);
          eo_defer_run;
        } catch (...) {
          eo_defer_panic;
        }
      }();
      fmt::Println("deferred call goes on"s);
    });
    runtime::Goexit();
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
}

void printing() {
  fmt::Println("prints"s, loud{});
}

void once() {
  auto f = sync::OnceFunc(runtime::Goexit);
  for (auto i = int64_t{0}; i < 2; i++) {
    [&]() {
      eo_defer_scope;
      try {
        eo_defer([&] {
          auto r = recover();
          fmt::Printf("%T %v\n"s, r, r);
        });
        f();
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
    }();
  }
}

func<> eo_main() {
  eo_defer_scope;
  try {
    co_await run("deferred"s, deferred);
    co_await run("nested"s, nested);
    co_await run("panic during"s, panicDuring);
    co_await run("panic during, caller"s, panicDuringCaller);
    co_await run("goexit during panic"s, goexitDuringPanic);
    co_await run("recovered below"s, recoveredBelow);
    co_await run("printing"s, printing);
    co_await run("once"s, []() {
      once();
      runtime::Goexit();
    });
    go([]() -> func<> {
      co_await *eo::make_chan<bool>(1);
      co_return;
    });
    auto done = eo::make_chan<bool>();
    go([=]() mutable -> func<> {
      co_await *done;
      fmt::Println("main has exited"s);
      os::Exit(3);
      co_return;
    });
    auto _eo_defer_arg_0_0 = done;
    eo_defer([=]() mutable { _eo_defer_arg_0_0.close(); });
    auto _eo_defer_arg_1_0 = std::string{"main deferred"s};
    eo_defer([=] { fmt::Println(_eo_defer_arg_1_0); });
    runtime::Goexit();
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}
