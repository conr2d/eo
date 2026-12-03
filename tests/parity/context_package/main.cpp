#include <eo/context.h>
#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/time.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

struct key : eo::defined<key, std::string> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "main.key";
};

struct timeouter : interface<timeouter> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "main.timeouter";

  auto Timeout() const -> bool;

  using _eo_methods = eo::methods<eo::method<&timeouter::Timeout, "Timeout">>;
};

// A Context of the program's own, which context cannot see into, so a child of it waits for it in
// a goroutine.
struct customCtx {
  static constexpr std::string_view _eo_name = "main.customCtx";

  context::Context Context{};
  chan<eo::empty_struct> done{};

  auto operator==(const customCtx&) const -> bool = default;

  static auto Done(ptr<customCtx> c) -> chan<eo::empty_struct>;
  static auto Err(ptr<customCtx> c) -> error;
  static auto Deadline(customCtx _eo_receiver) -> std::tuple<time::Time, bool>;
  static auto Value(customCtx _eo_receiver, any key) -> any;

  using _eo_methods = eo::methods<eo::method<&customCtx::Done, "Done">,
    eo::method<&customCtx::Err, "Err">,
    eo::method<&customCtx::Deadline, "Deadline">,
    eo::method<&customCtx::Value, "Value">>;
};

auto timeouter::Timeout() const -> bool {
  return _eo_call<&timeouter::Timeout>();
}

auto customCtx::Deadline(customCtx _eo_receiver) -> std::tuple<time::Time, bool> {
  return _eo_receiver.Context.Deadline();
}

auto customCtx::Value(customCtx _eo_receiver, any key) -> any {
  return _eo_receiver.Context.Value(key);
}

auto customCtx::Done(ptr<customCtx> c) -> chan<eo::empty_struct> {
  return c->done;
}

auto customCtx::Err(ptr<customCtx> c) -> error {
  switch (auto select = Select{*c->done}; select.try_index()) {
  case 0: {
    return context::Canceled;
  }
  default: {
    return nullptr;
  }
  }
}

auto isDone(context::Context ctx) -> bool {
  switch (auto select = Select{*ctx.Done()}; select.try_index()) {
  case 0: {
    return true;
  }
  default: {
    return false;
  }
  }
}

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

