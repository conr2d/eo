// Copyright (c) 2022 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
// Go's context package, translated from Go 1.26's context.go. Context is an interface whose methods
// are plain functions: the contexts of this package guard their state with a std::mutex, which is
// never held across an operation that waits for another goroutine (cancel holds it while it closes
// Done and cancels the children, which lock their own, parent before child), so their Done and Err
// do not suspend, where Go's cancelCtx locks a sync.Mutex. Every other name keeps Go's structure.
#pragma once
#include <eo/core.h>
#include <eo/errors.h>
#include <eo/interface.h>
#include <eo/map.h>
#include <eo/time.h>

#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <tuple>

namespace eo::context {

// Go's context.Context.
struct Context : eo::interface<Context> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "context.Context";

  auto Deadline() const -> std::tuple<time::Time, bool>;
  auto Done() const -> chan<empty_struct>;
  auto Err() const -> error;
  auto Value(any key) const -> any;

  using _eo_methods = eo::methods<eo::method<&Context::Deadline, "Deadline">,
    eo::method<&Context::Done, "Done">,
    eo::method<&Context::Err, "Err">,
    eo::method<&Context::Value, "Value">>;
};

inline auto Context::Deadline() const -> std::tuple<time::Time, bool> {
  return _eo_call<&Context::Deadline>();
}

inline auto Context::Done() const -> chan<empty_struct> {
  return _eo_call<&Context::Done>();
}

inline auto Context::Err() const -> error {
  return _eo_call<&Context::Err>();
}

inline auto Context::Value(any key) const -> any {
  return _eo_call<&Context::Value>(std::move(key));
}

// Canceled is the error returned by Context.Err when the context is canceled for some reason other
// than its deadline passing.
inline error Canceled = errors::New("context canceled");

struct deadlineExceededError {
  static constexpr std::string_view _eo_name = "context.deadlineExceededError";

  auto operator==(const deadlineExceededError&) const -> bool = default;

  static auto Error(deadlineExceededError _eo_arg_0) -> std::string;
  static auto Timeout(deadlineExceededError _eo_arg_0) -> bool;
  static auto Temporary(deadlineExceededError _eo_arg_0) -> bool;

  using _eo_methods = eo::methods<eo::method<&deadlineExceededError::Error, "Error">,
    eo::method<&deadlineExceededError::Timeout, "Timeout">,
    eo::method<&deadlineExceededError::Temporary, "Temporary">>;
};

// DeadlineExceeded is the error returned by Context.Err when the context is canceled due to its
// deadline passing.
inline error DeadlineExceeded = deadlineExceededError{};

// An emptyCtx is never canceled, has no values, and has no deadline. It is the common base of
// backgroundCtx and todoCtx.
struct emptyCtx {
  static constexpr std::string_view _eo_name = "context.emptyCtx";

  auto operator==(const emptyCtx&) const -> bool = default;

  static auto Deadline(emptyCtx _eo_arg_0) -> std::tuple<time::Time, bool>;
  static auto Done(emptyCtx _eo_arg_0) -> chan<empty_struct>;
  static auto Err(emptyCtx _eo_arg_0) -> error;
  static auto Value(emptyCtx _eo_arg_0, any key) -> any;

  using _eo_methods = eo::methods<eo::method<&emptyCtx::Deadline, "Deadline">,
    eo::method<&emptyCtx::Done, "Done">,
    eo::method<&emptyCtx::Err, "Err">,
    eo::method<&emptyCtx::Value, "Value">>;
};

struct backgroundCtx {
  static constexpr std::string_view _eo_name = "context.backgroundCtx";

  context::emptyCtx emptyCtx{};

  auto operator==(const backgroundCtx&) const -> bool = default;

  static auto String(backgroundCtx _eo_arg_0) -> std::string;
  static auto Deadline(backgroundCtx _eo_receiver) -> std::tuple<time::Time, bool>;
  static auto Done(backgroundCtx _eo_receiver) -> chan<empty_struct>;
  static auto Err(backgroundCtx _eo_receiver) -> error;
  static auto Value(backgroundCtx _eo_receiver, any key) -> any;

  using _eo_methods = eo::methods<eo::method<&backgroundCtx::String, "String">,
    eo::method<&backgroundCtx::Deadline, "Deadline">,
    eo::method<&backgroundCtx::Done, "Done">,
    eo::method<&backgroundCtx::Err, "Err">,
    eo::method<&backgroundCtx::Value, "Value">>;
};

