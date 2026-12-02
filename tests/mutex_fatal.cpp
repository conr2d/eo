// Copyright (c) 2022 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
// Unlocking an unlocked mutex, and moving a mutex that has a waiter, are fatal errors: the process
// exits with status 2 at once, and the catch handler below, which stands in for a deferred recover,
// never runs.
#include <eo/sync.h>

#include <cstdio>
#include <mutex>
#include <string_view>
#include <thread>

// Lets the test wait until a thread is blocked in BlockingLock.
struct eo::sync::detail::probe {
  static auto blocked(Mutex& mu) -> int {
    auto lock = std::lock_guard{mu.mutex};
    return mu.blocked;
  }
};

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
