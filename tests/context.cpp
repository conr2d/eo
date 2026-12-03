// Copyright (c) 2022 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
// The parts of <eo/context.h> that a Go program cannot observe the same way: which children a
// cancelCtx keeps, its timer, and its state under concurrent use from threads. The parity case
// tests/parity/context_package covers the behavior.
#include <eo/context.h>
#include <eo/invoke.h>

#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>
#include <vector>

using namespace eo;

namespace {

void check(bool condition, const char* message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

auto as_cancel_ctx(context::Context c) -> ptr<context::cancelCtx> {
  auto [p, ok] = type_assert_ok<ptr<context::cancelCtx>>(c);
  check(ok, "a context of WithCancel should be a *cancelCtx");
  return p;
}

auto as_timer_ctx(context::Context c) -> ptr<context::timerCtx> {
  auto [p, ok] = type_assert_ok<ptr<context::timerCtx>>(c);
  check(ok, "a context of WithTimeout should be a *timerCtx");
  return p;
}

auto has_timer(ptr<context::timerCtx> t) -> bool {
  std::lock_guard lock{t->cancelCtx.mu};
  return t->timer != nullptr;
}

auto children(ptr<context::cancelCtx> p) -> int64_t {
  std::lock_guard lock{p->mu};
  return p->children.size();
}

void test_child_cancel_removes_it_from_its_parent() {
  auto [parent, cancel_parent] = context::WithCancel(context::Background());
  auto p = as_cancel_ctx(parent);
  auto [child, cancel_child] = context::WithCancel(parent);
  auto [value_child, cancel_value_child] = context::WithCancel(context::WithValue(parent, int64_t{1}, int64_t{2}));
  auto [timer_child, cancel_timer_child] = context::WithTimeout(parent, time::Hour);

  check(children(p) == 3, "a parent should keep each child that it can cancel");
  cancel_child();
  cancel_value_child();
  cancel_timer_child();
  check(children(p) == 0, "canceling a child should remove it from its parent");
  cancel_parent();
}

void test_parent_cancel_releases_its_children() {
  auto [parent, cancel_parent] = context::WithCancel(context::Background());
  auto p = as_cancel_ctx(parent);
  for (auto i = 0; i < 4; ++i) {
    static_cast<void>(std::get<0>(context::WithCancel(parent)));
  }
  check(children(p) == 4, "a parent should keep children that are not canceled");
  cancel_parent();
  check(p->children == nullptr, "canceling a parent should drop its children");
}

void test_cancel_stops_the_timer() {
  auto [ctx, cancel] = context::WithTimeout(context::Background(), time::Hour);
  auto t = as_timer_ctx(ctx);
  check(has_timer(t), "WithTimeout should start a timer");
  cancel();
  check(!has_timer(t), "cancel should stop the timer");
  check(ctx.Err() == context::Canceled, "cancel before the deadline should be Canceled");
}

void test_deadline_fires_without_a_goroutine() {
  auto [ctx, cancel] = context::WithTimeout(context::Background(), time::Millisecond);
  for (auto i = 0; i < 2000 && ctx.Err() == nullptr; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  check(ctx.Err() == context::DeadlineExceeded, "the deadline should cancel the context");
  check(!ctx.Done().is_open(), "the deadline should close Done");
  // The timer's handler drops the timer after it publishes the error, so wait for it too.
  auto t = as_timer_ctx(ctx);
  for (auto i = 0; i < 2000 && has_timer(t); ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  check(!has_timer(t), "the deadline should drop the timer");
  cancel();
}

// Threads create children of one parent, read their state, and cancel some of them, while another
// thread cancels the parent. Every child ends canceled, and the parent keeps none.
void test_concurrent_cancel() {
  for (auto round = 0; round < 200; ++round) {
    auto [parent, cancel_parent] = context::WithCancel(context::Background());
    std::atomic<int> started{0};
    std::vector<std::thread> threads;
    std::vector<context::Context> kids(8);
    for (auto i = 0; i < 8; ++i) {
      threads.emplace_back([&, i] {
        auto [child, cancel_child] =
          i % 2 == 0 ? context::WithCancel(parent) : context::WithTimeout(parent, time::Hour);
        kids[i] = child;
        ++started;
        static_cast<void>(child.Done());
        static_cast<void>(child.Err());
        if (i % 4 == 0) {
          cancel_child();
        }
      });
    }
    threads.emplace_back([&] {
      while (started < 4) {
        std::this_thread::yield();
      }
      cancel_parent();
    });
    for (auto& t : threads) {
      t.join();
    }
    for (auto& kid : kids) {
      check(kid.Err() != nullptr, "every child should end canceled");
      check(!kid.Done().is_open(), "every child should end with Done closed");
    }
    check(as_cancel_ctx(parent)->children == nullptr, "the canceled parent should keep no children");
  }
}

void test_done_in_a_goroutine() {
  invoke([]() -> func<> {
    auto [ctx, cancel] = context::WithTimeout(context::Background(), time::Millisecond);
    co_await *ctx.Done();
    check(ctx.Err() == context::DeadlineExceeded, "a goroutine should see the deadline");
    cancel();
  });
}

} // namespace

auto main() -> int {
  test_child_cancel_removes_it_from_its_parent();
  test_parent_cancel_releases_its_children();
  test_cancel_stops_the_timer();
  test_deadline_fires_without_a_goroutine();
  test_concurrent_cancel();
  test_done_in_a_goroutine();
}