struct todoCtx {
  static constexpr std::string_view _eo_name = "context.todoCtx";

  context::emptyCtx emptyCtx{};

  auto operator==(const todoCtx&) const -> bool = default;

  static auto String(todoCtx _eo_arg_0) -> std::string;
  static auto Deadline(todoCtx _eo_receiver) -> std::tuple<time::Time, bool>;
  static auto Done(todoCtx _eo_receiver) -> chan<empty_struct>;
  static auto Err(todoCtx _eo_receiver) -> error;
  static auto Value(todoCtx _eo_receiver, any key) -> any;

  using _eo_methods = eo::methods<eo::method<&todoCtx::String, "String">,
    eo::method<&todoCtx::Deadline, "Deadline">,
    eo::method<&todoCtx::Done, "Done">,
    eo::method<&todoCtx::Err, "Err">,
    eo::method<&todoCtx::Value, "Value">>;
};

// Background returns a non-nil, empty Context. It is never canceled, has no values, and has no
// deadline.
auto Background() -> Context;

// TODO returns a non-nil, empty Context.
auto TODO() -> Context;

// A CancelFunc tells an operation to abandon its work. After the first call, subsequent calls to a
// CancelFunc do nothing.
struct CancelFunc : eo::defined<CancelFunc, fn<void()>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "context.CancelFunc";
};

// A CancelCauseFunc behaves like a CancelFunc but additionally sets the cancellation cause.
struct CancelCauseFunc : eo::defined<CancelCauseFunc, fn<void(error)>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "context.CancelCauseFunc";
};

// A canceler is a context type that can be canceled directly. The implementations are *cancelCtx
// and *timerCtx.
struct canceler : eo::interface<canceler> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "context.canceler";

  void cancel(bool removeFromParent, error err, error cause) const;
  auto Done() const -> chan<empty_struct>;

  using _eo_methods = eo::methods<eo::method<&canceler::cancel, "cancel">, eo::method<&canceler::Done, "Done">>;
};

inline void canceler::cancel(bool removeFromParent, error err, error cause) const {
  return _eo_call<&canceler::cancel>(removeFromParent, std::move(err), std::move(cause));
}

inline auto canceler::Done() const -> chan<empty_struct> {
  return _eo_call<&canceler::Done>();
}

// A cancelCtx can be canceled. When canceled, it also cancels any children that implement canceler.
// mu guards done, children, err, and cause, where Go keeps done and err in atomic.Values.
struct cancelCtx {
  static constexpr std::string_view _eo_name = "context.cancelCtx";

  context::Context Context{};

  std::mutex mu;
  chan<empty_struct> done{}; // created lazily, closed by first cancel call
  map<canceler, empty_struct> children{}; // set to nil by the first cancel call
  error err{}; // set to non-nil by the first cancel call
  error cause{}; // set to non-nil by the first cancel call

  static auto Value(ptr<cancelCtx> c, any key) -> any;
  static auto Done(ptr<cancelCtx> c) -> chan<empty_struct>;
  static auto Err(ptr<cancelCtx> c) -> error;
  static void propagateCancel(ptr<cancelCtx> c, context::Context parent, canceler child);
  static auto String(ptr<cancelCtx> c) -> std::string;
  static void cancel(ptr<cancelCtx> c, bool removeFromParent, error err, error cause);
  static auto Deadline(ptr<cancelCtx> _eo_receiver) -> std::tuple<time::Time, bool>;

  using _eo_methods = eo::methods<eo::method<&cancelCtx::Value, "Value">,
    eo::method<&cancelCtx::Done, "Done">,
    eo::method<&cancelCtx::Err, "Err">,
    eo::method<&cancelCtx::String, "String">,
    eo::method<&cancelCtx::cancel, "cancel">,
    eo::method<&cancelCtx::Deadline, "Deadline">>;
};

// WithCancel returns a derived context that points to the parent context but has a new Done
// channel, closed when the returned cancel function is called or when the parent context's Done
// channel is closed, whichever happens first.
auto WithCancel(Context parent) -> std::tuple<Context, CancelFunc>;

// WithCancelCause behaves like WithCancel but returns a CancelCauseFunc instead of a CancelFunc.
auto WithCancelCause(Context parent) -> std::tuple<Context, CancelCauseFunc>;

// Cause returns a non-nil error explaining why c was canceled, or nil if c has not been canceled
// yet.
auto Cause(Context c) -> error;

// WithoutCancel returns a derived context that points to the parent context and is not canceled
// when parent is canceled.
auto WithoutCancel(Context parent) -> Context;

