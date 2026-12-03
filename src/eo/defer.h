// Copyright (c) 2022 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#pragma once

#include <boost/asio/awaitable.hpp>

#include <atomic>
#include <exception>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace eo::detail {

// The panic that the deferred calls now running may recover. It is set only while a defer stack runs
// its calls because of a panic, and cleared while one runs them at a normal return, so recover() in
// any other deferred call returns nil. It is set only around a deferred call that is not a coroutine,
// which runs synchronously on one thread, so a thread-local is enough. A deferred coroutine call may
// resume on another thread, so it runs without it, and recover() in it returns nil.
struct panic_state {
  std::exception_ptr panic;
  bool recovered = false;
  // Whether panic is a goexit_signal, which recover() does not stop.
  bool goexit = false;
};

inline thread_local panic_state* current_panic = nullptr;

// The number of panics in flight, like Go's runningPanicDefers. When eo_main returns, the runtime
// waits briefly while it is not zero, because such a panic may still end the program with status 2.
// An eo::Panic is counted from the first frame that runs deferred calls for it until it is recovered
// or replaced by another panic; an unrecovered one ends the program. Any other exception is counted
// only while one frame runs its deferred calls.
inline std::atomic<int> running_panic_defers{0};

// Base of eo::Panic that remembers whether the panic is counted in running_panic_defers.
// A panic that leaves through a C++ handler outside any drain, such as eo::invoke, is uncounted when
// the exception object is destroyed. A copy starts uncounted.
//
// It also remembers whether the panic was raised during a runtime.Goexit, which goes on when the
// panic is recovered, in the function where it was raised or in one of its callers, as in Go. A copy
// keeps that.
struct counted_panic {
  counted_panic() = default;
  counted_panic(const counted_panic& other) noexcept: goexit(other.goexit) {}
  auto operator=(const counted_panic& other) noexcept -> counted_panic& {
    goexit = other.goexit;
    return *this;
  }
  ~counted_panic() {
    if (counted) {
      running_panic_defers.fetch_sub(1);
    }
  }

  mutable bool counted = false;
  mutable bool goexit = false;
};

inline auto find_counted_panic(const std::exception_ptr& panic) -> const counted_panic* {
  try {
    std::rethrow_exception(panic);
  } catch (const counted_panic& p) {
    return &p;
  } catch (...) {
    return nullptr;
  }
}

// The exception that runtime.Goexit throws. It runs the deferred calls of every function it leaves,
// as a panic does, but recover() returns nil for it, and the goroutine that it leaves ends quietly.
struct goexit_signal {};

inline auto is_goexit(const std::exception_ptr& e) -> bool {
  try {
    std::rethrow_exception(e);
  } catch (const goexit_signal&) {
    return true;
  } catch (...) {
    return false;
  }
}

// Whether e is a Goexit, or a panic raised during one.
inline auto goexit_pending(const std::exception_ptr& e) -> bool {
  if (auto* p = find_counted_panic(e)) {
    return p->goexit;
  }
  return is_goexit(e);
}

// Marks e as raised during a Goexit. Only an eo::Panic keeps the mark: another C++ exception that a
// deferred call throws during a Goexit, once recovered by a caller, lets the caller go on.
inline void mark_goexit(const std::exception_ptr& e) {
  if (auto* p = find_counted_panic(e)) {
    p->goexit = true;
  }
}

// Counts a panic when a frame starts running deferred calls for it. A Goexit is not a panic, and Go's
// runningPanicDefers does not count it.
inline void begin_panic(const std::exception_ptr& panic) {
  if (is_goexit(panic)) {
    return;
  }
  if (auto* p = find_counted_panic(panic)) {
    if (p->counted) {
      return;
    }
    p->counted = true;
  }
  running_panic_defers.fetch_add(1);
}

// Uncounts a panic that was recovered or replaced, or any non-Panic exception when its frame is done.
inline void end_panic(const std::exception_ptr& panic) {
  if (is_goexit(panic)) {
    return;
  }
  if (auto* p = find_counted_panic(panic)) {
    if (!p->counted) {
      return;
    }
    p->counted = false;
  }
  running_panic_defers.fetch_sub(1);
}

