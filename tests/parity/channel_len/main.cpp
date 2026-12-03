// len of a channel: the buffered values, none for a nil or an unbuffered channel, those kept after
// close, a blocked sender not counted, a field, and the channel of a timer, a ticker, and After,
// whose len and cap are 0.
#include <eo/fmt.h>
#include <eo/time.h>

#include <cstdint>
#include <string>
#include <string_view>

using namespace eo;

struct queue;

struct queue {
  static constexpr std::string_view _eo_name = "main.queue";

  chan<std::string> items{};

  auto operator==(const queue&) const -> bool = default;
};

auto size(chan<std::string> c) -> int64_t {
  return eo::len(c);
}

func<> eo_main() {
  // len counts the buffered values; a nil or unbuffered channel has none.
  chan<int64_t> nilc;
  fmt::Println("nil:"s, eo::len(nilc), eo::cap(nilc));
  auto unbuf = eo::make_chan<int64_t>();
  fmt::Println("unbuffered:"s, eo::len(unbuf), eo::cap(unbuf));
  auto c = eo::make_chan<std::string>(3);
  fmt::Println("empty:"s, eo::len(c), eo::cap(c));
  co_await (c << "a"s);
  co_await (c << "b"s);
  fmt::Println("two sent:"s, eo::len(c), size(c));
  co_await *c;
  fmt::Println("one received:"s, eo::len(c));
  co_await (c << "c"s);
  co_await (c << "d"s);
  fmt::Println("full:"s, eo::len(c), eo::len(c) == eo::cap(c));

  // A closed channel keeps its buffered values until they are received.
  c.close();
  fmt::Println("closed:"s, eo::len(c));
  for (; eo::len(c) > 0;) {
    auto v = co_await *c;
    fmt::Println("received"s, v, "left"s, eo::len(c));
  }
  fmt::Println("drained:"s, eo::len(c));

  // A blocked sender is not counted.
  auto done = eo::make_chan<bool>();
  go([=]() mutable -> func<> {
    co_await (unbuf << 1);
    co_await (done << true);
  });
  co_await time::Sleep(time::Duration{10000000});
  fmt::Println("blocked sender:"s, eo::len(unbuf));
  auto _eo_call_0 = co_await *unbuf;
  auto _eo_call_1 = co_await *done;
  fmt::Println("received"s, _eo_call_0, _eo_call_1);

  // A field, and len in an expression.
  auto q = New<queue>(queue{.items = eo::make_chan<std::string>(4)});
  co_await (q->items << "x"s);
  fmt::Println("field:"s, eo::len(q->items), eo::cap(q->items) - eo::len(q->items));

  // The channel of a timer or a ticker reports len and cap 0, even with a value to receive.
  auto t = time::NewTimer(time::Duration{0});
  co_await time::Sleep(time::Duration{10000000});
  fmt::Println("timer:"s, eo::len(t->C), eo::cap(t->C));
  fmt::Println("timer value received:"s, !time::Time::IsZero(co_await *t->C));
  auto tk = time::NewTicker(time::Duration{1000000});
  co_await time::Sleep(time::Duration{10000000});
  fmt::Println("ticker:"s, eo::len(tk->C), eo::cap(tk->C));
  time::Ticker::Stop(tk);
  auto a = time::After(time::Duration{0});
  co_await time::Sleep(time::Duration{10000000});
  fmt::Println("After:"s, eo::len(a), eo::cap(a));
  fmt::Println("After value received:"s, !time::Time::IsZero(co_await *a));
}
