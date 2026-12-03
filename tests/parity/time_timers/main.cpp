#include <eo/fmt.h>
#include <eo/time.h>

#include <cstdint>
#include <string>

using namespace eo;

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

auto ready(chan<time::Time> c) -> bool {
  switch (auto select = Select{*c}; select.try_index()) {
  case 0: {
    return true;
  }
  default: {
    return false;
  }
  }
}

func<> eo_main() {
  // A timer sends the time it was due.
  auto start = time::Now();
  auto t = time::NewTimer(time::Duration{10000000});
  auto v = co_await *t->C;
  fmt::Println("fired after 10ms:"s, time::Time::Sub(v, start) >= time::Duration{10000000});

  // Stop and Reset report whether the timer was active.
  fmt::Println("Stop after the value was received:"s, time::Timer::Stop(t));
  fmt::Println("Reset of a stopped timer:"s, time::Timer::Reset(t, time::Hour));
  fmt::Println("Stop of an active timer:"s, time::Timer::Stop(t));
  fmt::Println("Stop again:"s, time::Timer::Stop(t));

  // A timer that is due has its value at once, and Stop and Reset discard a value not received.
  fmt::Println("Reset(0):"s, time::Timer::Reset(t, time::Duration{0}));
  fmt::Println("Stop with a value not received:"s, time::Timer::Stop(t));
  fmt::Println("stale value after Stop:"s, ready(t->C));
  fmt::Println("Reset(0) again:"s, time::Timer::Reset(t, time::Duration{0}));
  fmt::Println("value at once:"s, ready(t->C));
  fmt::Println("negative duration, value at once:"s, ready(time::NewTimer(time::Duration{-1000000000})->C));
  auto u = time::NewTimer(time::Hour);
  fmt::Println("Reset of an active timer:"s, time::Timer::Reset(u, time::Hour));
  fmt::Println("Reset(0) of an active timer:"s, time::Timer::Reset(u, time::Duration{0}));
  fmt::Println("Reset with a value not received:"s, time::Timer::Reset(u, time::Hour));
  fmt::Println("stale value after Reset:"s, ready(u->C));
  fmt::Println("Stop:"s, time::Timer::Stop(u));
  fmt::Println("Stop again:"s, time::Timer::Stop(u));

  // A value received late is still the time the timer was due.
  auto late = time::NewTimer(time::Millisecond);
  co_await time::Sleep(time::Duration{20000000});
  fmt::Println("late value is the due time:"s, time::Since(co_await *late->C) >= time::Duration{19000000});

  // Reset wakes a goroutine blocked on C, and Stop leaves it blocked.
  auto w = time::NewTimer(time::Hour);
  auto got = eo::make_chan<bool>();
  go([=]() mutable -> func<> {
    co_await *w->C;
    co_await (got << true);
  });
  co_await time::Sleep(time::Millisecond);
  time::Timer::Reset(w, time::Millisecond);
  fmt::Println("Reset woke the receiver:"s, co_await *got);
  auto s = time::NewTimer(time::Duration{5000000});
  time::Timer::Stop(s);
  switch (auto select = Select{*s->C, *time::After(time::Duration{20000000})}; co_await select.index()) {
  case 0: {
    fmt::Println("stopped timer fired"s);
    break;
  }
  case 1: {
    fmt::Println("After fired, the stopped timer did not"s);
    break;
  }
  }

  // AfterFunc runs its function in its own goroutine and has no channel.
  auto done = eo::make_chan<int64_t>();
  auto n = New<int64_t>(0);
  auto f = time::AfterFunc(time::Millisecond, [=]() mutable -> func<> {
    (*n)++;
    co_await (done << *n);
  });
  fmt::Println("AfterFunc's C is nil:"s, f->C == nullptr);
  fmt::Println("AfterFunc ran:"s, co_await *done);
  fmt::Println("Stop after it ran:"s, time::Timer::Stop(f));
  fmt::Println("Reset after it ran:"s, time::Timer::Reset(f, time::Millisecond));
  fmt::Println("AfterFunc ran again:"s, co_await *done);
  auto g = time::AfterFunc(time::Hour, [=]() mutable { panic("unreachable"s); });
  fmt::Println("Stop before it ran:"s, time::Timer::Stop(g));
  fmt::Println("Reset of a stopped AfterFunc:"s, time::Timer::Reset(g, time::Hour));
  fmt::Println("Stop:"s, time::Timer::Stop(g));

  // A ticker ticks until Stop, and Reset and Stop discard a tick not received.
  auto tk = time::NewTicker(time::Millisecond);
  auto a = co_await *tk->C;
  auto b = co_await *tk->C;
  fmt::Println("ticks increase:"s, time::Time::After(b, a));
  co_await time::Sleep(time::Duration{5000000});
  time::Ticker::Reset(tk, time::Hour);
  fmt::Println("stale tick after Reset:"s, ready(tk->C));
  time::Ticker::Reset(tk, time::Millisecond);
  fmt::Println("tick after Reset:"s, !time::Time::Before(co_await *tk->C, b));
  time::Ticker::Stop(tk);
  co_await time::Sleep(time::Duration{5000000});
  fmt::Println("tick after Stop:"s, ready(tk->C));
  time::Ticker::Stop(tk);
  fmt::Println("Tick(0) is nil:"s, time::Tick(time::Duration{0}) == nullptr);
  fmt::Println("Tick(-1) is nil:"s, time::Tick(time::Duration{-1}) == nullptr);
  co_await *time::Tick(time::Millisecond);
  fmt::Println("Tick ticked"s);
  fmt::Printf("%T %T\n"s, t, tk);

  // The panics of misuse.
  auto zt = New<time::Timer>();
  auto ztk = New<time::Ticker>();
  ptr<time::Timer> nt;
  attempt("NewTicker(0)"s, [=]() mutable { static_cast<void>(time::NewTicker(time::Duration{0})); });
  attempt("Ticker.Reset(-1)"s, [=]() mutable { time::Ticker::Reset(tk, time::Duration{-1}); });
  attempt("uninitialized Timer.Stop"s, [=]() mutable { static_cast<void>(time::Timer::Stop(zt)); });
  attempt("uninitialized Timer.Reset"s, [=]() mutable { static_cast<void>(time::Timer::Reset(zt, time::Second)); });
  attempt("uninitialized Ticker.Stop"s, [=]() mutable { time::Ticker::Stop(ztk); });
  attempt("uninitialized Ticker.Reset"s, [=]() mutable { time::Ticker::Reset(ztk, time::Second); });
  attempt("uninitialized Ticker.Reset(0)"s, [=]() mutable { time::Ticker::Reset(ztk, time::Duration{0}); });
  attempt("nil Timer.Stop"s, [=]() mutable { static_cast<void>(time::Timer::Stop(nt)); });
}
