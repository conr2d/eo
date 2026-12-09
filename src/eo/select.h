// Copyright (c) 2022 Jeeyong Um
// SPDX-License-Identifier: MIT
//
#pragma once
#include <eo/chan.h>
#include <eo/go.h>

#include <algorithm>
#include <array>
#include <functional>
#include <mutex>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <tuple>

namespace eo {

namespace math::rand {
  extern auto Int63n(int64_t n) -> int64_t;
} // namespace math::rand

template<typename T, typename... Ts>
struct Select {
  Select(T&& t, Ts&&... ts): cases(std::make_tuple(std::forward<T>(t), std::forward<Ts>(ts)...)) {}

  std::tuple<T, Ts...> cases;

private:
  bool executed = false;
  bool receive_consumed = false;
  std::optional<size_t> selected_index;

  void begin_selection() {
    if (executed) {
      throw std::runtime_error("Select can only be executed once");
    }
    executed = true;
  }

  template<size_t I = 0>
  auto ready(size_t index) -> bool {
    if constexpr (I < sizeof...(Ts) + 1) {
      if (I == index) {
        return std::get<I>(cases).ready();
      }
      return ready<I + 1>(index);
    }
    return false;
  }

  template<size_t I = 0>
  void commit(size_t index) {
    if constexpr (I < sizeof...(Ts) + 1) {
      if (I == index) {
        if constexpr (requires { std::get<I>(cases).commit(); }) {
          std::get<I>(cases).commit();
        }
        return;
      }
      commit<I + 1>(index);
    }
  }

  auto randomized_indices() -> std::array<size_t, sizeof...(Ts) + 1> {
    std::array<size_t, sizeof...(Ts) + 1> indices;
    std::iota(indices.begin(), indices.end(), 0);
    for (size_t i = indices.size(); i > 1; --i) {
      auto j = static_cast<size_t>(math::rand::Int63n(i));
      std::swap(indices[i - 1], indices[j]);
    }
    return indices;
  }

  template<size_t I>
  void validate_receive() {
    static_assert(I < sizeof...(Ts) + 1, "Select receive index out of range");
    if (!selected_index || *selected_index != I) {
      throw std::runtime_error("Select receive accessor does not match selected case");
    }
    if (receive_consumed) {
      throw std::runtime_error("Select receive result already consumed");
    }
    receive_consumed = true;
  }

public:
  Select(const Select&) = delete;
  Select(Select&&) = delete;
  auto operator=(const Select&) -> Select& = delete;
  auto operator=(Select&&) -> Select& = delete;

  auto try_index() -> int {
    begin_selection();
    for (auto index : randomized_indices()) {
      if (ready(index)) {
        commit(index);
        selected_index = index;
        return static_cast<int>(index);
      }
    }
    selected_index.reset();
    return -1;
  }

  auto index() -> boost::asio::awaitable<int> {
    begin_selection();
    auto mutexes = std::array<std::mutex*, sizeof...(Ts) + 1>{};
    size_t mutexCount = 0;
    if constexpr ((detail::queued_case<T> && ... && detail::queued_case<Ts>)) {
      auto active = size_t{0};
      auto index = size_t{0};
      for_each_case([&](auto& c) {
        if (auto* mutex = c.state_mutex()) {
          mutexes[mutexCount++] = mutex;
          active = index;
        }
        ++index;
      });
      if (mutexCount == 0) {
        co_await detail::wait_forever();
        co_return -1;
      }
      if (mutexCount == 1) {
        if (!ready(active)) {
          co_await wait_single(active, *mutexes[0]);
        }
        commit(active);
        selected_index = active;
        co_return static_cast<int>(active);
      }
    }
    for (auto index : randomized_indices()) {
      if (ready(index)) {
        commit(index);
        selected_index = index;
        co_return static_cast<int>(index);
      }
    }

    if constexpr ((detail::queued_case<T> && ... && detail::queued_case<Ts>)) {
      co_return co_await wait_queued(mutexes, mutexCount);
    } else if constexpr ((detail::queued_case<T> || ... || detail::queued_case<Ts>)) {
      static_assert(sizeof(T) == 0, "a blocking Select cannot mix channel cases with other case types");
      co_return -1;
    } else {
      // Go's select has only channel cases. One case of another type, which tests use, waits alone.
      static_assert(!sizeof...(Ts), "a blocking Select of several cases needs channel cases");
      co_await std::get<0>(cases).wait();
      selected_index = 0;
      co_return 0;
    }
  }

private:
  template<typename F>
  void for_each_case(F&& f) {
    std::apply([&](auto&... c) { (f(c), ...); }, cases);
  }

