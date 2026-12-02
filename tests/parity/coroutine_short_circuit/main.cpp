// Conditions and assignments whose && or || has a right operand that calls a coroutine and a left
// operand that builds a string: the right operand runs only when the left one does not decide the
// result.
#include <eo/fmt.h>

#include <cstdint>
#include <string>

using namespace eo;

slice<std::string> seen{};

auto name(std::string s) -> std::string {
  seen = eo::append(seen, {s});
  return s;
}

// ready and count pass a value through a channel, so each is translated as a coroutine.
auto ready(chan<int64_t> ch, int64_t n) -> func<bool> {
  co_await (ch << n);
  auto _eo_call_0 = fmt::Sprint("r"s, n);
  seen = eo::append(seen, {_eo_call_0});
  co_return co_await *ch > 0;
}

auto count(chan<int64_t> ch, int64_t n) -> func<int64_t> {
  co_await (ch << n);
  auto _eo_call_0 = fmt::Sprint("c"s, n);
  seen = eo::append(seen, {_eo_call_0});
  co_return co_await *ch;
}

func<> eo_main() {
  auto ch = eo::make_chan<int64_t>(1);
  auto _eo_call_0 = name("a"s) == "a"s;
  if (_eo_call_0) {
    _eo_call_0 = co_await ready(ch, 1);
  }
  if (_eo_call_0) {
    fmt::Println("a"s);
  }
  auto _eo_call_1 = name("b"s) == "x"s;
  if (_eo_call_1) {
    _eo_call_1 = co_await ready(ch, 2);
  }
  if (_eo_call_1) {
    fmt::Println("b"s);
  }
  auto _eo_call_2 = name("c"s) != ""s;
  if (!_eo_call_2) {
    _eo_call_2 = co_await ready(ch, 3);
  }
  auto ok = _eo_call_2;
  auto _eo_call_3 = name("d"s) == ""s;
  if (!_eo_call_3) {
    _eo_call_3 = co_await ready(ch, 0);
  }
  auto bad = _eo_call_3;
  fmt::Println(ok, bad);
  auto _eo_call_4 = name("e"s) == "e"s;
  if (_eo_call_4) {
    _eo_call_4 = co_await count(ch, 4) == 4;
  }
  auto _eo_call_5 = _eo_call_4;
  if (_eo_call_5) {
    _eo_call_5 = co_await ready(ch, 5);
  }
  if (_eo_call_5) {
    fmt::Println("e"s);
  }
  if (name("f"s) == "x"s) {
    fmt::Println("f"s);
  } else {
    auto _eo_call_6 = name("g"s) == "x"s;
    if (!_eo_call_6) {
      _eo_call_6 = co_await ready(ch, 6);
    }
    if (_eo_call_6) {
      fmt::Println("g"s);
    }
  }
  for (auto i = int64_t{0};; i++) {
    auto _eo_call_7 = name("h"s) == "h"s;
    if (_eo_call_7) {
      _eo_call_7 = co_await count(ch, i) < 2;
    }
    if (!_eo_call_7) {
      break;
    }
    fmt::Println("loop"s, i);
  }
  fmt::Println(seen);
}
