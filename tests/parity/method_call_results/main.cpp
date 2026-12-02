// Calls h(f()) where h is a method, of a struct or of an interface, or a function value. A nil
// function value, and a nil pointer receiver that the method dereferences, panic after f runs, and a
// call in the receiver runs before f. Go does not order the read of the receiver against f, or a
// call through a nil interface, so the case prints nothing that depends on them.
#include <eo/fmt.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

struct T;
struct I;
struct gate;

struct T {
  static constexpr std::string_view _eo_name = "main.T";

  int64_t n{};

  auto operator==(const T&) const -> bool = default;

  static auto val(T t, int64_t a, std::string b) -> std::string;
  static auto viaPtr(ptr<T> t, int64_t a, std::string b) -> std::string;
  static auto sum(ptr<T> t, int64_t a, int64_t b) -> std::tuple<int64_t, error>;

  using _eo_methods =
    eo::methods<eo::method<&T::val, "val">, eo::method<&T::viaPtr, "viaPtr">, eo::method<&T::sum, "sum">>;
};

struct I : interface<I> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "main.I";

  auto val(int64_t _eo_arg_0, std::string _eo_arg_1) const -> std::string;

  using _eo_methods = eo::methods<eo::method<&I::val, "val">>;
};

// gate holds its total in a channel, so its method add is translated as a coroutine.
struct gate {
  static constexpr std::string_view _eo_name = "main.gate";

  chan<int64_t> ch{};

  auto operator==(const gate&) const -> bool = default;

  static auto add(ptr<gate> g, int64_t a, int64_t b) -> func<int64_t>;

  using _eo_methods = eo::methods<eo::method<&gate::add, "add">>;
};

auto T::val(T t, int64_t a, std::string b) -> std::string {
  return fmt::Sprint("val "s, t.n, " "s, a, b);
}

auto T::viaPtr(ptr<T> t, int64_t a, std::string b) -> std::string {
  return fmt::Sprint("ptr "s, a, b);
}

auto T::sum(ptr<T> t, int64_t a, int64_t b) -> std::tuple<int64_t, error> {
  return {t->n + a + b, nullptr};
}

auto I::val(int64_t _eo_arg_0, std::string _eo_arg_1) const -> std::string {
  return _eo_call<&I::val>(_eo_arg_0, _eo_arg_1);
}

auto gate::add(ptr<gate> g, int64_t a, int64_t b) -> func<int64_t> {
  auto n = co_await *g->ch + a + b;
  co_await (g->ch << n);
  co_return n;
}

auto pair(std::string tag) -> std::tuple<int64_t, std::string> {
  fmt::Println("pair"s, tag);
  return {1, tag};
}

auto quiet() -> std::tuple<int64_t, std::string> {
  return {1, "q"s};
}

auto two() -> std::tuple<int64_t, int64_t> {
  return {2, 3};
}

auto next(int64_t n) -> ptr<T> {
  fmt::Println("next"s, n);
  return New<T>(T{.n = n});
}

// waitTwo is a coroutine: it receives from a channel.
auto waitTwo(chan<int64_t> ch) -> func<std::tuple<int64_t, int64_t>> {
  auto a = co_await *ch;
  co_return std::tuple<int64_t, int64_t>{a, a + 1};
}

void attempt(std::string name, fn<void()> f) {
  eo_defer_scope;
  try {
    eo_defer([&] { fmt::Println(name, "recovered:"s, recover()); });
    f();
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
}

func<> eo_main() {
  ptr<T> p{};
  attempt("value receiver via nil pointer"s, [=]() mutable {
    fmt::Println(
      std::apply([&](int64_t _eo_arg_0, std::string _eo_arg_1) { return T::val(*p, _eo_arg_0, _eo_arg_1); }, quiet()));
  });
  attempt("pointer receiver nil"s, [=]() mutable {
    fmt::Println(
      std::apply([&](int64_t _eo_arg_0, std::string _eo_arg_1) { return T::viaPtr(p, _eo_arg_0, _eo_arg_1); },
        pair("b"s)));
  });
  fn<std::string(int64_t, std::string)> fv{};
  attempt("nil func value"s, [=, &fv]() mutable { fmt::Println(std::apply(fv, pair("d"s))); });

  auto q = New<T>(T{.n = 1});
  fmt::Println(
    std::apply([&](int64_t _eo_arg_0, std::string _eo_arg_1) { return T::val(*q, _eo_arg_0, _eo_arg_1); }, pair("x"s)));
  auto v = T{.n = 3};
  fmt::Println(
    std::apply([&](int64_t _eo_arg_0, std::string _eo_arg_1) { return T::val(v, _eo_arg_0, _eo_arg_1); }, quiet()));
  auto _eo_call_0 = next(5);
  fmt::Println(
    std::apply([&](int64_t _eo_arg_0, std::string _eo_arg_1) { return T::val(*_eo_call_0, _eo_arg_0, _eo_arg_1); },
      pair("z"s)));
  attempt("pointer receiver dereferenced"s, [=]() mutable {
    std::apply(fmt::Println,
      std::apply([&](int64_t _eo_arg_0, int64_t _eo_arg_1) { return T::sum(p, _eo_arg_0, _eo_arg_1); }, two()));
  });
  I i = T{.n = 4};
  fmt::Println(
    std::apply([&](int64_t _eo_arg_0, std::string _eo_arg_1) { return i.val(_eo_arg_0, _eo_arg_1); }, pair("e"s)));
  fv = [_eo_receiver = q](int64_t _eo_arg_0, std::string _eo_arg_1) {
    return T::viaPtr(_eo_receiver, _eo_arg_0, _eo_arg_1);
  };
  fmt::Println(std::apply(fv, pair("f"s)));
  std::apply(fmt::Println,
    std::apply([&](int64_t _eo_arg_0, int64_t _eo_arg_1) { return T::sum(q, _eo_arg_0, _eo_arg_1); }, two()));

  auto g = New<gate>(gate{.ch = eo::make_chan<int64_t>(1)});
  co_await (g->ch << 0);
  fmt::Println(
    co_await std::apply([&](int64_t _eo_arg_0, int64_t _eo_arg_1) { return gate::add(g, _eo_arg_0, _eo_arg_1); },
      two()));
  auto ch = eo::make_chan<int64_t>(1);
  co_await (ch << 10);
  fmt::Println(
    co_await std::apply([&](int64_t _eo_arg_0, int64_t _eo_arg_1) { return gate::add(g, _eo_arg_0, _eo_arg_1); },
      co_await waitTwo(ch)));
}
