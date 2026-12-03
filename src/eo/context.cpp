// Copyright (c) 2022 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#include <eo/context.h>
#include <eo/go.h>
#include <eo/runtime.h>
#include <eo/select.h>

#include <boost/asio/steady_timer.hpp>

#include <chrono>

namespace eo::context {

auto deadlineExceededError::Error(deadlineExceededError) -> std::string {
  return "context deadline exceeded";
}

auto deadlineExceededError::Timeout(deadlineExceededError) -> bool {
  return true;
}

auto deadlineExceededError::Temporary(deadlineExceededError) -> bool {
  return true;
}

auto emptyCtx::Deadline(emptyCtx) -> std::tuple<time::Time, bool> {
  return {};
}

auto emptyCtx::Done(emptyCtx) -> chan<empty_struct> {
  return nullptr;
}

auto emptyCtx::Err(emptyCtx) -> error {
  return nullptr;
}

auto emptyCtx::Value(emptyCtx, any) -> any {
  return nullptr;
}

auto backgroundCtx::String(backgroundCtx) -> std::string {
  return "context.Background";
}

auto backgroundCtx::Deadline(backgroundCtx _eo_receiver) -> std::tuple<time::Time, bool> {
  return emptyCtx::Deadline(_eo_receiver.emptyCtx);
}

auto backgroundCtx::Done(backgroundCtx _eo_receiver) -> chan<empty_struct> {
  return emptyCtx::Done(_eo_receiver.emptyCtx);
}

auto backgroundCtx::Err(backgroundCtx _eo_receiver) -> error {
  return emptyCtx::Err(_eo_receiver.emptyCtx);
}

auto backgroundCtx::Value(backgroundCtx _eo_receiver, any key) -> any {
  return emptyCtx::Value(_eo_receiver.emptyCtx, std::move(key));
}

auto todoCtx::String(todoCtx) -> std::string {
  return "context.TODO";
}

auto todoCtx::Deadline(todoCtx _eo_receiver) -> std::tuple<time::Time, bool> {
  return emptyCtx::Deadline(_eo_receiver.emptyCtx);
}

auto todoCtx::Done(todoCtx _eo_receiver) -> chan<empty_struct> {
  return emptyCtx::Done(_eo_receiver.emptyCtx);
}

auto todoCtx::Err(todoCtx _eo_receiver) -> error {
  return emptyCtx::Err(_eo_receiver.emptyCtx);
}

auto todoCtx::Value(todoCtx _eo_receiver, any key) -> any {
  return emptyCtx::Value(_eo_receiver.emptyCtx, std::move(key));
}

auto Background() -> Context {
  return backgroundCtx{};
}

auto TODO() -> Context {
  return todoCtx{};
}

namespace {

  // &cancelCtxKey is the key that a cancelCtx returns itself for.
  int64_t cancelCtxKey;

  auto cancelCtxKeyPtr() -> any {
    return ref(cancelCtxKey);
  }

  // closedchan is a reusable closed channel.
  auto closedchan() -> chan<empty_struct> {
    static auto c = [] {
      auto c = make_chan<empty_struct>();
      c.close();
      return c;
    }();
    return c;
  }

  struct stringer : eo::interface<stringer> {
    using interface::interface;
    static constexpr std::string_view _eo_name = "context.stringer";

    auto String() const -> std::string {
      return _eo_call<&stringer::String>();
    }

    using _eo_methods = eo::methods<eo::method<&stringer::String, "String">>;
  };

  auto value(Context c, any key) -> any;

  auto withCancel(Context parent) -> ptr<cancelCtx> {
    if (parent == nullptr) {
      panic("cannot create context from nil parent");
    }
    auto c = New<cancelCtx>();
    cancelCtx::propagateCancel(c, parent, c);
    return c;
  }

  // parentCancelCtx returns the underlying *cancelCtx for parent. It does this by looking up
  // parent.Value(&cancelCtxKey) to find the innermost enclosing *cancelCtx and then checking whether
  // parent.Done() matches that *cancelCtx. (If not, the *cancelCtx has been wrapped in a custom
  // implementation providing a different done channel, in which case we should not bypass it.)
  auto parentCancelCtx(Context parent) -> std::tuple<ptr<cancelCtx>, bool> {
    auto done = parent.Done();
    if (done == closedchan() || done == nullptr) {
      return {nullptr, false};
    }
    auto [p, ok] = type_assert_ok<ptr<cancelCtx>>(parent.Value(cancelCtxKeyPtr()));
    if (!ok) {
      return {nullptr, false};
    }
    chan<empty_struct> pdone;
    {
      std::lock_guard lock{p->mu};
      pdone = p->done;
    }
    if (pdone != done) {
      return {nullptr, false};
    }
    return {p, true};
  }

