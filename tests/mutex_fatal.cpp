// Copyright (c) 2022 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
// Unlocking an unlocked mutex, and moving a mutex that has a waiter, are fatal errors: the process
// exits with status 2 at once, and the catch handler below, which stands in for a deferred recover,
// never runs.
#include <eo/invoke.h>
#include <eo/sync.h>
#include <eo/time.h>

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string_view>
#include <thread>
#include <utility>

// Lets the test wait until a thread is blocked in BlockingLock, or a goroutine is queued in a lock.
struct eo::sync::detail::probe {
  static auto blocked(Mutex& mu) -> int {
    auto lock = std::lock_guard{mu.mutex};
    return mu.blocked;
  }

  static auto waiters(Mutex& mu) -> std::size_t {
    auto lock = std::lock_guard{mu.mutex};
    return mu.waiters.size();
  }

  static auto writers(RWMutex& rw) -> std::size_t {
    auto lock = std::lock_guard{rw.mutex};
    return rw.writers.size();
  }

  static auto readers(RWMutex& rw) -> std::size_t {
    auto lock = std::lock_guard{rw.mutex};
    return rw.waiting_readers.size();
  }
};

using probe = eo::sync::detail::probe;

namespace {

template<typename Count>
auto until_queued(Count count) -> eo::func<> {
  while (count() == 0) {
    co_await eo::time::Sleep(std::chrono::microseconds{100});
  }
}

} // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    return 1;
  }
  auto which = std::string_view{argv[1]};
  try {
    if (which == "mutex") {
      eo::sync::Mutex mu;
      mu.Unlock();
    } else if (which == "rwmutex") {
      eo::sync::RWMutex rw;
      rw.Unlock();
    } else if (which == "rwmutex_reader") {
      eo::sync::RWMutex rw;
      rw.RUnlock();
    } else if (which == "rwmutex_writer_while_reader") {
      eo::sync::RWMutex rw;
      if (rw.TryRLock()) {
        rw.Unlock();
      }
    } else if (which == "move_with_waiter") {
      // A thread waits in BlockingLock, so the Mutex has a waiter when it is moved.
      static eo::sync::Mutex mu;
      mu.BlockingLock();
      auto t = std::thread([] { mu.BlockingLock(); });
      while (!eo::sync::detail::probe::blocked(mu)) {
        std::this_thread::yield();
      }
      auto moved = eo::sync::Mutex{std::move(mu)};
      t.join();
    } else if (which == "move_with_goroutine_waiter") {
      // A goroutine is suspended in Lock, so the Mutex has a waiter when it is moved.
      eo::invoke([]() -> eo::func<> {
        auto mu = std::make_shared<eo::sync::Mutex>();
        static_cast<void>(mu->TryLock());
        eo::go([mu]() -> eo::func<> { co_await mu->Lock(); });
        co_await until_queued([mu] { return probe::waiters(*mu); });
        auto moved = eo::sync::Mutex{std::move(*mu)};
      });
    } else if (which == "rwmutex_move_with_writer") {
      // A writer waits for a reader, so the RWMutex has a waiter when it is moved.
      eo::invoke([]() -> eo::func<> {
        auto rw = std::make_shared<eo::sync::RWMutex>();
        static_cast<void>(rw->TryRLock());
        eo::go([rw]() -> eo::func<> { co_await rw->Lock(); });
        co_await until_queued([rw] { return probe::writers(*rw); });
        auto moved = eo::sync::RWMutex{std::move(*rw)};
      });
    } else if (which == "rwmutex_move_with_reader") {
      // A reader waits for a writer, so the RWMutex has a waiter when it is moved.
      eo::invoke([]() -> eo::func<> {
        auto rw = std::make_shared<eo::sync::RWMutex>();
        static_cast<void>(rw->TryLock());
        eo::go([rw]() -> eo::func<> { co_await rw->RLock(); });
        co_await until_queued([rw] { return probe::readers(*rw); });
        auto moved = eo::sync::RWMutex{std::move(*rw)};
      });
    } else if (which == "rwmutex_reader_while_writer") {
      eo::sync::RWMutex rw;
      if (rw.TryLock()) {
        rw.RUnlock();
      }
    }
  } catch (...) {
    std::puts("caught");
  }
  std::puts("returned");
  return 0;
}