func<> eo_main() {
  eo_defer_scope;
  auto bg = context::Background();
  auto ok = std::get<1>(bg.Deadline());
  auto _eo_call_0 = context::TODO();
  auto _eo_call_1 = bg.Done();
  auto _eo_call_2 = bg.Err();
  auto _eo_call_3 = bg.Value(key{"k"s});
  fmt::Println(bg, _eo_call_0, _eo_call_1 == nullptr, _eo_call_2, _eo_call_3, ok);
  auto _eo_call_4 = context::Background();
  auto _eo_call_5 = context::TODO();
  fmt::Println(bg == _eo_call_4, bg == _eo_call_5);
  fmt::Printf("%T %T\n"s, bg, context::TODO());

  // Cancel closes Done and sets Err once.
  auto [ctx, cancel] = context::WithCancel(bg);
  auto _eo_call_6 = isDone(ctx);
  auto _eo_call_7 = ctx.Err();
  auto _eo_call_8 = context::Cause(ctx);
  fmt::Println(ctx, _eo_call_6, _eo_call_7, _eo_call_8);
  cancel();
  co_await *ctx.Done();
  auto _eo_call_9 = isDone(ctx);
  auto _eo_call_10 = ctx.Err();
  auto _eo_call_11 = ctx.Err();
  auto _eo_call_12 = errors::Is(_eo_call_11, context::Canceled);
  auto _eo_call_13 = context::Cause(ctx);
  fmt::Println(_eo_call_9, _eo_call_10, _eo_call_12, _eo_call_13);
  cancel();
  fmt::Println(ctx.Err() == context::Canceled);

  // Canceling a parent cancels its children, which keep their values.
  auto [parent, pcancel] = context::WithCancel(bg);
  auto [child, ccancel] = context::WithCancel(parent);
  try {
    auto _eo_defer_fn_0 = ccancel;
    eo_defer([=]() mutable { _eo_defer_fn_0(); });
    auto vctx = context::WithValue(child, key{"k"s}, "v"s);
    fmt::Println(vctx);
    auto _eo_call_14 = vctx.Value(key{"k"s});
    auto _eo_call_15 = vctx.Value("k"s);
    auto _eo_call_16 = vctx.Value(key{"x"s});
    fmt::Println(_eo_call_14, _eo_call_15, _eo_call_16);
    auto wc = context::WithoutCancel(vctx);
    auto _eo_call_17 = wc.Value(key{"k"s});
    auto _eo_call_18 = wc.Done();
    fmt::Println(wc, _eo_call_17, _eo_call_18 == nullptr);
    auto results = eo::make_chan<int64_t>();
    for (auto i : eo::range(int64_t{3})) {
      go([=]() mutable -> func<> {
        co_await *vctx.Done();
        co_await (results << i);
      });
    }
    pcancel();
    auto sum = int64_t{0};
    for ([[maybe_unused]] auto _eo_range_key : eo::range(int64_t{3})) {
      sum += co_await *results;
    }
    auto _eo_call_19 = child.Err();
    auto _eo_call_20 = vctx.Err();
    auto _eo_call_21 = isDone(vctx);
    auto _eo_call_22 = wc.Err();
    auto _eo_call_23 = context::Cause(wc);
    fmt::Println(sum, _eo_call_19, _eo_call_20, _eo_call_21, _eo_call_22, _eo_call_23);

    // Values are found through every kind of context.
    auto c1 = context::WithValue(bg, key{"a"s}, int64_t{1});
    auto c2 = context::WithValue(c1, key{"b"s}, int64_t{2});
    auto [c3, cancel3] = context::WithCancel(c2);
    auto [c4, cancel4] = context::WithTimeout(c3, time::Hour);
    auto _eo_call_24 = c4.Value(key{"a"s});
    auto _eo_call_25 = c4.Value(key{"b"s});
    auto _eo_call_26 = c4.Value(key{"c"s});
    fmt::Println(_eo_call_24, _eo_call_25, _eo_call_26);
    fmt::Println(context::WithValue(c3, "s"s, time::Second));

    // A deadline later than the parent's is the parent's.
    auto [d4, ok4] = c4.Deadline();
    auto [c5, cancel5] = context::WithDeadline(c4, time::Time::Add(d4, time::Minute));
    auto [d5, ok5] = c5.Deadline();
    fmt::Println(ok4, ok5, time::Time::Equal(d4, d5));
    cancel3();
    co_await *c5.Done();
    auto _eo_call_27 = c4.Err();
    auto _eo_call_28 = c5.Err();
    fmt::Println(_eo_call_27, _eo_call_28);
    cancel4();
    cancel5();

    // A cause set by the CancelCauseFunc reaches the children.
    auto [cc, ccause] = context::WithCancelCause(bg);
    auto [ccChild, ccChildCancel] = context::WithCancel(cc);
    ccause(errors::New("boom"s));
    auto _eo_call_29 = cc.Err();
    auto _eo_call_30 = context::Cause(cc);
    auto _eo_call_31 = ccChild.Err();
    auto _eo_call_32 = context::Cause(ccChild);
    fmt::Println(_eo_call_29, _eo_call_30, _eo_call_31, _eo_call_32);
    ccChildCancel();
    auto [cn, cnCancel] = context::WithCancelCause(bg);
    cnCancel(nullptr);
    fmt::Println(context::Cause(cn));

    // A deadline closes Done with DeadlineExceeded.
    auto [tctx, tcancel] = context::WithTimeout(bg, time::Duration{10000000});
    co_await *tctx.Done();
    auto err = tctx.Err();
    auto [t, isTimeouter] = eo::type_assert_ok<timeouter>(err);
    auto _eo_call_33 = errors::Is(err, context::DeadlineExceeded);
    auto _eo_call_34 = context::Cause(tctx);
    fmt::Println(err, _eo_call_33, _eo_call_34 == context::DeadlineExceeded);
    fmt::Printf("%T %v %v\n"s, err, isTimeouter, t.Timeout());
    tcancel();
    fmt::Println(tctx.Err());
    auto [tc, tcCancel] = context::WithTimeoutCause(bg, time::Millisecond, errors::New("slow"s));
    co_await *tc.Done();
    auto _eo_call_35 = tc.Err();
    auto _eo_call_36 = context::Cause(tc);
    fmt::Println(_eo_call_35, _eo_call_36);
    tcCancel();

    // A deadline that has passed cancels at once.
    auto [past, pastCancel] = context::WithDeadline(bg, time::Time::Add(time::Now(), time::Duration{-1000000000}));
    auto _eo_call_37 = isDone(past);
    auto _eo_call_38 = past.Err();
    fmt::Println(_eo_call_37, _eo_call_38);
    pastCancel();
    fmt::Println(past.Err());
    auto [early, earlyCancel] = context::WithTimeout(bg, time::Hour);
    earlyCancel();
    auto _eo_call_39 = early.Err();
    auto _eo_call_40 = context::Cause(early);
    fmt::Println(_eo_call_39, _eo_call_40);

    // A child of a Context of the program's own.
    auto cp = New<customCtx>(customCtx{.Context = bg, .done = eo::make_chan<eo::empty_struct>()});
    auto [cpChild, cpCancel] = context::WithCancel(cp);
    auto _eo_call_41 = isDone(cpChild);
    fmt::Println(cpChild, _eo_call_41);
    cp->done.close();
    co_await *cpChild.Done();
    auto _eo_call_42 = cpChild.Err();
    auto _eo_call_43 = context::Cause(cpChild);
    fmt::Println(_eo_call_42, _eo_call_43);
    cpCancel();
    auto closed = New<customCtx>(customCtx{.Context = bg, .done = eo::make_chan<eo::empty_struct>()});
    closed->done.close();
    auto [closedChild, closedCancel] = context::WithCancel(closed);
    auto _eo_call_44 = isDone(closedChild);
    auto _eo_call_45 = closedChild.Err();
    fmt::Println(_eo_call_44, _eo_call_45);
    closedCancel();

    attempt("nil parent"s, [=]() mutable {
      auto c = std::get<1>(context::WithCancel(nullptr));
      c();
    });
    attempt("nil parent value"s,
      [=]() mutable { static_cast<void>(context::WithValue(nullptr, key{"k"s}, int64_t{1})); });
    attempt("nil key"s, [=]() mutable { static_cast<void>(context::WithValue(bg, nullptr, int64_t{1})); });
    attempt("slice key"s,
      [=]() mutable { static_cast<void>(context::WithValue(bg, slice<int64_t>::of({1}), int64_t{1})); });
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}
