// A deferred coroutine call: a method that waits for a goroutine, a function that sends, a function
// literal that sleeps, and WaitGroup.Wait, mixed with plain deferred calls. They run at a normal
// return, during a panic that an earlier deferred call recovers, when a deferred call panics, and
// during a Goexit.
#include <eo/fmt.h>
#include <eo/runtime.h>
#include <eo/sync.h>
#include <eo/time.h>

#include <cstdint>
#include <string>
#include <string_view>

using namespace eo;

// node stops as raft's Node does: Stop hands a request to the run goroutine and waits until it ends.
struct node;

struct node {
  static constexpr std::string_view _eo_name = "main.node";

  chan<empty_struct> stopc{};
  chan<empty_struct> done{};

  auto operator==(const node&) const -> bool = default;

  static auto run(ptr<node> n, std::string name) -> func<>;
  static auto Stop(ptr<node> n) -> func<>;

  using _eo_methods = eo::methods<eo::method<&node::Stop, "Stop">, eo::method<&node::run, "run">>;
};

auto newNode(std::string name) -> ptr<node> {
  auto n = New<node>(node{.stopc = eo::make_chan<empty_struct>(), .done = eo::make_chan<empty_struct>()});
  auto _eo_go_receiver_0 = n;
  std::string _eo_go_arg_0_0 = name;
  go([=]() mutable { return node::run(_eo_go_receiver_0, _eo_go_arg_0_0); });
  return n;
}

auto node::run(ptr<node> n, std::string name) -> func<> {
  co_await *n->stopc;
  fmt::Println("stopping"s, name);
  n->done.close();
}

auto node::Stop(ptr<node> n) -> func<> {
  switch (auto select = Select{n->stopc << empty_struct{}, *n->done}; co_await select.index()) {
  case 0: {
    break;
  }
  case 1: {
    co_return;
  }
  }
  co_await *n->done;
}

auto send(chan<int64_t> ch, int64_t v) -> func<> {
  co_await (ch << v);
}