class panic_scope {
public:
  explicit panic_scope(panic_state* state): saved(current_panic) {
    current_panic = state;
  }
  panic_scope(const panic_scope&) = delete;
  auto operator=(const panic_scope&) -> panic_scope& = delete;
  ~panic_scope() {
    current_panic = saved;
  }

private:
  panic_state* saved;
};

// Whether T is the awaitable of a coroutine call. <eo/fn.h> has a fuller trait, is_awaitable_v, which
// this header cannot include.
template<typename T>
inline constexpr bool is_deferred_awaitable_v = false;

template<typename T>
inline constexpr bool is_deferred_awaitable_v<boost::asio::awaitable<T>> = true;

class defer_stack {
  struct call_base {
    virtual ~call_base() = default;
    virtual auto coroutine() const -> bool = 0;
    virtual void invoke() = 0;
    virtual auto invoke_co() -> boost::asio::awaitable<void> = 0;
  };

  // A deferred call that is not a coroutine.
  template<typename F>
  struct call final : call_base {
    explicit call(F function): function(std::move(function)) {}

    auto coroutine() const -> bool override {
      return false;
    }

    void invoke() override {
      std::invoke(function);
    }

    // Not called: the stack invokes a call that is not a coroutine synchronously.
    auto invoke_co() -> boost::asio::awaitable<void> override {
      std::terminate();
    }

    F function;
  };

  // A deferred coroutine call: a function whose call returns an awaitable, which the stack awaits.
  template<typename F>
  struct co_call final : call_base {
    explicit co_call(F function): function(std::move(function)) {}

    auto coroutine() const -> bool override {
      return true;
    }

    // run() and run_panicking() cannot await, so a function that defers a coroutine call must run its
    // deferred calls with run_co() and run_panicking_co(). A translation that does not is wrong, and
    // the program ends: an exception here would replace a panic, which a deferred recover() could
    // then stop.
    void invoke() override {
      std::terminate();
    }

    auto invoke_co() -> boost::asio::awaitable<void> override {
      co_await std::invoke(function);
    }

    F function;
  };

public:
  defer_stack() = default;
  defer_stack(const defer_stack&) = delete;
  defer_stack(defer_stack&&) = delete;
  auto operator=(const defer_stack&) -> defer_stack& = delete;
  auto operator=(defer_stack&&) -> defer_stack& = delete;

  template<typename F>
  void push(F&& function) {
    using function_type = std::decay_t<F>;
    calls.emplace_back(std::make_unique<call<function_type>>(function_type(std::forward<F>(function))));
  }

  // Defers a coroutine call: function returns the awaitable of the call, which runs when the stack
  // awaits it. Its result, if any, is discarded, as Go discards a deferred call's results.
  template<typename F>
  void push_co(F&& function) {
    using function_type = std::decay_t<F>;
    static_assert(is_deferred_awaitable_v<std::invoke_result_t<function_type&>>,
      "eo_defer_co takes a function that returns the awaitable of a coroutine call");
    calls.emplace_back(std::make_unique<co_call<function_type>>(function_type(std::forward<F>(function))));
  }

  // A normal return. If a deferred call panics, the exception leaves run(), and the function's catch
  // handler runs the remaining calls with run_panicking().
  void run() {
    auto scope = panic_scope{nullptr};
    while (!calls.empty()) {
      auto deferred = std::move(calls.back());
      calls.pop_back();
      deferred->invoke();
    }
  }

  // A panic. Runs every remaining call, in LIFO order, with the panic recoverable. A deferred call
  // that panics replaces the current panic, and the remaining calls still run. Returns normally if
  // the last panic was recovered; otherwise rethrows it.
  //
  // For a goexit_signal, recover() returns nil, so the calls cannot stop it. A deferred call that
  // panics replaces it, as in Go, and the new panic is marked as raised during the Goexit. When such a
  // panic is recovered, here or in a caller, the Goexit goes on, as in Go.
  void run_panicking(std::exception_ptr panic) {
    auto state = panic_state{std::move(panic)};
    auto goexiting = begin(state);
    {
      auto scope = panic_scope{&state};
      while (!calls.empty()) {
        auto deferred = std::move(calls.back());
        calls.pop_back();
        try {
          deferred->invoke();
        } catch (...) {
          replace(state, goexiting, std::current_exception());
        }
      }
    }
    finish(state, goexiting);
  }