  // removeChild removes a context from its parent.
  void removeChild(Context parent, canceler child) {
    auto [p, ok] = parentCancelCtx(parent);
    if (!ok) {
      return;
    }
    std::lock_guard lock{p->mu};
    if (p->children != nullptr) {
      delete_(p->children, child);
    }
  }

  auto contextName(Context c) -> std::string {
    if (auto [s, ok] = type_assert_ok<stringer>(c); ok) {
      return s.String();
    }
    return c._eo_type->name();
  }

  // stringify tries a bit to stringify v. This is only used by *valueCtx.String().
  auto stringify(any v) -> std::string {
    if (auto [s, ok] = type_assert_ok<stringer>(v); ok) {
      return s.String();
    }
    if (auto [s, ok] = type_assert_ok<std::string>(v); ok) {
      return s;
    }
    if (v == nullptr) {
      return "<nil>";
    }
    return v._eo_type->name();
  }

  auto value(Context c, any key) -> any {
    for (;;) {
      if (auto [ctx, ok] = type_assert_ok<ptr<valueCtx>>(c); ok) {
        if (key == ctx->key) {
          return ctx->val;
        }
        c = ctx->Context;
      } else if (auto [ctx, ok] = type_assert_ok<ptr<cancelCtx>>(c); ok) {
        if (key == cancelCtxKeyPtr()) {
          return c;
        }
        c = ctx->Context;
      } else if (auto [ctx, ok] = type_assert_ok<withoutCancelCtx>(c); ok) {
        if (key == cancelCtxKeyPtr()) {
          // This implements Cause(ctx) == nil when ctx is created using WithoutCancel.
          return nullptr;
        }
        c = ctx.c;
      } else if (auto [ctx, ok] = type_assert_ok<ptr<timerCtx>>(c); ok) {
        if (key == cancelCtxKeyPtr()) {
          return ptr(ctx, &ctx->cancelCtx);
        }
        c = ctx->cancelCtx.Context;
      } else if (holds<backgroundCtx>(c) || holds<todoCtx>(c)) {
        return nullptr;
      } else {
        return c.Value(key);
      }
    }
  }

} // namespace

auto WithCancel(Context parent) -> std::tuple<Context, CancelFunc> {
  auto c = withCancel(parent);
  return {c, CancelFunc([=] { cancelCtx::cancel(c, true, Canceled, nullptr); })};
}

auto WithCancelCause(Context parent) -> std::tuple<Context, CancelCauseFunc> {
  auto c = withCancel(parent);
  return {c, CancelCauseFunc([=](error cause) { cancelCtx::cancel(c, true, Canceled, cause); })};
}

auto Cause(Context c) -> error {
  auto err = c.Err();
  if (err == nullptr) {
    return nullptr;
  }
  if (auto [cc, ok] = type_assert_ok<ptr<cancelCtx>>(c.Value(cancelCtxKeyPtr())); ok) {
    error cause;
    {
      std::lock_guard lock{cc->mu};
      cause = cc->cause;
    }
    if (cause != nullptr) {
      return cause;
    }
    // The parent cancelCtx doesn't have a cause, so c must have been canceled in some custom
    // context implementation.
  }
  // We don't have a cause to return from a parent cancelCtx, so return the context's error.
  return err;
}

auto cancelCtx::Value(ptr<cancelCtx> c, any key) -> any {
  if (key == cancelCtxKeyPtr()) {
    return c;
  }
  return value(c->Context, std::move(key));
}

auto cancelCtx::Done(ptr<cancelCtx> c) -> chan<empty_struct> {
  std::lock_guard lock{c->mu};
  if (c->done == nullptr) {
    c->done = make_chan<empty_struct>();
  }
  return c->done;
}

// Go's Err loads err atomically and then waits on Done, so that it never returns an error before
// the done channel is closed. cancel closes the channel under mu, where it stores err, so reading
// err under mu is enough.
auto cancelCtx::Err(ptr<cancelCtx> c) -> error {
  std::lock_guard lock{c->mu};
  return c->err;
}

// propagateCancel arranges for child to be canceled when parent is. It sets the parent context of
// cancelCtx.
void cancelCtx::propagateCancel(ptr<cancelCtx> c, context::Context parent, canceler child) {
  c->Context = parent;

  auto done = parent.Done();
  if (done == nullptr) {
    return; // parent is never canceled
  }

  {
    switch (auto select = Select{*done}; select.try_index()) {
    case 0: {
      // parent is already canceled
      child.cancel(false, parent.Err(), Cause(parent));
      return;
    }
    default: {
      break;
    }
    }
  }

  if (auto [p, ok] = parentCancelCtx(parent); ok) {
    // parent is a *cancelCtx, or derives from one.
    std::lock_guard lock{p->mu};
    if (p->err != nullptr) {
      // parent has already been canceled
      child.cancel(false, p->err, p->cause);
    } else {
      if (p->children == nullptr) {
        p->children = make_map<canceler, empty_struct>();
      }
      map_entry(p->children, child) = empty_struct{};
    }
    return;
  }

  go([parent, child]() -> func<> {
    auto parentDone = parent.Done();
    auto childDone = child.Done();
    switch (auto select = Select{*parentDone, *childDone}; co_await select.index()) {
    case 0: {
      child.cancel(false, parent.Err(), Cause(parent));
      break;
    }
    case 1: {
      break;
    }
    }
  });
}

auto cancelCtx::String(ptr<cancelCtx> c) -> std::string {
  return contextName(c->Context) + ".WithCancel";
}

// cancel closes c.done, cancels each of c's children, and, if removeFromParent is true, removes c
// from its parent's children. cancel sets c.cause to cause if this is the first time c is canceled.
void cancelCtx::cancel(ptr<cancelCtx> c, bool removeFromParent, error err, error cause) {
  if (err == nullptr) {
    panic("context: internal error: missing cancel error");
  }
  if (cause == nullptr) {
    cause = err;
  }
  {
    std::unique_lock lock{c->mu};
    if (c->err != nullptr) {
      return; // already canceled
    }
    c->err = err;
    c->cause = cause;
    if (c->done == nullptr) {
      c->done = closedchan();
    } else {
      c->done.close();
    }
    if (auto* t = c->children.table(); t != nullptr) {
      for (const auto& [child, _] : t->entries) {
        // NOTE: acquiring the child's lock while holding parent's lock.
        child.cancel(false, err, cause);
      }
    }
    c->children = nullptr;
  }

  if (removeFromParent) {
    removeChild(c->Context, c);
  }
}

auto cancelCtx::Deadline(ptr<cancelCtx> _eo_receiver) -> std::tuple<time::Time, bool> {
  return _eo_receiver->Context.Deadline();
}

auto WithoutCancel(Context parent) -> Context {
  if (parent == nullptr) {
    panic("cannot create context from nil parent");
  }
  return withoutCancelCtx{parent};
}

auto withoutCancelCtx::Deadline(withoutCancelCtx) -> std::tuple<time::Time, bool> {
  return {};
}

auto withoutCancelCtx::Done(withoutCancelCtx) -> chan<empty_struct> {
  return nullptr;
}

auto withoutCancelCtx::Err(withoutCancelCtx) -> error {
  return nullptr;
}

auto withoutCancelCtx::Value(withoutCancelCtx c, any key) -> any {
  return value(c, std::move(key));
}

auto withoutCancelCtx::String(withoutCancelCtx c) -> std::string {
  return contextName(c.c) + ".WithoutCancel";
}

auto WithDeadline(Context parent, time::Time d) -> std::tuple<Context, CancelFunc> {
  return WithDeadlineCause(parent, d, nullptr);
}

auto WithDeadlineCause(Context parent, time::Time d, error cause) -> std::tuple<Context, CancelFunc> {
  if (parent == nullptr) {
    panic("cannot create context from nil parent");
  }
  if (auto [cur, ok] = parent.Deadline(); ok && time::Time::Before(cur, d)) {
    // The current deadline is already sooner than the new one.
    return WithCancel(parent);
  }
  auto c = New<timerCtx>();
  c->deadline = d;
  cancelCtx::propagateCancel(ptr(c, &c->cancelCtx), parent, c);
  auto dur = time::Until(d);
  if (dur <= time::Duration{0}) {
    timerCtx::cancel(c, true, DeadlineExceeded, cause); // deadline has already passed
    return {c, CancelFunc([=] { timerCtx::cancel(c, false, Canceled, nullptr); })};
  }
  {
    std::lock_guard lock{c->cancelCtx.mu};
    if (c->cancelCtx.err == nullptr) {
      // time.AfterFunc(dur, func() { c.cancel(true, DeadlineExceeded, cause) })
      auto timer = std::make_shared<boost::asio::steady_timer>(runtime::execution_context);
      timer->expires_after(std::chrono::nanoseconds{int64_t(dur)});
      timer->async_wait([c, cause](boost::system::error_code ec) {
        if (!ec) {
          timerCtx::cancel(c, true, DeadlineExceeded, cause);
        }
      });
      c->timer = timer;
    }
  }
  return {c, CancelFunc([=] { timerCtx::cancel(c, true, Canceled, nullptr); })};
}

auto timerCtx::Deadline(ptr<timerCtx> c) -> std::tuple<time::Time, bool> {
  return {c->deadline, true};
}

auto timerCtx::String(ptr<timerCtx> c) -> std::string {
  return contextName(c->cancelCtx.Context) + ".WithDeadline(" + time::Time::String(c->deadline) + " [" +
    time::Duration::String(time::Until(c->deadline)) + "])";
}

void timerCtx::cancel(ptr<timerCtx> c, bool removeFromParent, error err, error cause) {
  cancelCtx::cancel(ptr(c, &c->cancelCtx), false, err, cause);
  if (removeFromParent) {
    // Remove this timerCtx from its parent cancelCtx's children.
    removeChild(c->cancelCtx.Context, c);
  }
  std::shared_ptr<void> timer;
  {
    std::lock_guard lock{c->cancelCtx.mu};
    timer = std::move(c->timer);
    c->timer = nullptr;
  }
  if (timer != nullptr) {
    static_cast<boost::asio::steady_timer*>(timer.get())->cancel();
  }
}

auto timerCtx::Done(ptr<timerCtx> _eo_receiver) -> chan<empty_struct> {
  return cancelCtx::Done(ptr(_eo_receiver, &_eo_receiver->cancelCtx));
}

auto timerCtx::Err(ptr<timerCtx> _eo_receiver) -> error {
  return cancelCtx::Err(ptr(_eo_receiver, &_eo_receiver->cancelCtx));
}

auto timerCtx::Value(ptr<timerCtx> _eo_receiver, any key) -> any {
  return cancelCtx::Value(ptr(_eo_receiver, &_eo_receiver->cancelCtx), std::move(key));
}

auto WithTimeout(Context parent, time::Duration timeout) -> std::tuple<Context, CancelFunc> {
  return WithDeadline(parent, time::Time::Add(time::Now(), timeout));
}

auto WithTimeoutCause(Context parent, time::Duration timeout, error cause) -> std::tuple<Context, CancelFunc> {
  return WithDeadlineCause(parent, time::Time::Add(time::Now(), timeout), cause);
}

auto WithValue(Context parent, any key, any val) -> Context {
  if (parent == nullptr) {
    panic("cannot create context from nil parent");
  }
  if (key == nullptr) {
    panic("nil key");
  }
  if (key._eo_type->equal == nullptr) {
    panic("key is not comparable");
  }
  return New<valueCtx>(valueCtx{parent, key, val});
}

auto valueCtx::String(ptr<valueCtx> c) -> std::string {
  return contextName(c->Context) + ".WithValue(" + stringify(c->key) + ", " + stringify(c->val) + ")";
}

auto valueCtx::Value(ptr<valueCtx> c, any key) -> any {
  if (c->key == key) {
    return c->val;
  }
  return value(c->Context, std::move(key));
}

auto valueCtx::Deadline(ptr<valueCtx> _eo_receiver) -> std::tuple<time::Time, bool> {
  return _eo_receiver->Context.Deadline();
}

auto valueCtx::Done(ptr<valueCtx> _eo_receiver) -> chan<empty_struct> {
  return _eo_receiver->Context.Done();
}

auto valueCtx::Err(ptr<valueCtx> _eo_receiver) -> error {
  return _eo_receiver->Context.Err();
}

} // namespace eo::context
