// go and defer statements that call a method of an interface value: the receiver and the arguments
// are evaluated in the launching goroutine, and a nil interface panics there, before the launch.
#include <eo/fmt.h>
#include <eo/sync.h>

#include <cstdint>
#include <string>
#include <string_view>

using namespace eo;

struct Greeter;
struct Sender;
struct english;
struct relay;

struct Greeter : interface<Greeter> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "main.Greeter";

  void Greet(std::string name, int64_t n) const;

  using _eo_methods = eo::methods<eo::method<&Greeter::Greet, "Greet">>;
};

struct Sender : interface<Sender> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "main.Sender";

  auto Send(int64_t v) const -> func<>;

  using _eo_methods = eo::methods<eo::method<&Sender::Send, "Send">>;
};

struct english {
  static constexpr std::string_view _eo_name = "main.english";

  ptr<sync::WaitGroup> wg{};

  auto operator==(const english&) const -> bool = default;

  static void Greet(english e, std::string name, int64_t n);

  using _eo_methods = eo::methods<eo::method<&english::Greet, "Greet">>;
};

struct relay {
  static constexpr std::string_view _eo_name = "main.relay";

  chan<int64_t> ch{};

  auto operator==(const relay&) const -> bool = default;

  static auto Send(ptr<relay> p, int64_t v) -> func<>;

  using _eo_methods = eo::methods<eo::method<&relay::Send, "Send">>;
};

void Greeter::Greet(std::string name, int64_t n) const {
  return _eo_call<&Greeter::Greet>(name, n);
}

auto Sender::Send(int64_t v) const -> func<> {
  return _eo_call<&Sender::Send>(v);
}

void english::Greet(english e, std::string name, int64_t n) {
  fmt::Println("hello"s, name, n);
  if (e.wg != nullptr) {
    e.wg->Done();
  }
}

auto relay::Send(ptr<relay> p, int64_t v) -> func<> {
  co_await (p->ch << v);
}

int64_t calls{};

auto next() -> int64_t {
  calls++;
  return calls;
}

void launchNil(Greeter g) {
  eo_defer_scope;
  try {
    eo_defer([&] { fmt::Println("recovered go:"s, recover(), calls); });
    auto _eo_go_receiver_0 = g;
    std::string _eo_go_arg_0_0 = "nobody"s;
    int64_t _eo_go_arg_0_1 = next();
    eo::nil_check(_eo_go_receiver_0);
    go([=]() mutable { return _eo_go_receiver_0.Greet(_eo_go_arg_0_0, _eo_go_arg_0_1); });
    fmt::Println("not reached"s);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
}

void deferNil(Greeter g) {
  eo_defer_scope;
  try {
    eo_defer([&] { fmt::Println("recovered defer:"s, recover(), calls); });
    auto _eo_defer_receiver_1 = g;
    auto _eo_defer_arg_1_0 = std::string{"nobody"s};
    auto _eo_defer_arg_1_1 = next();
    eo::nil_check(_eo_defer_receiver_1);
    eo_defer([=] { _eo_defer_receiver_1.Greet(_eo_defer_arg_1_0, _eo_defer_arg_1_1); });
    fmt::Println("not reached"s);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
}

void deferred(Greeter g) {
  eo_defer_scope;
  auto name = "first"s;
  try {
    auto _eo_defer_receiver_0 = g;
    auto _eo_defer_arg_0_0 = name;
    auto _eo_defer_arg_0_1 = next();
    eo::nil_check(_eo_defer_receiver_0);
    eo_defer([=] { _eo_defer_receiver_0.Greet(_eo_defer_arg_0_0, _eo_defer_arg_0_1); });
    name = "second"s;
    g = english{};
    fmt::Println("body"s, name);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
}

auto send(Sender s, int64_t v) -> func<> {
  eo_defer_scope;
  try {
    auto _eo_defer_receiver_0 = s;
    auto _eo_defer_arg_0_0 = v;
    eo::nil_check(_eo_defer_receiver_0);
    eo_defer_co([=] { return _eo_defer_receiver_0.Send(_eo_defer_arg_0_0); });
    fmt::Println("sending"s, v);
    co_await eo_defer_run_co;
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
}

func<> eo_main() {
  auto wg = New<sync::WaitGroup>();
  wg->Add(1);
  Greeter g = english{.wg = wg};
  auto name = "go"s;
  auto _eo_go_receiver_0 = g;
  std::string _eo_go_arg_0_0 = name;
  int64_t _eo_go_arg_0_1 = next();
  eo::nil_check(_eo_go_receiver_0);
  go([=]() mutable { return _eo_go_receiver_0.Greet(_eo_go_arg_0_0, _eo_go_arg_0_1); });
  name = "changed"s;
  g = nullptr;
  co_await wg->Wait();

  auto p = New<relay>(relay{.ch = eo::make_chan<int64_t>()});
  Sender s = p;
  auto _eo_go_receiver_1 = s;
  int64_t _eo_go_arg_1_0 = 7;
  eo::nil_check(_eo_go_receiver_1);
  go([=]() mutable { return _eo_go_receiver_1.Send(_eo_go_arg_1_0); });
  s = nullptr;
  fmt::Println("received"s, co_await *p->ch);

  deferred(english{});

  Sender _eo_go_arg_2_0 = p;
  int64_t _eo_go_arg_2_1 = 9;
  go([=]() mutable { return send(_eo_go_arg_2_0, _eo_go_arg_2_1); });
  fmt::Println("received"s, co_await *p->ch);

  launchNil(nullptr);
  deferNil(nullptr);
  fmt::Println(name, calls);
  co_return;
}