  // run() for a function that defers a coroutine call: it awaits each coroutine call, and runs each
  // other call as run() does.
  auto run_co() -> boost::asio::awaitable<void> {
    while (!calls.empty()) {
      auto deferred = std::move(calls.back());
      calls.pop_back();
      if (deferred->coroutine()) {
        co_await deferred->invoke_co();
      } else {
        auto scope = panic_scope{nullptr};
        deferred->invoke();
      }
    }
  }

  // The handler of a function that defers a coroutine call saves the panic here, because a C++
  // handler cannot await, and run_panicking_co() runs the deferred calls after it.
  void catch_panic(std::exception_ptr panic) {
    pending = std::move(panic);
  }

  // run_panicking() for a function that defers a coroutine call, with the panic that catch_panic()
  // saved: it awaits each coroutine call, which can neither recover the panic nor see it, and runs
  // each other call as run_panicking() does. Returns at once if no panic was saved.
  auto run_panicking_co() -> boost::asio::awaitable<void> {
    if (pending == nullptr) {
      co_return;
    }
    auto state = panic_state{std::exchange(pending, nullptr)};
    auto goexiting = begin(state);
    while (!calls.empty()) {
      auto deferred = std::move(calls.back());
      calls.pop_back();
      auto raised = std::exception_ptr{};
      try {
        if (deferred->coroutine()) {
          co_await deferred->invoke_co();
        } else {
          auto scope = panic_scope{&state};
          deferred->invoke();
        }
      } catch (...) {
        raised = std::current_exception();
      }
      if (raised != nullptr) {
        replace(state, goexiting, std::move(raised));
      }
    }
    finish(state, goexiting);
  }

private:
  // Starts running the deferred calls for state's panic, and returns whether a Goexit is pending.
  static auto begin(panic_state& state) -> bool {
    state.goexit = is_goexit(state.panic);
    begin_panic(state.panic);
    return goexit_pending(state.panic);
  }

  // A deferred call raised `raised`, which replaces the current panic.
  static void replace(panic_state& state, bool& goexiting, std::exception_ptr raised) {
    end_panic(state.panic);
    state.panic = std::move(raised);
    state.recovered = false;
    state.goexit = is_goexit(state.panic);
    // A Goexit that replaces a panic is pending from here on, as is one that the replaced panic was
    // raised during.
    goexiting = goexiting || state.goexit;
    if (goexiting) {
      mark_goexit(state.panic);
    }
    begin_panic(state.panic);
  }

  // Every deferred call has run: returns normally if the last panic was recovered, and otherwise
  // rethrows it. A Goexit that was pending goes on after a recovered panic.
  static void finish(panic_state& state, bool goexiting) {
    if (state.recovered || !find_counted_panic(state.panic)) {
      end_panic(state.panic);
    }
    if (!state.recovered) {
      std::rethrow_exception(state.panic);
    }
    if (goexiting) {
      throw goexit_signal{};
    }
  }

  std::vector<std::unique_ptr<call_base>> calls;
  std::exception_ptr pending;
};
} // namespace eo::detail

#define eo_defer_scope ::eo::detail::defer_stack _eo_defer_stack
#define eo_defer(...) _eo_defer_stack.push(__VA_ARGS__)
#define eo_defer_run _eo_defer_stack.run()
#define eo_defer_panic _eo_defer_stack.run_panicking(std::current_exception())

// The forms for a function that defers a coroutine call: eo_defer_co(f) defers the call that f
// returns, a normal exit is co_await eo_defer_run_co, the handler is eo_defer_catch, and
// co_await eo_defer_panic_co follows the handler.
#define eo_defer_co(...) _eo_defer_stack.push_co(__VA_ARGS__)
#define eo_defer_run_co _eo_defer_stack.run_co()
#define eo_defer_catch _eo_defer_stack.catch_panic(std::current_exception())
#define eo_defer_panic_co _eo_defer_stack.run_panicking_co()
