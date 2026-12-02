// Calls of coroutines, sends, and conditions whose operands build slices, maps, and arrays from
// braced lists of strings: each list is built before the statement that suspends. A receive in an
// element of a keyed list is saved before the list.
#include <eo/fmt.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

using namespace eo;

struct item;

struct item {
  static constexpr std::string_view _eo_name = "main.item";

  std::string name{};
  slice<std::string> tags{};

  auto operator==(const item&) const -> bool = default;
};

int64_t calls{};

// total, lookup, describe, and countArr pass a value through a channel, so each is translated as a
// coroutine.
auto total(chan<int64_t> ch, slice<std::string> xs) -> func<int64_t> {
  co_await (ch << eo::len(xs));
  auto n = co_await *ch;
  for (auto [_eo_range_key, x] : eo::range(xs)) {
    n += eo::len(x);
  }
  co_return n;
}

auto lookup(chan<int64_t> ch, map<std::string, int64_t> m) -> func<int64_t> {
  co_await (ch << eo::map_get(m, "a"s));
  auto _eo_call_0 = co_await *ch;
  co_return _eo_call_0 + eo::len(m);
}

auto describe(chan<int64_t> ch, ptr<item> it) -> func<std::string> {
  co_await (ch << eo::len(it->tags));
  co_return fmt::Sprint(it->name, co_await *ch, it->tags);
}

auto countArr(chan<int64_t> ch, std::array<std::string, 3> a) -> func<int64_t> {
  co_await (ch << eo::len(eo::at(a, 1)));
  co_return co_await *ch;
}

auto name() -> std::string {
  calls++;
  return fmt::Sprint("n"s, calls);
}

func<> eo_main() {
  auto ch = eo::make_chan<int64_t>(1);
  auto _eo_list_0 = slice<std::string>::of({"a"s, "bb"s});
  fmt::Println(co_await total(ch, _eo_list_0));
  auto xs = slice<std::string>::of({"c"s});
  auto _eo_call_0 = name();
  auto _eo_list_1 = eo::append(xs, {"dd"s, _eo_call_0});
  auto n = co_await total(ch, _eo_list_1);
  fmt::Println(n, xs, calls);
  auto _eo_list_2 = map<std::string, int64_t>::of({{"a"s, 5}, {"b"s, 6}});
  fmt::Println(co_await lookup(ch, _eo_list_2));
  auto _eo_list_3 = slice<std::string>::of({"t"s, "u"s});
  fmt::Println(co_await describe(ch, New<item>(item{.name = "i"s, .tags = _eo_list_3})));
  auto _eo_list_4 = slice<std::string>::keyed(4, {{3, "z"s}});
  auto _eo_call_1 = co_await total(ch, _eo_list_4);
  auto _eo_list_5 = eo::keyed_array<std::array<std::string, 3>>({{1, "kk"s}});
  auto _eo_call_2 = co_await countArr(ch, _eo_list_5);
  fmt::Println(_eo_call_1, _eo_call_2);
  auto _eo_call_3 = name();
  auto _eo_list_6 = slice<std::string>::of({_eo_call_3, "b"s});
  auto _eo_call_4 = co_await total(ch, _eo_list_6);
  fmt::Println(_eo_call_4);
  fmt::Println(calls);
  auto names = eo::make_chan<std::string>(1);
  co_await (names << "w"s);
  auto _eo_call_5 = co_await *names;
  auto _eo_list_7 = slice<std::string>::keyed(3, {{2, _eo_call_5}});
  fmt::Println(co_await total(ch, _eo_list_7));
  auto _eo_list_8 = eo::append(slice<std::string>::of({"a"s}), {"b"s});
  auto _eo_call_6 = co_await total(ch, _eo_list_8);
  auto _eo_list_9 = slice<std::string>::of({});
  auto _eo_call_7 = co_await total(ch, _eo_list_9);
  fmt::Println(_eo_call_6, _eo_call_7);

  auto lists = eo::make_chan<slice<std::string>>(1);
  auto y = "y"s;
  auto _eo_list_10 = slice<std::string>::of({"x"s, y});
  co_await (lists << _eo_list_10);
  fmt::Println(co_await *lists);

  auto _eo_list_11 = slice<std::string>::of({"q"s});
  if (co_await total(ch, _eo_list_11) > 3) {
    fmt::Println("big"s);
  } else {
    auto _eo_list_12 = slice<std::string>::of({"r"s});
    if (co_await total(ch, _eo_list_12) == 2) {
      fmt::Println("two"s);
    }
  }
  for (auto i = int64_t{0};; i++) {
    auto _eo_list_13 = slice<std::string>::of({"s"s});
    if (!(co_await total(ch, _eo_list_13) > i)) {
      break;
    }
    fmt::Println("loop"s, i);
  }
}
