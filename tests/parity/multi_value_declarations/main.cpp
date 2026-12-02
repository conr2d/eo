// Declarations of several values that are not one call: separate declarations when every operand
// on the left is new, and temporaries otherwise, which read the right side before any operand on
// the left is declared or assigned.
#include <eo/errors.h>
#include <eo/fmt.h>

#include <cstdint>
#include <string>
#include <tuple>

using namespace eo;

slice<std::string> calls{};

slice<fn<void()>> hooks{};

ptr<int64_t> keep{};

auto f(std::string s, int64_t v) -> int64_t {
  calls = eo::append(calls, {s});
  return v;
}

auto add(int64_t a, int64_t b) -> int64_t {
  return a + b;
}

auto boom() -> int64_t {
  panic("boom"s);
}

// partial redeclares x with a right operand that panics, so x keeps its old value.
auto partial() -> int64_t {
  int64_t out{};
  eo_defer_scope;
  auto x = int64_t{1};
  try {
    eo_defer([&] {
      fmt::Println("recovered:"s, recover());
      out = x;
    });
    auto [_eo_value_0, _eo_value_1] = std::tuple<int64_t, int64_t>{10, boom()};
    x = _eo_value_0;
    auto z = _eo_value_1;
    fmt::Println(z);
    out = x;
    eo_defer_run;
    return out;
  } catch (...) {
    eo_defer_panic;
  }
  return out;
}

func<> eo_main() {
  // Separate declarations.
  auto x = int64_t{1};
  auto y = int64_t{2};
  fmt::Println(x, y);
  auto a = f("a"s, 3);
  auto b = f("b"s, 4);
  fmt::Println(a, b, calls);
  int64_t c = 5;
  int64_t d = 6;
  fmt::Println(c, d);
  auto s = "s"s;
  auto r = int32_t{114};
  auto fl = double{1.5};
  fmt::Println(s, r, fl);
  error e1 = nullptr;
  error e2 = errors::New("e2"s);
  fmt::Println(e1, e2);
  auto m = New<int64_t>(7);
  auto k = int64_t{8};
  keep = m;
  fmt::Println(*keep, k);

  // Separate declarations: the new x and y hide the outer ones that the right side reads.
  {
    auto _eo_shadow_x = y;
    auto _eo_shadow_y = x;
    fmt::Println(_eo_shadow_x, _eo_shadow_y);
  }
  fmt::Println(x, y);

  // Temporaries: x is not new, and z reads its old value.
  auto [_eo_value_0, _eo_value_1] = std::tuple<int64_t, int64_t>{10, x};
  x = _eo_value_0;
  auto z = _eo_value_1;
  fmt::Println(x, z);

  // Temporaries: the blank identifier still evaluates its operand.
  auto [_eo_value_2, _eo_value_3] = std::tuple<int64_t, int64_t>{f("blank"s, 0), 9};
  auto w = _eo_value_3;
  fmt::Println(w, calls);

  // Temporaries: bx is boxed and reused.
  auto bx = New<int64_t>(1);
  hooks = eo::append(hooks, {[=]() mutable { (*bx)++; }});
  auto [_eo_value_4, _eo_value_5] = std::tuple<int64_t, int64_t>{5, *bx};
  *bx = _eo_value_4;
  auto by = _eo_value_5;
  eo::at(hooks, 0)();
  fmt::Println(*bx, by);

  // Temporaries: a var with the blank identifier, and a new boxed variable.
  auto [_eo_value_6, _eo_value_7] = std::tuple<int64_t, std::string>{f("var"s, 0), "v"s};
  auto v = _eo_value_7;
  fmt::Println(v, calls);
  auto [_eo_value_8, _eo_value_9] = std::tuple<int64_t, int64_t>{2, 7};
  auto nb = New<int64_t>(_eo_value_8);
  *bx = _eo_value_9;
  keep = nb;
  fmt::Println(*keep, *bx);

  // Temporaries: _ in the middle, and a variable that a function on the right reads.
  auto msg = "old"s;
  auto read = [=, &msg]() mutable -> std::string { return msg; };
  auto [_eo_value_10, _eo_value_11, _eo_value_12] =
    std::tuple<std::string, int64_t, std::string>{"new"s, f("mid"s, 0), read()};
  msg = _eo_value_10;
  auto got = _eo_value_12;
  fmt::Println(msg, got, calls);

  // Separate declarations: only x is renamed, because the statement reads the outer x.
  {
    auto _eo_shadow_x = int64_t{1};
    auto y = x;
    fmt::Println(_eo_shadow_x, y);
  }

  // All blank: each operand is still evaluated, in order.
  static_cast<void>(f("p"s, 0));
  static_cast<void>(f("q"s, 0));
  fmt::Println(calls);

  // Temporaries: an operand that needs temporaries of its own gets them before the binding.
  auto _eo_call_0 = f("s1"s, 1);
  auto _eo_call_1 = f("s2"s, 2);
  auto _eo_call_2 = add(_eo_call_0, _eo_call_1);
  auto [_eo_value_13, _eo_value_14] = std::tuple<int64_t, std::string>{_eo_call_2, msg + "!"s};
  auto sum = _eo_value_13;
  msg = _eo_value_14;
  fmt::Println(sum, msg, calls);

  // Temporaries: a panic on the right leaves the reused variable unchanged.
  fmt::Println(partial());
  co_return;
}