struct withoutCancelCtx {
  static constexpr std::string_view _eo_name = "context.withoutCancelCtx";

  context::Context c{};

  auto operator==(const withoutCancelCtx&) const -> bool = default;

  static auto Deadline(withoutCancelCtx _eo_arg_0) -> std::tuple<time::Time, bool>;
  static auto Done(withoutCancelCtx _eo_arg_0) -> chan<empty_struct>;
  static auto Err(withoutCancelCtx _eo_arg_0) -> error;
  static auto Value(withoutCancelCtx c, any key) -> any;
  static auto String(withoutCancelCtx c) -> std::string;

  using _eo_methods = eo::methods<eo::method<&withoutCancelCtx::Deadline, "Deadline">,
    eo::method<&withoutCancelCtx::Done, "Done">,
    eo::method<&withoutCancelCtx::Err, "Err">,
    eo::method<&withoutCancelCtx::Value, "Value">,
    eo::method<&withoutCancelCtx::String, "String">>;
};

// WithDeadline returns a derived context that points to the parent context but has the deadline
// adjusted to be no later than d.
auto WithDeadline(Context parent, time::Time d) -> std::tuple<Context, CancelFunc>;

// WithDeadlineCause behaves like WithDeadline but also sets the cause of the returned Context when
// the deadline is exceeded.
auto WithDeadlineCause(Context parent, time::Time d, error cause) -> std::tuple<Context, CancelFunc>;

// A timerCtx carries a timer and a deadline. It embeds a cancelCtx to implement Done and Err. It
// implements cancel by stopping its timer then delegating to cancelCtx.cancel. The timer runs on
// the runtime's executor, as Go's time.AfterFunc runs its function in its own goroutine.
struct timerCtx {
  static constexpr std::string_view _eo_name = "context.timerCtx";

  context::cancelCtx cancelCtx;
  std::shared_ptr<void> timer{}; // Under cancelCtx.mu.

  time::Time deadline{};

  static auto Deadline(ptr<timerCtx> c) -> std::tuple<time::Time, bool>;
  static auto String(ptr<timerCtx> c) -> std::string;
  static void cancel(ptr<timerCtx> c, bool removeFromParent, error err, error cause);
  static auto Done(ptr<timerCtx> _eo_receiver) -> chan<empty_struct>;
  static auto Err(ptr<timerCtx> _eo_receiver) -> error;
  static auto Value(ptr<timerCtx> _eo_receiver, any key) -> any;

  using _eo_methods = eo::methods<eo::method<&timerCtx::Deadline, "Deadline">,
    eo::method<&timerCtx::String, "String">,
    eo::method<&timerCtx::cancel, "cancel">,
    eo::method<&timerCtx::Done, "Done">,
    eo::method<&timerCtx::Err, "Err">,
    eo::method<&timerCtx::Value, "Value">>;
};

// WithTimeout returns WithDeadline(parent, time.Now().Add(timeout)).
auto WithTimeout(Context parent, time::Duration timeout) -> std::tuple<Context, CancelFunc>;

// WithTimeoutCause behaves like WithTimeout but also sets the cause of the returned Context when
// the timeout expires.
auto WithTimeoutCause(Context parent, time::Duration timeout, error cause) -> std::tuple<Context, CancelFunc>;

// WithValue returns a derived context that points to the parent Context. In the derived context,
// the value associated with key is val.
auto WithValue(Context parent, any key, any val) -> Context;

// A valueCtx carries a key-value pair. It implements Value for that key and delegates all other
// calls to the embedded Context.
struct valueCtx {
  static constexpr std::string_view _eo_name = "context.valueCtx";

  context::Context Context{};
  any key{};
  any val{};

  auto operator==(const valueCtx&) const -> bool = default;

  static auto String(ptr<valueCtx> c) -> std::string;
  static auto Value(ptr<valueCtx> c, any key) -> any;
  static auto Deadline(ptr<valueCtx> _eo_receiver) -> std::tuple<time::Time, bool>;
  static auto Done(ptr<valueCtx> _eo_receiver) -> chan<empty_struct>;
  static auto Err(ptr<valueCtx> _eo_receiver) -> error;

  using _eo_methods = eo::methods<eo::method<&valueCtx::String, "String">,
    eo::method<&valueCtx::Value, "Value">,
    eo::method<&valueCtx::Deadline, "Deadline">,
    eo::method<&valueCtx::Done, "Done">,
    eo::method<&valueCtx::Err, "Err">>;
};

} // namespace eo::context
