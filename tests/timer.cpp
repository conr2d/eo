// Copyright (c) 2022 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
// Timers and tickers used from several threads of the runtime's executor at once. Their Go
// semantics are checked against Go by the parity case time_timers.
#include <eo/time.h>

#include <boost/asio/post.hpp>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <latch>
#include <stdexcept>
#include <string_view>
#include <thread>

namespace asio = boost::asio;
namespace etime = eo::time;
using namespace std::chrono_literals;

void check(bool condition, const char* message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

// Resets racing on the runtime's threads leave one active timer, and no stale value.
void test_concurrent_resets() {
  auto timer = etime::NewTimer(etime::Hour);
  constexpr int count = 64;
  std::latch done{count};
  for (int i = 0; i < count; ++i) {
    asio::post(eo::runtime::execution_context, [timer, i, &done] {
      etime::Timer::Reset(timer, i % 2 == 0 ? etime::Hour : etime::Duration{0});
      done.count_down();
    });
  }
  done.wait();
  check(etime::Timer::Stop(timer), "the last Reset leaves the timer active");
  check(!timer->C.try_receive().has_value(), "Stop drains the value of an earlier Reset");
}

// Stop and Reset racing with a ticker's ticks: after Stop, no tick arrives.
void test_stop_races_ticks() {
  for (int i = 0; i < 20; ++i) {
    auto ticker = etime::NewTicker(etime::Duration{100000});
    std::this_thread::sleep_for(2ms);
    etime::Ticker::Reset(ticker, etime::Duration{50000});
    std::this_thread::sleep_for(1ms);
    etime::Ticker::Stop(ticker);
    std::this_thread::sleep_for(2ms);
    check(!ticker->C.try_receive().has_value(), "a ticker ticked after Stop");
  }
}

// Stop and an AfterFunc's firing racing: f runs exactly when Stop reports false.
void test_stop_races_after_func() {
  for (int i = 0; i < 200; ++i) {
    auto ran = std::make_shared<std::atomic<bool>>(false);
    auto t = etime::AfterFunc(etime::Duration{20000}, [ran] { ran->store(true); });
    std::this_thread::sleep_for(std::chrono::microseconds(i % 40));
    if (etime::Timer::Stop(t)) {
      std::this_thread::sleep_for(1ms);
      check(!ran->load(), "f ran after Stop reported true");
    } else {
      auto deadline = std::chrono::steady_clock::now() + 10s;
      while (!ran->load() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(100us);
      }
      check(ran->load(), "f did not run after Stop reported false");
    }
  }
}

// Resets right at a timer's expiry: a firing that Reset replaced never sends.
void test_reset_races_expiry() {
  for (int i = 0; i < 2000; ++i) {
    auto d = std::chrono::microseconds(i % 50);
    auto timer = etime::NewTimer(etime::Duration{int64_t(std::chrono::nanoseconds(d).count())});
    auto until = std::chrono::steady_clock::now() + d;
    while (std::chrono::steady_clock::now() < until) {
    }
    etime::Timer::Reset(timer, etime::Hour);
    std::this_thread::sleep_for(100us);
    check(!timer->C.try_receive().has_value(), "a replaced firing sent a value");
  }
}

// With one worker busy past a timer's due time, the value is still the due time.
// It runs only as eo.timer_one_worker, under EOMAXPROCS=1, where the busy worker is the only one.
void test_late_firing_sends_due_time() {
  auto procs = std::getenv("EOMAXPROCS");
  if (procs == nullptr || std::string_view{procs} != "1") {
    return;
  }
  auto timer = etime::NewTimer(etime::Millisecond);
  asio::post(eo::runtime::execution_context, [] { std::this_thread::sleep_for(30ms); });
  std::this_thread::sleep_for(50ms);
  auto v = timer->C.try_receive();
  check(v.has_value(), "the timer did not fire");
  check(etime::Since(*v) >= etime::Duration{40000000}, "the value is not the due time");
}

int main() {
  test_concurrent_resets();
  test_stop_races_ticks();
  test_stop_races_after_func();
  test_reset_races_expiry();
  test_late_firing_sends_due_time();
}