// The deferred Stop runs after the return value is set and before the caller sees it.
auto useNode() -> func<int64_t> {
  int64_t _eo_result_0{};
  eo_defer_scope;
  auto n = newNode("a"s);
  try {
    auto _eo_defer_receiver_0 = n;
    eo_defer_co([=] { return node::Stop(_eo_defer_receiver_0); });
    fmt::Println("using a"s);
    _eo_result_0 = 42;
    co_await eo_defer_run_co;
    co_return _eo_result_0;
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
  co_return _eo_result_0;
}

// The arguments of a deferred coroutine call are evaluated at the defer statement, and the deferred
// calls run last in, first out, whether coroutines or not.
auto ordered(chan<int64_t> ch) -> func<> {
  eo_defer_scope;
  int64_t x = 1;
  try {
    auto _eo_defer_arg_0_0 = std::string{"plain, deferred first"s};
    eo_defer([=] { fmt::Println(_eo_defer_arg_0_0); });
    auto _eo_defer_arg_1_0 = ch;
    auto _eo_defer_arg_1_1 = x;
    eo_defer_co([=] { return send(_eo_defer_arg_1_0, _eo_defer_arg_1_1); });
    auto _eo_defer_arg_2_0 = std::string{"plain, deferred last"s};
    eo_defer([=] { fmt::Println(_eo_defer_arg_2_0); });
    x = 2;
    fmt::Println("x is"s, x);
    co_await eo_defer_run_co;
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
  co_return;
}

// A deferred function literal that blocks.
auto literal() -> func<std::string> {
  std::string s{};
  eo_defer_scope;
  try {
    eo_defer_co([&]() -> func<> {
      co_await time::Sleep(time::Duration{1000000});
      s += " and slept"s;
    });
    s = "returned"s;
    co_await eo_defer_run_co;
    co_return s;
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
  co_return s;
}

// A panic runs the deferred coroutine call and goes on to the caller, whose deferred recover stops
// it.
auto stopsThenPanics() -> func<> {
  eo_defer_scope;
  auto n = newNode("b"s);
  try {
    auto _eo_defer_receiver_0 = n;
    eo_defer_co([=] { return node::Stop(_eo_defer_receiver_0); });
    panic("boom"s);
    co_await eo_defer_run_co;
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
  co_return;
}

auto panicking() -> func<any> {
  any r{};
  eo_defer_scope;
  try {
    eo_defer([&] { r = recover(); });
    co_await stopsThenPanics();
    r = any{"unreachable"s};
    eo_defer_run;
    co_return r;
  } catch (...) {
    eo_defer_panic;
  }
  co_return r;
}

// A deferred coroutine call that panics replaces the panic, and the remaining calls still run.
auto replaced() -> func<any> {
  any r{};
  eo_defer_scope;
  try {
    eo_defer([&] { r = recover(); });
    auto _eo_defer_arg_1_0 = std::string{"runs after the second panic"s};
    eo_defer([=] { fmt::Println(_eo_defer_arg_1_0); });
    eo_defer_co([&]() -> func<> {
      auto ch = eo::make_chan<int64_t>(1);
      co_await (ch << 1);
      co_await *ch;
      panic("second"s);
    });
    panic("first"s);
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
  co_return r;
}

// A deferred call that panics at a normal return.
auto panicsAtReturn() -> func<any> {
  any r{};
  eo_defer_scope;
  try {
    eo_defer([&] { r = recover(); });
    auto n = newNode("c"s);
    auto _eo_defer_receiver_1 = n;
    eo_defer_co([=] { return node::Stop(_eo_defer_receiver_1); });
    eo_defer_co([&]() -> func<> {
      co_await time::Sleep(time::Duration{1000000});
      panic("at return"s);
    });
    r = nullptr;
    co_await eo_defer_run_co;
    co_return r;
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
  co_return r;
}

// Goexit runs the deferred coroutine calls of every function it leaves.
auto stopsThenGoexits() -> func<> {
  eo_defer_scope;
  auto n = newNode("d"s);
  try {
    auto _eo_defer_receiver_0 = n;
    eo_defer_co([=] { return node::Stop(_eo_defer_receiver_0); });
    runtime::Goexit();
    co_await eo_defer_run_co;
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
  co_return;
}

auto goexiting(chan<bool> done) -> func<> {
  eo_defer_scope;
  try {
    auto _eo_defer_arg_0_0 = done;
    eo_defer([=]() mutable { _eo_defer_arg_0_0.close(); });
    co_await stopsThenGoexits();
    fmt::Println("unreachable after Goexit"s);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

// defer wg.Wait() waits for the workers before the function returns.
auto waits() -> func<> {
  eo_defer_scope;
  auto wg = New<sync::WaitGroup>();
  wg->Add(1);
  try {
    auto _eo_defer_receiver_0 = wg;
    eo_defer_co([=] { return _eo_defer_receiver_0->Wait(); });
    go([=]() mutable -> func<> {
      co_await time::Sleep(time::Duration{1000000});
      fmt::Println("worker done"s);
      wg->Done();
    });
    fmt::Println("returning from waits"s);
    co_await eo_defer_run_co;
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
  co_return;
}

func<> eo_main() {
  fmt::Println("useNode returned"s, co_await useNode());
  auto ch = eo::make_chan<int64_t>(1);
  co_await ordered(ch);
  fmt::Println("sent"s, co_await *ch);
  fmt::Println(co_await literal());
  fmt::Println("recovered"s, co_await panicking());
  fmt::Println("recovered"s, co_await replaced());
  fmt::Println("recovered"s, co_await panicsAtReturn());
  auto done = eo::make_chan<bool>();
  chan<bool> _eo_go_arg_0_0 = done;
  go([=]() mutable { return goexiting(_eo_go_arg_0_0); });
  co_await *done;
  fmt::Println("goexit done"s);
  co_await waits();
  fmt::Println("waits returned"s);
}