  auto wait_single(size_t index, std::mutex& mutex) -> boost::asio::awaitable<void> {
    auto token = detail::wait_token{};
    auto chosen_now = false;
    co_await detail::suspend(token, [&] {
      auto lock = std::unique_lock{mutex};
      if (!try_locked(index)) {
        enqueue_one(index, token);
        return;
      }
      chosen_now = true;
      lock.unlock();
      token.claim();
      token.complete(static_cast<int>(index));
    });
    // The operation that claims the token has already removed the only waiter from its queue.
    if (!chosen_now) {
      finish(index);
    }
  }

  template<size_t I = 0>
  void enqueue_one(size_t index, detail::wait_token& token) {
    if constexpr (I < sizeof...(Ts) + 1) {
      if (I == index) {
        std::get<I>(cases).enqueue_locked(&token, static_cast<int>(I));
        return;
      }
      enqueue_one<I + 1>(index, token);
    }
  }

  // Waits until exactly one case completes, as Go's selectgo does. Under the locks of every
  // channel, taken in address order, the select checks its cases again in a random order, and
  // otherwise queues one waiter per case under a shared token. The operation that claims the token
  // completes its case, and the others can no longer complete theirs, so the select removes them
  // from their queues when it resumes.
  auto wait_queued(std::array<std::mutex*, sizeof...(Ts) + 1> mutexes, size_t mutexCount)
    -> boost::asio::awaitable<int> {
    auto end = mutexes.begin() + mutexCount;
    std::sort(mutexes.begin(), end, std::less<>{});
    mutexCount = static_cast<size_t>(std::unique(mutexes.begin(), end) - mutexes.begin());

    auto token = detail::wait_token{};
    auto chosen_now = false;
    co_await detail::suspend(token, [&] {
      // Once a waiter is queued and its channel unlocked, another goroutine can complete the token
      // and resume this coroutine on another thread. So the arm unlocks from its own copy of the
      // list, and completes the token itself only as its last action.
      auto locked = mutexes;
      auto locks = std::span{locked}.first(mutexCount);
      auto order = randomized_indices();
      for (auto* m : locks) {
        m->lock();
      }
      // Nothing from here to the unlocks throws: the channel core is noexcept (see chan_state).
      auto ready = std::optional<size_t>{};
      for (auto index : order) {
        if (try_locked(index)) {
          ready = index;
          break;
        }
      }
      if (ready) {
        chosen_now = true;
      } else {
        auto index = 0;
        for_each_case([&](auto& c) { c.enqueue_locked(&token, index++); });
      }
      for (auto it = locks.rbegin(); it != locks.rend(); ++it) {
        (*it)->unlock();
      }
      if (ready) {
        token.claim();
        token.complete(static_cast<int>(*ready));
      }
    });

    auto index = static_cast<size_t>(token.index);
    if (!chosen_now) {
      for_each_case([](auto& c) { c.dequeue(); });
      finish(index);
    }
    commit(index);
    selected_index = index;
    co_return static_cast<int>(index);
  }

  template<size_t I = 0>
  auto try_locked(size_t index) -> bool {
    if constexpr (I < sizeof...(Ts) + 1) {
      if (I == index) {
        return std::get<I>(cases).try_locked();
      }
      return try_locked<I + 1>(index);
    }
    return false;
  }

  template<size_t I = 0>
  void finish(size_t index) {
    if constexpr (I < sizeof...(Ts) + 1) {
      if (I == index) {
        std::get<I>(cases).finish();
        return;
      }
      finish<I + 1>(index);
    }
  }

public:
  template<size_t I>
  auto recv() {
    if constexpr (requires { std::get<I>(cases).get(); }) {
      validate_receive<I>();
      return std::get<I>(cases).get();
    } else {
      static_assert(I != I, "Select receive accessor requires a receive case");
    }
  }

  template<size_t I>
  auto recv2() {
    if constexpr (requires { std::get<I>(cases).get2(); }) {
      validate_receive<I>();
      return std::get<I>(cases).get2();
    } else {
      static_assert(I != I, "Select receive accessor requires a receive case");
    }
  }
};

} // namespace eo
