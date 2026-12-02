// Provisional: context.Context is context::Context*, as <eo/log/slog.h> takes it.
#include <eo/bytes.h>
#include <eo/context.h>
#include <eo/encoding/json.h>
#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/go.h>
#include <eo/io.h>
#include <eo/log.h>
#include <eo/log/slog.h>
#include <eo/math.h>
#include <eo/strings.h>
#include <eo/sync.h>
#include <eo/time.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

struct replace;
struct panickingLogValue;
struct logValueName;
struct name;
struct text;
struct jsonMarshaler;
struct jsonMarshalerError;
struct pair;
struct panicTextAndJsonMarshaler;
struct stringer;
struct captureHandler;
struct wrappingHandler;
struct mockFailingHandler;
struct anyCase;
struct handlerCase;
struct ga;
struct check;
struct slogtestCase;
struct slogtestWrapper;

// for testing LogValuer
struct replace {
  static constexpr std::string_view _eo_name = "main.replace";

  slog::Value v{};

  auto operator==(const replace&) const -> bool = default;

  static auto LogValue(ptr<replace> r) -> slog::Value;

  using _eo_methods = eo::methods<eo::method<&replace::LogValue, "LogValue">>;
};

struct panickingLogValue {
  static constexpr std::string_view _eo_name = "main.panickingLogValue";

  auto operator==(const panickingLogValue&) const -> bool = default;

  static auto LogValue(panickingLogValue _eo_receiver) -> slog::Value;

  using _eo_methods = eo::methods<eo::method<&panickingLogValue::LogValue, "LogValue">>;
};

struct logValueName {
  static constexpr std::string_view _eo_name = "main.logValueName";

  std::string first{}, last{};

  auto operator==(const logValueName&) const -> bool = default;

  static auto LogValue(logValueName n) -> slog::Value;

  using _eo_methods = eo::methods<eo::method<&logValueName::LogValue, "LogValue">>;
};

// for testing fmt.Sprint
struct name {
  static constexpr std::string_view _eo_name = "main.name";

  std::string First{}, Last{};

  auto operator==(const name&) const -> bool = default;

  static auto String(name n) -> std::string;

  using _eo_methods = eo::methods<eo::method<&name::String, "String">>;
};

// for testing TextMarshaler
struct text {
  static constexpr std::string_view _eo_name = "main.text";

  std::string s{};

  auto operator==(const text&) const -> bool = default;

  static auto String(text t) -> std::string;
  static auto MarshalText(text t) -> std::tuple<slice<uint8_t>, error>;

  using _eo_methods = eo::methods<eo::method<&text::String, "String">, eo::method<&text::MarshalText, "MarshalText">>;
};

// for testing json.Marshaler
struct jsonMarshaler {
  static constexpr std::string_view _eo_name = "main.jsonMarshaler";

  std::string s{};

  auto operator==(const jsonMarshaler&) const -> bool = default;

  static auto String(jsonMarshaler j) -> std::string;
  static auto MarshalJSON(jsonMarshaler j) -> std::tuple<slice<uint8_t>, error>;

  using _eo_methods =
    eo::methods<eo::method<&jsonMarshaler::String, "String">, eo::method<&jsonMarshaler::MarshalJSON, "MarshalJSON">>;
};

struct jsonMarshalerError {
  static constexpr std::string_view _eo_name = "main.jsonMarshalerError";

  ::jsonMarshaler jsonMarshaler{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}};

  auto operator==(const jsonMarshalerError&) const -> bool = default;

  static auto Error(jsonMarshalerError _eo_receiver) -> std::string;
  static auto MarshalJSON(jsonMarshalerError _eo_receiver) -> std::tuple<slice<uint8_t>, error>;
  static auto String(jsonMarshalerError _eo_receiver) -> std::string;

  using _eo_methods = eo::methods<eo::method<&jsonMarshalerError::Error, "Error">,
    eo::method<&jsonMarshalerError::MarshalJSON, "MarshalJSON">,
    eo::method<&jsonMarshalerError::String, "String">>;
};

struct pair {
  static constexpr std::string_view _eo_name = "main.pair";

  int64_t A{}, b{};

  auto operator==(const pair&) const -> bool = default;
};

struct panicTextAndJsonMarshaler {
  static constexpr std::string_view _eo_name = "main.panicTextAndJsonMarshaler";

  any msg{};

  auto operator==(const panicTextAndJsonMarshaler&) const -> bool = default;

  static auto MarshalText(panicTextAndJsonMarshaler p) -> std::tuple<slice<uint8_t>, error>;
  static auto MarshalJSON(panicTextAndJsonMarshaler p) -> std::tuple<slice<uint8_t>, error>;

  using _eo_methods = eo::methods<eo::method<&panicTextAndJsonMarshaler::MarshalText, "MarshalText">,
    eo::method<&panicTextAndJsonMarshaler::MarshalJSON, "MarshalJSON">>;
};

struct stringer {
  static constexpr std::string_view _eo_name = "main.stringer";

  std::string s{};

  auto operator==(const stringer&) const -> bool = default;

  static auto String(ptr<stringer> s) -> std::string;

  using _eo_methods = eo::methods<eo::method<&stringer::String, "String">>;
};

// captureHandler keeps the last Record, the attributes of WithAttrs, and the groups of WithGroup.
struct captureHandler {
  static constexpr std::string_view _eo_name = "main.captureHandler";

  context::Context* ctx{};
  slog::Record r{};
  slice<slog::Attr> attrs{};
  slice<std::string> groups{};

  auto operator==(const captureHandler&) const -> bool = default;

  static auto Handle(ptr<captureHandler> h, context::Context* ctx, slog::Record r) -> error;
  static auto Enabled(ptr<captureHandler> _eo_receiver, context::Context* _eo_arg_0, slog::Level_ _eo_arg_1) -> bool;
  static auto WithAttrs(ptr<captureHandler> c, slice<slog::Attr> as) -> slog::Handler;
  static auto WithGroup(ptr<captureHandler> c, std::string name) -> slog::Handler;

  using _eo_methods = eo::methods<eo::method<&captureHandler::Handle, "Handle">,
    eo::method<&captureHandler::Enabled, "Enabled">,
    eo::method<&captureHandler::WithAttrs, "WithAttrs">,
    eo::method<&captureHandler::WithGroup, "WithGroup">>;
};

struct wrappingHandler {
  static constexpr std::string_view _eo_name = "main.wrappingHandler";

  slog::Handler h{};

  auto operator==(const wrappingHandler&) const -> bool = default;

  static auto Enabled(wrappingHandler h, context::Context* ctx, slog::Level_ level) -> bool;
  static auto WithGroup(wrappingHandler h, std::string name) -> slog::Handler;
  static auto WithAttrs(wrappingHandler h, slice<slog::Attr> as) -> slog::Handler;
  static auto Handle(wrappingHandler h, context::Context* ctx, slog::Record r) -> error;

  using _eo_methods = eo::methods<eo::method<&wrappingHandler::Enabled, "Enabled">,
    eo::method<&wrappingHandler::WithGroup, "WithGroup">,
    eo::method<&wrappingHandler::WithAttrs, "WithAttrs">,
    eo::method<&wrappingHandler::Handle, "Handle">>;
};

// mockFailingHandler is a handler that always returns an error from its Handle method.
struct mockFailingHandler {
  static constexpr std::string_view _eo_name = "main.mockFailingHandler";

  slog::Handler Handler{};
  error err{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {}};

  auto operator==(const mockFailingHandler&) const -> bool = default;

  static auto Handle(ptr<mockFailingHandler> h, context::Context* ctx, slog::Record r) -> error;
  static auto Enabled(mockFailingHandler _eo_receiver, context::Context* _eo_arg_0, slog::Level_ _eo_arg_1) -> bool;
  static auto WithAttrs(mockFailingHandler _eo_receiver, slice<slog::Attr> attrs) -> slog::Handler;
  static auto WithGroup(mockFailingHandler _eo_receiver, std::string name) -> slog::Handler;

  using _eo_methods = eo::methods<eo::method<&mockFailingHandler::Handle, "Handle">,
    eo::method<&mockFailingHandler::Enabled, "Enabled">,
    eo::method<&mockFailingHandler::WithAttrs, "WithAttrs">,
    eo::method<&mockFailingHandler::WithGroup, "WithGroup">>;
};

struct anyCase {
  static constexpr std::string_view _eo_name = "main.anyCase";

  any in{};
  slog::Value want{};

  auto operator==(const anyCase&) const -> bool = default;
};

struct handlerCase {
  static constexpr std::string_view _eo_name = "main.handlerCase";

  std::string name{};
  fn<slog::Attr(slice<std::string>, slog::Attr)> replace{};
  bool addSource{};
  fn<slog::Handler(slog::Handler)> with{};
  slice<slog::Attr> attrs{};

  auto operator==(const handlerCase&) const -> bool = default;
};

struct ga {
  static constexpr std::string_view _eo_name = "main.ga";

  std::string groups{};
  std::string key{};
  std::string val{};

  auto operator==(const ga&) const -> bool = default;
};

// check is one of testing/slogtest's checks: op is "has" for hasKey, "missing" for missingKey, and
// "attr" for hasAttr, applied inside the groups of group, as inGroup does.
struct check {
  static constexpr std::string_view _eo_name = "main.check";

  std::string op{};
  slice<std::string> group{};
  std::string key{};
  any want{};

  auto operator==(const check&) const -> bool = default;
};

struct slogtestCase {
  static constexpr std::string_view _eo_name = "main.slogtestCase";

  std::string name{};
  fn<void(ptr<slog::Logger>)> f{};
  fn<void(ptr<slog::Record>)> mod{};
  slice<::check> checks{};

  auto operator==(const slogtestCase&) const -> bool = default;
};

// slogtestWrapper is testing/slogtest's wrapper: it changes the Record before the Handler sees it.
struct slogtestWrapper {
  static constexpr std::string_view _eo_name = "main.slogtestWrapper";

  slog::Handler Handler{};
  fn<void(ptr<slog::Record>)> mod{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {}};

  auto operator==(const slogtestWrapper&) const -> bool = default;

  static auto Handle(ptr<slogtestWrapper> h, context::Context* ctx, slog::Record _eo_param_r) -> error;
  static auto Enabled(slogtestWrapper _eo_receiver, context::Context* _eo_arg_0, slog::Level_ _eo_arg_1) -> bool;
  static auto WithAttrs(slogtestWrapper _eo_receiver, slice<slog::Attr> attrs) -> slog::Handler;
  static auto WithGroup(slogtestWrapper _eo_receiver, std::string name) -> slog::Handler;

  using _eo_methods = eo::methods<eo::method<&slogtestWrapper::Handle, "Handle">,
    eo::method<&slogtestWrapper::Enabled, "Enabled">,
    eo::method<&slogtestWrapper::WithAttrs, "WithAttrs">,
    eo::method<&slogtestWrapper::WithGroup, "WithGroup">>;
};

auto jsonMarshalerError::MarshalJSON(jsonMarshalerError _eo_receiver) -> std::tuple<slice<uint8_t>, error> {
  return ::jsonMarshaler::MarshalJSON(_eo_receiver.jsonMarshaler);
}

auto jsonMarshalerError::String(jsonMarshalerError _eo_receiver) -> std::string {
  return ::jsonMarshaler::String(_eo_receiver.jsonMarshaler);
}

auto mockFailingHandler::Enabled(
  mockFailingHandler _eo_receiver, context::Context* _eo_arg_0, slog::Level_ _eo_arg_1) -> bool {
  return _eo_receiver.Handler.Enabled(_eo_arg_0, _eo_arg_1);
}

auto mockFailingHandler::WithAttrs(mockFailingHandler _eo_receiver, slice<slog::Attr> attrs) -> slog::Handler {
  return _eo_receiver.Handler.WithAttrs(attrs);
}

auto mockFailingHandler::WithGroup(mockFailingHandler _eo_receiver, std::string name) -> slog::Handler {
  return _eo_receiver.Handler.WithGroup(name);
}

auto slogtestWrapper::Enabled(
  slogtestWrapper _eo_receiver, context::Context* _eo_arg_0, slog::Level_ _eo_arg_1) -> bool {
  return _eo_receiver.Handler.Enabled(_eo_arg_0, _eo_arg_1);
}

auto slogtestWrapper::WithAttrs(slogtestWrapper _eo_receiver, slice<slog::Attr> attrs) -> slog::Handler {
  return _eo_receiver.Handler.WithAttrs(attrs);
}

auto slogtestWrapper::WithGroup(slogtestWrapper _eo_receiver, std::string name) -> slog::Handler {
  return _eo_receiver.Handler.WithGroup(name);
}

auto concat(slice<slog::Attr> s1, slice<slog::Attr> s2) -> slice<slog::Attr>;
auto attrsSlice(slog::Record r) -> slice<slog::Attr>;
auto panics(fn<void()> f) -> std::string;
auto removeKeys(slice<std::string> keys) -> fn<slog::Attr(slice<std::string>, slog::Attr)>;
auto upperCaseKey(slice<std::string> _eo_arg_0, slog::Attr a) -> slog::Attr;
auto removeTime(slice<std::string> _eo_arg_0, slog::Attr a) -> slog::Attr;
auto removeAll(slice<std::string> _eo_arg_0, slog::Attr a) -> slog::Attr;
auto shape(std::string s) -> std::string;

time::Time testTime{};

slice<ga> replaceAttrGroups;

slice<::check> builtins;

auto replace::LogValue(ptr<replace> r) -> slog::Value {
  return r->v;
}

auto panickingLogValue::LogValue(panickingLogValue _eo_receiver) -> slog::Value {
  panic("bad"s);
}

auto logValueName::LogValue(logValueName n) -> slog::Value {
  auto _eo_call_0 = slog::String("first"s, n.first);
  auto _eo_call_1 = slog::String("last"s, n.last);
  return slog::GroupValue(slice<slog::Attr>::of({_eo_call_0, _eo_call_1}));
}

auto name::String(name n) -> std::string {
  return n.Last + ", "s + n.First;
}

auto text::String(text t) -> std::string {
  return t.s;
} // should be ignored

auto text::MarshalText(text t) -> std::tuple<slice<uint8_t>, error> {
  if (t.s == ""s) {
    return {nullptr, errors::New("text: empty string"s)};
  }
  return {eo::bytes_from_string(fmt::Sprintf("text{%q}"s, t.s)), nullptr};
}

auto jsonMarshaler::String(jsonMarshaler j) -> std::string {
  return j.s;
} // should be ignored

auto jsonMarshaler::MarshalJSON(jsonMarshaler j) -> std::tuple<slice<uint8_t>, error> {
  if (j.s == ""s) {
    return {nullptr, errors::New("json: empty string"s)};
  }
  return {eo::bytes_from_string(fmt::Sprintf(R"([%q])"s, j.s)), nullptr};
}

auto jsonMarshalerError::Error(jsonMarshalerError _eo_receiver) -> std::string {
  return "oops"s;
}

auto panicTextAndJsonMarshaler::MarshalText(panicTextAndJsonMarshaler p) -> std::tuple<slice<uint8_t>, error> {
  panic(p.msg);
}

auto panicTextAndJsonMarshaler::MarshalJSON(panicTextAndJsonMarshaler p) -> std::tuple<slice<uint8_t>, error> {
  panic(p.msg);
}

auto stringer::String(ptr<stringer> s) -> std::string {
  return s->s;
}

auto captureHandler::Handle(ptr<captureHandler> h, context::Context* ctx, slog::Record r) -> error {
  h->ctx = ctx;
  h->r = r;
  return nullptr;
}

auto captureHandler::Enabled(
  ptr<captureHandler> _eo_receiver, context::Context* _eo_arg_0, slog::Level_ _eo_arg_1) -> bool {
  return true;
}

auto captureHandler::WithAttrs(ptr<captureHandler> c, slice<slog::Attr> as) -> slog::Handler {
  auto c2 = New<captureHandler>(captureHandler{});
  c2->r = c->r;
  c2->groups = c->groups;
  c2->attrs = concat(c->attrs, as);
  return c2;
}

auto captureHandler::WithGroup(ptr<captureHandler> c, std::string name) -> slog::Handler {
  auto c2 = New<captureHandler>(captureHandler{});
  c2->r = c->r;
  c2->attrs = c->attrs;
  c2->groups = eo::append(eo::subslice(c->groups, 0, eo::len(c->groups), eo::len(c->groups)), {name});
  return c2;
}

auto wrappingHandler::Enabled(wrappingHandler h, context::Context* ctx, slog::Level_ level) -> bool {
  return h.h.Enabled(ctx, level);
}

auto wrappingHandler::WithGroup(wrappingHandler h, std::string name) -> slog::Handler {
  return h.h.WithGroup(name);
}

auto wrappingHandler::WithAttrs(wrappingHandler h, slice<slog::Attr> as) -> slog::Handler {
  return h.h.WithAttrs(as);
}

auto wrappingHandler::Handle(wrappingHandler h, context::Context* ctx, slog::Record r) -> error {
  return h.h.Handle(ctx, r);
}

auto mockFailingHandler::Handle(ptr<mockFailingHandler> h, context::Context* ctx, slog::Record r) -> error {
  static_cast<void>(h->Handler.Handle(ctx, r));
  return h->err;
}

auto concat(slice<slog::Attr> s1, slice<slog::Attr> s2) -> slice<slog::Attr> {
  auto s = eo::make_slice<slog::Attr>(eo::len(s1) + eo::len(s2));
  eo::copy(s, s1);
  eo::copy(eo::subslice(s, eo::len(s1)), s2);
  return s;
}

auto attrsSlice(slog::Record r) -> slice<slog::Attr> {
  auto _eo_call_0 = slog::Record::NumAttrs(r);
  auto s = eo::make_slice<slog::Attr>(0, _eo_call_0);
  slog::Record::Attrs(r, [=, &s](slog::Attr a) mutable -> bool {
    s = eo::append(s, {a});
    return true;
  });
  return s;
}

auto attrsEqual(slice<slog::Attr> as1, slice<slog::Attr> as2) -> bool {
  if (eo::len(as1) != eo::len(as2)) {
    return false;
  }
  for (auto i : eo::range(eo::len(as1))) {
    if (!slog::Attr::Equal(eo::at(as1, i), eo::at(as2, i))) {
      return false;
    }
  }
  return true;
}

// panics runs f and returns the value it panics with, as a string, or "no panic".
auto panics(fn<void()> f) -> std::string {
  std::string s{};
  eo_defer_scope;
  try {
    eo_defer([&] {
      if (auto r = recover(); r != nullptr) {
        s = fmt::Sprint(r);
      }
    });
    f();
    s = "no panic"s;
    eo_defer_run;
    return s;
  } catch (...) {
    eo_defer_panic;
  }
  return s;
}

// removeKeys returns a function suitable for HandlerOptions.ReplaceAttr that removes all Attrs with
// the given keys.
auto removeKeys(slice<std::string> keys) -> fn<slog::Attr(slice<std::string>, slog::Attr)> {
  return [=](slice<std::string> _eo_arg_0, slog::Attr a) mutable -> slog::Attr {
    for (auto [_eo_range_key, k] : eo::range(keys)) {
      if (a.Key == k) {
        return slog::Attr{};
      }
    }
    return a;
  };
}

auto upperCaseKey(slice<std::string> _eo_arg_0, slog::Attr a) -> slog::Attr {
  a.Key = strings::ToUpper(a.Key);
  return a;
}

auto removeTime(slice<std::string> _eo_arg_0, slog::Attr a) -> slog::Attr {
  if (a.Key == slog::TimeKey) {
    return slog::Attr{};
  }
  return a;
}

auto removeAll(slice<std::string> _eo_arg_0, slog::Attr a) -> slog::Attr {
  return slog::Attr{};
}

void kinds() {
  fmt::Println("-- kinds"s);
  for (auto k = slog::KindAny; k <= slog::Kind{10}; k++) {
    fmt::Println(int64_t(k), slog::Kind::String(k), k);
  }
  fmt::Println(slog::Kind{-1});
}

void valueEqual() {
  fmt::Println("-- value equal"s);
  auto x = New<int64_t>();
  auto y = New<int64_t>();
  auto _eo_call_0 = slog::Int64Value(1);
  auto _eo_call_1 = slog::Int64Value(2);
  auto _eo_call_2 = slog::Float64Value(3.5);
  auto _eo_call_3 = slog::Float64Value(3.7);
  auto _eo_call_4 = slog::BoolValue(true);
  auto _eo_call_5 = slog::BoolValue(false);
  auto _eo_call_6 = slog::TimeValue(testTime);
  auto _eo_call_7 = slog::TimeValue(time::Time{});
  auto _eo_call_8 = time::Date(2001, time::Month{1}, 2, 3, 4, 5, 0, time::UTC);
  auto _eo_call_9 = slog::TimeValue(_eo_call_8);
  auto _eo_call_10 = time::Date(2300, time::Month{1}, 1, 0, 0, 0, 0, time::UTC);
  auto _eo_call_11 = slog::TimeValue(_eo_call_10);
  auto _eo_call_12 = time::Date(1715, time::Month{6}, 13, 0, 25, 26, 290448384, time::UTC);
  auto _eo_call_13 = slog::TimeValue(_eo_call_12);
  auto _eo_call_14 = slog::AnyValue(x);
  auto _eo_call_15 = slog::AnyValue(y);
  auto _eo_call_16 = slog::Bool("b"s, true);
  auto _eo_call_17 = slog::Int("i"s, 3);
  auto _eo_call_18 = slog::GroupValue(slice<slog::Attr>::of({_eo_call_16, _eo_call_17}));
  auto _eo_call_19 = slog::Bool("b"s, true);
  auto _eo_call_20 = slog::Int("i"s, 4);
  auto _eo_call_21 = slog::GroupValue(slice<slog::Attr>::of({_eo_call_19, _eo_call_20}));
  auto _eo_call_22 = slog::Bool("b"s, true);
  auto _eo_call_23 = slog::Int("j"s, 4);
  auto _eo_call_24 = slog::GroupValue(slice<slog::Attr>::of({_eo_call_22, _eo_call_23}));
  auto _eo_call_25 = slog::DurationValue(time::Duration{3000000000});
  auto _eo_call_26 = slog::DurationValue(time::Duration{2000000000});
  auto _eo_call_27 = slog::StringValue("foo"s);
  auto _eo_call_28 = slog::StringValue("fuu"s);
  auto _eo_call_29 = math::NaN();
  auto _eo_call_30 = slog::Float64Value(_eo_call_29);
  auto _eo_call_31 = slog::AnyValue(slog::KindBool);
  auto _eo_call_32 = slog::Uint64Value(1);
  auto vals = slice<slog::Value>::of({slog::Value{},
    _eo_call_0,
    _eo_call_1,
    _eo_call_2,
    _eo_call_3,
    _eo_call_4,
    _eo_call_5,
    _eo_call_6,
    _eo_call_7,
    _eo_call_9,
    _eo_call_11,
    _eo_call_13,
    _eo_call_14,
    _eo_call_15,
    _eo_call_18,
    _eo_call_21,
    _eo_call_24,
    _eo_call_25,
    _eo_call_26,
    _eo_call_27,
    _eo_call_28,
    _eo_call_30,
    _eo_call_31,
    _eo_call_32});
  for (auto [i, v1] : eo::range(vals)) {
    auto row = ""s;
    for (auto [j, v2] : eo::range(vals)) {
      auto got = slog::Value::Equal(v1, v2);
      if (got != (i == j)) {
        row += "x"s;
      } else {
        row += "."s;
      }
    }
    auto _eo_call_33 = slog::Value::Kind(v1);
    fmt::Println(i, _eo_call_33, row);
  }
  auto s = panics([=]() mutable {
    auto _eo_call_34 = slog::AnyValue(slice<int64_t>::of({1}));
    auto _eo_call_35 = slog::AnyValue(slice<int64_t>::of({1}));
    slog::Value::Equal(_eo_call_34, _eo_call_35);
  });
  fmt::Println("uncomparable:"s, s);
}

void valueString() {
  fmt::Println("-- value string"s);
  auto _eo_call_0 = slog::Int64Value(-3);
  auto _eo_call_1 = slog::Uint64Value(1);
  auto _eo_call_2 = slog::Float64Value(.15);
  auto _eo_call_3 = slog::Float64Value(1e21);
  auto _eo_call_4 = math::Inf(-1);
  auto _eo_call_5 = slog::Float64Value(_eo_call_4);
  auto _eo_call_6 = slog::BoolValue(true);
  auto _eo_call_7 = slog::StringValue("foo"s);
  auto _eo_call_8 = slog::TimeValue(testTime);
  auto _eo_call_9 = time::Date(2300, time::Month{1}, 1, 0, 0, 0, 0, time::UTC);
  auto _eo_call_10 = slog::TimeValue(_eo_call_9);
  auto _eo_call_11 = slog::TimeValue(time::Time{});
  auto _eo_call_12 = slog::AnyValue(time::Duration{3000000000});
  auto _eo_call_13 = slog::Int("a"s, 1);
  auto _eo_call_14 = slog::Bool("b"s, true);
  auto _eo_call_15 = slog::GroupValue(slice<slog::Attr>::of({_eo_call_13, _eo_call_14}));
  auto _eo_call_16 = slog::GroupValue(nullptr);
  auto _eo_call_17 = slog::AnyValue(nullptr);
  auto _eo_call_18 = slog::AnyValue(slice<std::string>::of({"x"s, "y"s}));
  auto _eo_call_19 = slog::AnyValue(name{"Ren"s, "Hoek"s});
  auto _eo_call_20 = slog::AnyValue(logValueName{"a"s, "b"s});
  auto _eo_call_21 = slog::AnyValue(slog::LevelWarn);
  auto _eo_call_22 = slog::AnyValue(slog::KindTime);
  for (auto [_eo_range_key, v] : eo::range(slice<slog::Value>::of({_eo_call_0,
         _eo_call_1,
         _eo_call_2,
         _eo_call_3,
         _eo_call_5,
         _eo_call_6,
         _eo_call_7,
         _eo_call_8,
         _eo_call_10,
         _eo_call_11,
         _eo_call_12,
         _eo_call_15,
         _eo_call_16,
         _eo_call_17,
         _eo_call_18,
         _eo_call_19,
         _eo_call_20,
         _eo_call_21,
         _eo_call_22,
         slog::Value{}}))) {
    auto _eo_call_23 = slog::Value::Kind(v);
    auto _eo_call_24 = slog::Value::String(v);
    fmt::Printf("%s %q\n"s, _eo_call_23, _eo_call_24);
  }
}

void anyValue() {
  fmt::Println("-- any value"s);
  auto _eo_call_0 = slog::IntValue(1);
  auto _eo_call_1 = slog::Float64Value(1.5);
  auto _eo_call_2 = slog::Float64Value(2.5);
  auto _eo_call_3 = slog::StringValue("s"s);
  auto _eo_call_4 = slog::BoolValue(true);
  auto _eo_call_5 = slog::TimeValue(testTime);
  auto _eo_call_6 = slog::DurationValue(time::Hour);
  auto _eo_call_7 = slog::Int("i"s, 3);
  auto _eo_call_8 = slog::Int("i"s, 3);
  auto _eo_call_9 = slog::GroupValue(slice<slog::Attr>::of({_eo_call_8}));
  auto _eo_call_10 = slog::IntValue(4);
  auto _eo_call_11 = slog::IntValue(4);
  auto _eo_call_12 = slog::Uint64Value(2);
  auto _eo_call_13 = slog::Uint64Value(3);
  auto _eo_call_14 = slog::Uint64Value(4);
  auto _eo_call_15 = slog::Uint64Value(5);
  auto _eo_call_16 = slog::Uint64Value(6);
  auto _eo_call_17 = slog::Uint64Value(7);
  auto _eo_call_18 = slog::Int64Value(8);
  auto _eo_call_19 = slog::Int64Value(9);
  auto _eo_call_20 = slog::Int64Value(10);
  auto _eo_call_21 = slog::Int64Value(11);
  for (auto [_eo_range_key, test] : eo::range(slice<anyCase>::of({anyCase{int64_t{1}, _eo_call_0},
         anyCase{double{1.5}, _eo_call_1},
         anyCase{float{2.5f}, _eo_call_2},
         anyCase{"s"s, _eo_call_3},
         anyCase{true, _eo_call_4},
         anyCase{testTime, _eo_call_5},
         anyCase{time::Hour, _eo_call_6},
         anyCase{slice<slog::Attr>::of({_eo_call_7}), _eo_call_9},
         anyCase{_eo_call_10, _eo_call_11},
         anyCase{uint64_t{2u}, _eo_call_12},
         anyCase{uint8_t{3u}, _eo_call_13},
         anyCase{uint16_t{4u}, _eo_call_14},
         anyCase{uint32_t{5u}, _eo_call_15},
         anyCase{uint64_t{6u}, _eo_call_16},
         anyCase{uintptr_t{7u}, _eo_call_17},
         anyCase{int8_t{8}, _eo_call_18},
         anyCase{int16_t{9}, _eo_call_19},
         anyCase{int32_t{10}, _eo_call_20},
         anyCase{int64_t{11}, _eo_call_21}}))) {
    auto got = slog::AnyValue(test.in);
    auto _eo_call_22 = slog::Value::Kind(got);
    auto _eo_call_23 = slog::Value::String(got);
    auto _eo_call_24 = slog::Value::Equal(got, test.want);
    fmt::Println(_eo_call_22, _eo_call_23, _eo_call_24);
  }
}

void valueAny() {
  fmt::Println("-- value any"s);
  auto _eo_call_0 = slog::Int("a"s, 1);
  for (auto [_eo_range_key, want] : eo::range(slice<any>::of({nullptr,
         slog::Level_{96},
         time::UTC,
         slog::KindBool,
         slice<slog::Attr>::of({_eo_call_0}),
         int64_t{2},
         uint64_t{3u},
         true,
         time::Minute,
         time::Time{},
         double{3.14},
         "foo"s,
         name{"a"s, "b"s}}))) {
    auto v = slog::AnyValue(want);
    auto got = slog::Value::Any(v);
    auto _eo_call_1 = slog::Value::Kind(v);
    fmt::Printf("%s %v\n"s, _eo_call_1, got);
  }
  auto _eo_call_2 = slog::AnyValue(slog::KindBool);
  auto _eo_call_3 = slog::Value::Any(_eo_call_2);
  auto _eo_call_4 = slog::AnyValue(slog::LevelWarn);
  auto _eo_call_5 = slog::Value::Any(_eo_call_4);
  auto _eo_call_6 = slog::AnyValue(time::UTC);
  auto _eo_call_7 = slog::Value::Any(_eo_call_6);
  fmt::Printf("%T %T %T\n"s, _eo_call_3, _eo_call_5, _eo_call_7);
}

void accessors() {
  fmt::Println("-- accessors"s);
  auto _eo_call_0 = slog::Int64Value(-5);
  auto _eo_call_1 = slog::Value::Int64(_eo_call_0);
  auto _eo_call_2 = slog::Uint64Value(5);
  auto _eo_call_3 = slog::Value::Uint64(_eo_call_2);
  auto _eo_call_4 = slog::Float64Value(2.5);
  auto _eo_call_5 = slog::Value::Float64(_eo_call_4);
  auto _eo_call_6 = slog::BoolValue(true);
  auto _eo_call_7 = slog::Value::Bool(_eo_call_6);
  fmt::Println(_eo_call_1, _eo_call_3, _eo_call_5, _eo_call_7);
  auto _eo_call_8 = slog::DurationValue(time::Minute);
  auto _eo_call_9 = slog::Value::Duration(_eo_call_8);
  auto _eo_call_10 = slog::TimeValue(testTime);
  auto _eo_call_11 = slog::Value::Time(_eo_call_10);
  fmt::Println(_eo_call_9, _eo_call_11);
  fmt::Println(panics([=]() mutable {
    auto _eo_call_12 = slog::StringValue("x"s);
    slog::Value::Int64(_eo_call_12);
  }));
  fmt::Println(panics([=]() mutable {
    auto _eo_call_13 = slog::IntValue(1);
    slog::Value::Uint64(_eo_call_13);
  }));
  fmt::Println(panics([=]() mutable {
    auto _eo_call_14 = slog::IntValue(1);
    slog::Value::Bool(_eo_call_14);
  }));
  fmt::Println(panics([=]() mutable {
    auto _eo_call_15 = slog::IntValue(1);
    slog::Value::Float64(_eo_call_15);
  }));
  fmt::Println(panics([=]() mutable {
    auto _eo_call_16 = slog::IntValue(1);
    slog::Value::Duration(_eo_call_16);
  }));
  fmt::Println(panics([=]() mutable {
    auto _eo_call_17 = slog::IntValue(1);
    slog::Value::Time(_eo_call_17);
  }));
  fmt::Println(panics([=]() mutable {
    auto _eo_call_18 = slog::IntValue(1);
    slog::Value::Group(_eo_call_18);
  }));
  fmt::Println(panics([=]() mutable {
    auto _eo_call_19 = slog::IntValue(1);
    slog::Value::LogValuer(_eo_call_19);
  }));
  fmt::Println(panics([=]() mutable { slog::New(nullptr); }));
}

void logValue() {
  fmt::Println("-- log value"s);
  auto _eo_call_0 = slog::StringValue("replaced"s);
  auto r = New<replace>(replace{_eo_call_0});
  auto v = slog::AnyValue(r);
  auto _eo_call_1 = slog::Value::Kind(v);
  auto _eo_call_2 = slog::Value::LogValuer(v);
  auto _eo_call_3 = _eo_call_2.LogValue();
  auto _eo_call_4 = slog::Value::Any(_eo_call_3);
  auto _eo_call_5 = slog::Value::Resolve(v);
  auto _eo_call_6 = slog::Value::Any(_eo_call_5);
  auto _eo_call_7 = slog::Value::Resolve(v);
  auto _eo_call_8 = slog::Value::Kind(_eo_call_7);
  fmt::Println(_eo_call_1, _eo_call_4, _eo_call_6, _eo_call_8);

  // Resolve max iteration.
  r->v = slog::AnyValue(r); // create a cycle
  auto _eo_call_9 = slog::AnyValue(r);
  auto _eo_call_10 = slog::Value::Resolve(_eo_call_9);
  auto got = slog::Value::Any(_eo_call_10);
  auto [err, ok] = eo::type_assert_ok<error>(got);
  fmt::Println(ok, err);

  // Groups are not recursively resolved.
  auto _eo_call_11 = slog::StringValue("d"s);
  auto c = slog::Any("c"s, New<replace>(replace{_eo_call_11}));
  auto _eo_call_12 = slog::Int("a"s, 1);
  auto _eo_call_13 = slog::Group("b"s, slice<any>::of({c}));
  auto _eo_call_14 = slog::GroupValue(slice<slog::Attr>::of({_eo_call_12, _eo_call_13}));
  v = slog::AnyValue(New<replace>(replace{_eo_call_14}));
  auto _eo_call_15 = slog::Value::Resolve(v);
  auto _eo_call_16 = slog::Value::Any(_eo_call_15);
  auto got2 = eo::type_assert<slice<slog::Attr>>(_eo_call_16);
  auto _eo_call_17 = slog::Value::Group(eo::at(got2, 1).Value);
  auto _eo_call_18 = slog::Value::Kind(eo::at(_eo_call_17, 0).Value);
  fmt::Println(eo::len(got2), eo::at(got2, 0), _eo_call_18);

  // Panics in Resolve are caught and turn into errors.
  v = slog::AnyValue(panickingLogValue{});
  auto _eo_call_19 = slog::Value::Resolve(v);
  got = slog::Value::Any(_eo_call_19);
  error gotErr{};
  std::tie(gotErr, ok) = eo::type_assert_ok<error>(got);
  auto _eo_call_20 = gotErr.Error();
  auto _eo_call_21 = strings::HasPrefix(_eo_call_20, "LogValue panicked\n"s);
  fmt::Println(ok, _eo_call_21);
}

void valueTime() {
  fmt::Println("-- value time"s);
  auto _eo_call_0 = time::Unix(0, 1000000000000000);
  auto _eo_call_1 = time::Time::UTC(_eo_call_0);
  auto _eo_call_2 = time::Date(2300, time::Month{1}, 1, 0, 0, 0, 0, time::UTC);
  auto _eo_call_3 = time::FixedZone("X"s, 3600);
  auto _eo_call_4 = time::Date(2000, time::Month{1}, 2, 3, 4, 5, 6, _eo_call_3);
  for (auto [_eo_range_key, tm] :
    eo::range(slice<time::Time>::of({time::Time{}, _eo_call_1, _eo_call_2, _eo_call_4}))) {
    auto _eo_call_5 = slog::TimeValue(tm);
    auto got = slog::Value::Time(_eo_call_5);
    auto _eo_call_6 = time::Time::Equal(got, tm);
    auto _eo_call_7 = time::Time::Location(got);
    auto _eo_call_8 = time::Time::Location(tm);
    fmt::Println(got, _eo_call_6, _eo_call_7 == _eo_call_8);
  }
}

void emptyGroup() {
  fmt::Println("-- empty group"s);
  auto _eo_call_0 = slog::Int("a"s, 1);
  auto _eo_call_1 = slog::Group("g2"s, nullptr);
  auto _eo_call_2 = slog::Group("g1"s, slice<any>::of({_eo_call_1}));
  auto _eo_call_3 = slog::Int("b"s, 2);
  auto _eo_call_4 = slog::Group("g4"s, slice<any>::of({_eo_call_3}));
  auto _eo_call_5 = slog::Group("g3"s, slice<any>::of({_eo_call_4}));
  auto g = slog::GroupValue(slice<slog::Attr>::of({_eo_call_0, _eo_call_2, _eo_call_5}));
  auto got = slog::Value::Group(g);
  fmt::Println(got, eo::len(got), eo::cap(got));
  auto _eo_call_6 = slog::Int("a"s, 1);
  auto _eo_call_7 = slog::GroupAttrs("y"s, nullptr);
  fmt::Println(slog::GroupAttrs("x"s, slice<slog::Attr>::of({_eo_call_6, _eo_call_7})));
  auto _eo_call_8 = slog::Int("c"s, 2);
  fmt::Println(slog::Group("args"s, slice<any>::of({"a"s, int64_t{1}, "b"s, _eo_call_8, int64_t{3}, "d"s})));
}

void attrs() {
  fmt::Println("-- attrs"s);
  auto _eo_call_0 = slog::String("s"s, "v"s);
  auto _eo_call_1 = slog::Int64("i64"s, -1);
  auto _eo_call_2 = slog::Int("i"s, 2);
  auto _eo_call_3 = slog::Uint64("u"s, 3);
  auto _eo_call_4 = slog::Float64("f"s, 1.5);
  auto _eo_call_5 = slog::Bool("b"s, false);
  auto _eo_call_6 = slog::Time("t"s, testTime);
  auto _eo_call_7 = slog::Duration("d"s, time::Duration{90000000000});
  auto _eo_call_8 = slog::Any("a"s, nullptr);
  for (auto [_eo_range_key, a] : eo::range(slice<slog::Attr>::of({_eo_call_0,
         _eo_call_1,
         _eo_call_2,
         _eo_call_3,
         _eo_call_4,
         _eo_call_5,
         _eo_call_6,
         _eo_call_7,
         _eo_call_8,
         slog::Attr{}}))) {
    auto _eo_call_9 = slog::Attr::String(a);
    auto _eo_call_10 = slog::Value::Kind(a.Value);
    auto _eo_call_11 = slog::Attr::Equal(a, slog::Attr{});
    auto _eo_call_12 = slog::Attr::Equal(a, a);
    fmt::Println(_eo_call_9, _eo_call_10, _eo_call_11, _eo_call_12);
  }
  auto _eo_call_13 = slog::Any(""s, nullptr);
  fmt::Println(slog::Attr::Equal(_eo_call_13, slog::Attr{}));
}

void levels() {
  fmt::Println("-- levels"s);
  for (auto [_eo_range_key, l] : eo::range(slice<slog::Level_>::of({slog::Level_{0},
         slog::LevelError,
         slog::Level_{10},
         slog::Level_{6},
         slog::LevelWarn,
         slog::Level_{3},
         slog::LevelInfo,
         slog::Level_{1},
         slog::Level_{-3},
         slog::LevelDebug,
         slog::Level_{-6},
         slog::Level_{-104},
         slog::Level_{108}}))) {
    auto _eo_call_0 = slog::Level_::String(l);
    auto _eo_call_1 = slog::Level_::Level(l);
    fmt::Println(int64_t(l), _eo_call_0, l, _eo_call_1);
  }

  auto want = slog::Level_{1};
  auto [data, err] = slog::Level_::MarshalJSON(want);
  fmt::Println(eo::string_from_bytes(data), err);
  slog::Level_ got{};
  err = slog::Level_::UnmarshalJSON(ref(got), data);
  fmt::Println(got, err);
  std::tie(data, err) = slog::Level_::MarshalText(want);
  fmt::Println(eo::string_from_bytes(data), err);
  err = slog::Level_::UnmarshalText(ref(got), eo::bytes_from_string("ERROR-1"s));
  fmt::Println(got, err);
  auto buf = eo::make_slice<uint8_t>(4, 16);
  std::tie(data, err) = slog::Level_::AppendText(want, buf);
  fmt::Printf("%q %v\n"s, data, err);

  for (auto [_eo_range_key, in] : eo::range(slice<std::string>::of({"DEBUG"s,
         "INFO"s,
         "WARN"s,
         "ERROR"s,
         "debug"s,
         "iNfo"s,
         "INFO+87"s,
         "Error-18"s,
         "Error-8"s,
         ""s,
         "dbg"s,
         "INFO+"s,
         "INFO-"s,
         "ERROR+23x"s,
         "warn+1"s,
         "INFO+-1"s,
         "INFO++1"s,
         "x+1"s}))) {
    slog::Level_ l{};
    auto _eo_shadow_err = slog::Level_::UnmarshalText(ref(l), eo::bytes_from_string(in));
    fmt::Printf("%q %d %v\n"s, in, int64_t(l), _eo_shadow_err);
  }
  for (auto [_eo_range_key, in] :
    eo::range(slice<std::string>::of({R"("WARN+2")"s, R"(WARN)"s, R"("\u0049NFO")"s, R"("bogus")"s}))) {
    slog::Level_ l{};
    auto _eo_shadow_err = slog::Level_::UnmarshalJSON(ref(l), eo::bytes_from_string(in));
    fmt::Printf("%s %d %v\n"s, in, int64_t(l), _eo_shadow_err);
  }

  auto [b, _eo_shadow_err] = json::Marshal(slog::Level_{11});
  fmt::Println(eo::string_from_bytes(b), _eo_shadow_err);
  auto lj = New<slog::Level_>();
  err = json::Unmarshal(eo::bytes_from_string(R"("debug-1")"s), lj);
  fmt::Println(*lj, err);

  auto lv = New<slog::LevelVar>();
  auto _eo_call_2 = slog::LevelVar::Level(lv);
  auto _eo_call_3 = slog::LevelVar::String(lv);
  fmt::Println(_eo_call_2, _eo_call_3);
  slog::LevelVar::Set(lv, slog::LevelWarn);
  auto _eo_call_4 = slog::LevelVar::Level(lv);
  auto _eo_call_5 = slog::LevelVar::String(lv);
  fmt::Println(_eo_call_4, _eo_call_5, lv);
  std::tie(data, err) = slog::LevelVar::MarshalText(lv);
  fmt::Println(eo::string_from_bytes(data), err);
  slog::LevelVar lv2{};
  err = slog::LevelVar::UnmarshalText(ref(lv2), data);
  fmt::Println(slog::LevelVar::Level(ref(lv2)), err);
  err = slog::LevelVar::UnmarshalText(ref(lv2), eo::bytes_from_string("nope"s));
  fmt::Println(slog::LevelVar::Level(ref(lv2)), err);
  std::tie(data, err) = slog::LevelVar::AppendText(lv, buf);
  fmt::Printf("%q %v\n"s, data, err);
  slog::LevelVar::Set(lv, slog::LevelError);
  fmt::Println(slog::LevelVar::String(lv));
  slog::LevelVar::Set(lv, slog::Level_{5});
  auto _eo_call_6 = slog::LevelVar::Level(lv);
  auto _eo_call_7 = slog::LevelVar::String(lv);
  fmt::Println(_eo_call_6, _eo_call_7);
}

void records() {
  fmt::Println("-- records"s);
  auto _eo_call_0 = slog::Int("k1"s, 1);
  auto _eo_call_1 = slog::String("k2"s, "foo"s);
  auto _eo_call_2 = slog::Int("k3"s, 3);
  auto _eo_call_3 = slog::Int64("k4"s, -1);
  auto _eo_call_4 = slog::Float64("f"s, 3.1);
  auto _eo_call_5 = slog::Uint64("u"s, 999);
  auto as = slice<slog::Attr>::of({_eo_call_0, _eo_call_1, _eo_call_2, _eo_call_3, _eo_call_4, _eo_call_5});
  auto r = slog::NewRecord(testTime, slog::LevelInfo, ""s, 0);
  slog::Record::AddAttrs(ref(r), as);
  auto _eo_call_6 = slog::Record::NumAttrs(r);
  auto _eo_call_7 = attrsSlice(r);
  auto _eo_call_8 = attrsSlice(r);
  auto _eo_call_9 = attrsEqual(_eo_call_8, as);
  fmt::Println(_eo_call_6, _eo_call_7, _eo_call_9);
  for (auto [_eo_range_key, stop] : eo::range(slice<int64_t>::of({2, 6}))) {
    slice<slog::Attr> got{};
    slog::Record::Attrs(r, [=, &got](slog::Attr a) mutable -> bool {
      got = eo::append(got, {a});
      return eo::len(got) < stop;
    });
    fmt::Println(got);
  }
  auto _eo_call_10 = slog::Record::Source(r);
  auto _eo_call_11 = slog::Record::Clone(r);
  auto _eo_call_12 = slog::Record::NumAttrs(_eo_call_11);
  fmt::Println(_eo_call_10 == nullptr, _eo_call_12);

  // Add
  auto _eo_call_13 = slog::Int("x"s, 1);
  auto _eo_call_14 = slog::Group("g"s, nullptr);
  auto _eo_call_15 = slog::Group("h"s, slice<any>::of({"i"s, int64_t{2}}));
  for (auto [_eo_range_key, args] : eo::range(slice<slice<any>>::of({nullptr,
         slice<any>::of({"a"s, int64_t{1}}),
         slice<any>::of({"a"s, int64_t{1}, "b"s, "two"s}),
         slice<any>::of({"a"s}),
         slice<any>::of({"a"s, int64_t{1}, "b"s}),
         slice<any>::of({"a"s, int64_t{1}, int64_t{2}, int64_t{3}}),
         slice<any>::of({_eo_call_13, "y"s, _eo_call_14, _eo_call_15}),
         slice<any>::of({"a"s,
           int64_t{1},
           "b"s,
           int64_t{2},
           "c"s,
           int64_t{3},
           "d"s,
           int64_t{4},
           "e"s,
           int64_t{5},
           "f"s,
           int64_t{6},
           "g"s,
           int64_t{7}})}))) {
    auto _eo_shadow_r = slog::NewRecord(time::Time{}, slog::Level_{0}, ""s, 0);
    slog::Record::Add(ref(_eo_shadow_r), args);
    auto _eo_call_16 = slog::Record::NumAttrs(_eo_shadow_r);
    auto _eo_call_17 = attrsSlice(_eo_shadow_r);
    fmt::Println(_eo_call_16, _eo_call_17);
  }

  // AddAttrs omits empty groups.
  auto r2 = slog::NewRecord(time::Time{}, slog::Level_{0}, ""s, 0);
  auto _eo_call_18 = slog::Group("e1"s, nullptr);
  auto _eo_call_19 = slog::Int("a"s, 1);
  auto _eo_call_20 = slog::Group("e2"s, nullptr);
  auto _eo_call_21 = slog::Int("b"s, 2);
  auto _eo_call_22 = slog::Int("c"s, 3);
  auto _eo_call_23 = slog::Int("d"s, 4);
  auto _eo_call_24 = slog::Int("e"s, 5);
  auto _eo_call_25 = slog::Group("e3"s, nullptr);
  auto _eo_call_26 = slog::Int("f"s, 6);
  slog::Record::AddAttrs(ref(r2),
    slice<slog::Attr>::of({_eo_call_18,
      _eo_call_19,
      _eo_call_20,
      _eo_call_21,
      _eo_call_22,
      _eo_call_23,
      _eo_call_24,
      _eo_call_25,
      _eo_call_26}));
  auto _eo_call_27 = slog::Record::NumAttrs(r2);
  auto _eo_call_28 = attrsSlice(r2);
  fmt::Println(_eo_call_27, _eo_call_28);

  // Aliasing: Add sizes the array past the inline Attrs exactly, so a copy that shares it is
  // detected.
  auto r1 = slog::NewRecord(time::Time{}, slog::Level_{0}, ""s, 0);
  auto _eo_call_29 = slog::Group("empty"s, nullptr);
  slog::Record::Add(ref(r1),
    slice<any>::of({"k0"s,
      int64_t{0},
      "k1"s,
      int64_t{1},
      "k2"s,
      int64_t{2},
      "k3"s,
      int64_t{3},
      "k4"s,
      int64_t{4},
      "k5"s,
      int64_t{5},
      _eo_call_29}));
  auto rc = r1;
  auto r1AttrsBefore = attrsSlice(r1);
  auto _eo_call_30 = slog::Int("p"s, 0);
  slog::Record::AddAttrs(ref(r1), slice<slog::Attr>::of({_eo_call_30}));
  auto _eo_call_31 = slog::Int("p"s, 1);
  slog::Record::AddAttrs(ref(rc), slice<slog::Attr>::of({_eo_call_31}));
  fmt::Println(r1AttrsBefore);
  fmt::Println(attrsSlice(r1));
  fmt::Println(attrsSlice(rc));
  auto r1Attrs = attrsSlice(r1);
  rc = slog::Record::Clone(r1);
  auto _eo_call_32 = slog::Int("p"s, 2);
  slog::Record::AddAttrs(ref(rc), slice<slog::Attr>::of({_eo_call_32}));
  auto _eo_call_33 = attrsSlice(r1);
  auto _eo_call_34 = attrsEqual(_eo_call_33, r1Attrs);
  auto _eo_call_35 = attrsSlice(rc);
  fmt::Println(_eo_call_34, _eo_call_35);

  // Five attributes fit inline, so copies share no array and both add without the !BUG.
  auto r3 = slog::NewRecord(time::Time{}, slog::Level_{0}, ""s, 0);
  auto _eo_call_36 = slog::Group("empty"s, nullptr);
  slog::Record::Add(ref(r3),
    slice<any>::of(
      {"k0"s, int64_t{0}, "k1"s, int64_t{1}, "k2"s, int64_t{2}, "k3"s, int64_t{3}, "k4"s, int64_t{4}, _eo_call_36}));
  auto r4 = r3;
  auto _eo_call_37 = slog::Int("p"s, 3);
  slog::Record::AddAttrs(ref(r3), slice<slog::Attr>::of({_eo_call_37}));
  auto _eo_call_38 = slog::Int("p"s, 4);
  slog::Record::AddAttrs(ref(r4), slice<slog::Attr>::of({_eo_call_38}));
  fmt::Println(attrsSlice(r3));
  fmt::Println(attrsSlice(r4));
}

auto withPre(slog::Handler h) -> slog::Handler {
  auto _eo_call_0 = slog::Int("pre"s, 3);
  auto _eo_call_1 = slog::String("x"s, "y"s);
  return h.WithAttrs(slice<slog::Attr>::of({_eo_call_0, _eo_call_1}));
}

auto withPreGroup(slog::Handler h) -> slog::Handler {
  auto _eo_call_0 = slog::Int("pre"s, 3);
  auto _eo_call_1 = slog::String("x"s, "y"s);
  auto _eo_call_2 = h.WithAttrs(slice<slog::Attr>::of({_eo_call_0, _eo_call_1}));
  return _eo_call_2.WithGroup("s"s);
}

auto withGroups(slog::Handler h) -> slog::Handler {
  auto _eo_call_0 = slog::Int("p1"s, 1);
  auto _eo_call_1 = h.WithAttrs(slice<slog::Attr>::of({_eo_call_0}));
  auto _eo_call_2 = _eo_call_1.WithGroup("s1"s);
  auto _eo_call_3 = slog::Int("p2"s, 2);
  auto _eo_call_4 = _eo_call_2.WithAttrs(slice<slog::Attr>::of({_eo_call_3}));
  auto _eo_call_5 = _eo_call_4.WithGroup("s2"s);
  auto _eo_call_6 = slog::Int("p3"s, 3);
  return _eo_call_5.WithAttrs(slice<slog::Attr>::of({_eo_call_6}));
}

auto withTwoGroups(slog::Handler h) -> slog::Handler {
  auto _eo_call_0 = slog::Int("p1"s, 1);
  auto _eo_call_1 = h.WithAttrs(slice<slog::Attr>::of({_eo_call_0}));
  auto _eo_call_2 = _eo_call_1.WithGroup("s1"s);
  return _eo_call_2.WithGroup("s2"s);
}

auto withEmptyGroups(slog::Handler h) -> slog::Handler {
  return h.WithGroup("x"s).WithGroup("y"s);
}

auto withEmptyGroupAttrs(slog::Handler h) -> slog::Handler {
  auto _eo_call_0 = h.WithGroup("x"s);
  auto _eo_call_1 = slog::Group("g"s, nullptr);
  auto _eo_call_2 = _eo_call_0.WithAttrs(slice<slog::Attr>::of({_eo_call_1}));
  return _eo_call_2.WithGroup("y"s);
}

auto withOneEmptyGroup(slog::Handler h) -> slog::Handler {
  auto _eo_call_0 = h.WithGroup("x"s);
  auto _eo_call_1 = slog::Int("a"s, 1);
  auto _eo_call_2 = _eo_call_0.WithAttrs(slice<slog::Attr>::of({_eo_call_1}));
  return _eo_call_2.WithGroup("y"s);
}

auto withGA(slog::Handler h) -> slog::Handler {
  auto _eo_call_0 = h.WithGroup("g"s);
  auto _eo_call_1 = slog::Int("a"s, 1);
  return _eo_call_0.WithAttrs(slice<slog::Attr>::of({_eo_call_1}));
}

auto withGAHB(slog::Handler h) -> slog::Handler {
  auto _eo_call_0 = h.WithGroup("g"s);
  auto _eo_call_1 = slog::Int("a"s, 1);
  auto _eo_call_2 = _eo_call_0.WithAttrs(slice<slog::Attr>::of({_eo_call_1}));
  auto _eo_call_3 = _eo_call_2.WithGroup("h"s);
  auto _eo_call_4 = slog::Int("b"s, 2);
  return _eo_call_3.WithAttrs(slice<slog::Attr>::of({_eo_call_4}));
}

auto withGANHB(slog::Handler h) -> slog::Handler {
  auto _eo_call_0 = h.WithGroup("g"s);
  auto _eo_call_1 = slog::Int("a"s, 1);
  auto _eo_call_2 = _eo_call_0.WithAttrs(slice<slog::Attr>::of({_eo_call_1}));
  auto _eo_call_3 = slog::Int("n"s, 4);
  auto _eo_call_4 = _eo_call_2.WithAttrs(slice<slog::Attr>::of({_eo_call_3}));
  auto _eo_call_5 = _eo_call_4.WithGroup("h"s);
  auto _eo_call_6 = slog::Int("b"s, 2);
  return _eo_call_5.WithAttrs(slice<slog::Attr>::of({_eo_call_6}));
}

auto withGXANHB(slog::Handler h) -> slog::Handler {
  auto _eo_call_0 = h.WithGroup("g"s);
  auto _eo_call_1 = slog::Int("x"s, 0);
  auto _eo_call_2 = _eo_call_0.WithAttrs(slice<slog::Attr>::of({_eo_call_1}));
  auto _eo_call_3 = slog::Int("a"s, 1);
  auto _eo_call_4 = _eo_call_2.WithAttrs(slice<slog::Attr>::of({_eo_call_3}));
  auto _eo_call_5 = slog::Int("n"s, 4);
  auto _eo_call_6 = _eo_call_4.WithAttrs(slice<slog::Attr>::of({_eo_call_5}));
  auto _eo_call_7 = _eo_call_6.WithGroup("h"s);
  auto _eo_call_8 = slog::Int("b"s, 2);
  return _eo_call_7.WithAttrs(slice<slog::Attr>::of({_eo_call_8}));
}

auto withG(slog::Handler h) -> slog::Handler {
  return h.WithGroup("g"s);
}

auto withEmptyAttrs(slog::Handler h) -> slog::Handler {
  auto _eo_call_0 = h.WithAttrs(nullptr);
  auto _eo_call_1 = slog::Group("e"s, nullptr);
  auto _eo_call_2 = _eo_call_0.WithAttrs(slice<slog::Attr>::of({_eo_call_1}));
  auto _eo_call_3 = _eo_call_2.WithGroup(""s);
  auto _eo_call_4 = slog::Int("z"s, 9);
  return _eo_call_3.WithAttrs(slice<slog::Attr>::of({_eo_call_4}));
}

auto replaceGroupBuiltin(slice<std::string> _eo_arg_0, slog::Attr a) -> slog::Attr {
  if (a.Key == slog::TimeKey) {
    return slog::Group(slog::TimeKey, slice<any>::of({"mins"s, int64_t{3}, "secs"s, int64_t{2}}));
  }
  if (a.Key == slog::LevelKey) {
    return slog::Attr{};
  }
  return a;
}

auto replaceResolvedGroup(slice<std::string> groups, slog::Attr a) -> slog::Attr {
  if (slog::Value::Kind(a.Value) == slog::KindGroup) {
    return slog::Attr{.Key = "bad"s, .Value = slog::IntValue(1)};
  }
  auto _eo_call_0 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey, slog::MessageKey}));
  return _eo_call_0(groups, a);
}

auto replaceWithLogValuer(slice<std::string> groups, slog::Attr a) -> slog::Attr {
  if (a.Key == "b"s) {
    return slog::Any("b"s, logValueName{"X"s, "Y"s});
  }
  if (a.Key == slog::MessageKey) {
    auto _eo_call_0 = slog::StringValue("resolved"s);
    return slog::Any(slog::MessageKey, New<replace>(replace{_eo_call_0}));
  }
  return a;
}

auto replaceWithGroups(slice<std::string> groups, slog::Attr a) -> slog::Attr {
  if (eo::len(groups) > 0) {
    a.Key = strings::Join(groups, "/"s) + ":"s + a.Key;
  }
  return a;
}

auto handlerCases() -> slice<handlerCase> {
  auto _eo_call_0 = slog::String("a"s, "one"s);
  auto _eo_call_1 = slog::Int("b"s, 2);
  auto _eo_call_2 = slog::Any(""s, nullptr);
  auto attrs = slice<slog::Attr>::of({_eo_call_0, _eo_call_1, _eo_call_2});
  auto _eo_call_3 = slog::Any(""s, "v"s);
  auto _eo_call_4 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey, slog::MessageKey}));
  auto _eo_call_5 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey, slog::MessageKey}));
  auto _eo_call_6 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_7 = slog::Int("a"s, 1);
  auto _eo_call_8 = slog::Int("b"s, 2);
  auto _eo_call_9 = slog::Int("c"s, 3);
  auto _eo_call_10 = slog::Group("h"s, slice<any>::of({_eo_call_9}));
  auto _eo_call_11 = slog::Int("d"s, 4);
  auto _eo_call_12 = slog::Group("g"s, slice<any>::of({_eo_call_8, _eo_call_10, _eo_call_11}));
  auto _eo_call_13 = slog::Int("e"s, 5);
  auto _eo_call_14 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_15 = slog::Group("g"s, nullptr);
  auto _eo_call_16 = slog::Int("a"s, 1);
  auto _eo_call_17 = slog::Group("h"s, slice<any>::of({_eo_call_16}));
  auto _eo_call_18 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_19 = slog::Group("i"s, nullptr);
  auto _eo_call_20 = slog::Group("j"s, nullptr);
  auto _eo_call_21 = slog::Group("h"s, slice<any>::of({_eo_call_19, _eo_call_20}));
  auto _eo_call_22 = slog::Group("g"s, slice<any>::of({_eo_call_21}));
  auto _eo_call_23 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_24 = slog::Group("i"s, nullptr);
  auto _eo_call_25 = slog::Int("a"s, 1);
  auto _eo_call_26 = slog::Group("j"s, slice<any>::of({_eo_call_25}));
  auto _eo_call_27 = slog::Group("h"s, slice<any>::of({_eo_call_24, _eo_call_26}));
  auto _eo_call_28 = slog::Group("g"s, slice<any>::of({_eo_call_27}));
  auto _eo_call_29 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_30 = slog::String("a b"s, "x\t\n\000y"s);
  auto _eo_call_31 = slog::String("d=e"s, "f.g\""s);
  auto _eo_call_32 = slog::Int("m.d"s, 1);
  auto _eo_call_33 = slog::Group(" b.c=\"\\x2E\t"s, slice<any>::of({_eo_call_31, _eo_call_32}));
  auto _eo_call_34 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_35 = slog::Int("a"s, 1);
  auto _eo_call_36 = slog::Any("name"s, logValueName{"Ren"s, "Hoek"s});
  auto _eo_call_37 = slog::Int("b"s, 2);
  auto _eo_call_38 = slog::Any(""s, New<replace>(replace{slog::Value{}}));
  auto _eo_call_39 = slog::Any("name"s, logValueName{"Ren"s, "Hoek"s});
  auto _eo_call_40 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_41 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_42 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_43 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_44 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_45 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_46 = slog::Group("h"s, nullptr);
  auto _eo_call_47 = slog::Group("g"s, slice<any>::of({_eo_call_46}));
  auto _eo_call_48 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_49 = slog::IntValue(3);
  auto _eo_call_50 = slog::AnyValue(_eo_call_49);
  auto _eo_call_51 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_52 = slog::Any("bs"s, slice<uint8_t>::of({1, 2, 3, 4}));
  auto _eo_call_53 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_54 = slog::Any("bs"s, json::RawMessage(eo::bytes_from_string("1234"s)));
  auto _eo_call_55 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_56 = slog::Int("a"s, 1);
  auto _eo_call_57 = slog::Int("b"s, 2);
  auto _eo_call_58 = slog::Int("c"s, 3);
  auto _eo_call_59 = slog::Group(""s, slice<any>::of({_eo_call_57, _eo_call_58}));
  auto _eo_call_60 = slog::Int("d"s, 4);
  auto _eo_call_61 = removeKeys(slice<std::string>::of({slog::LevelKey}));
  auto _eo_call_62 = slog::Int("a"s, 1);
  auto _eo_call_63 = slog::Group("g"s, slice<any>::of({_eo_call_62}));
  auto _eo_call_64 = slog::Int("b"s, 2);
  auto _eo_call_65 = slog::Group("h"s, slice<any>::of({_eo_call_64}));
  auto _eo_call_66 = slog::Int("c"s, 3);
  auto _eo_call_67 = slog::Group("i"s, slice<any>::of({_eo_call_66}));
  auto _eo_call_68 = slog::Int("a"s, 1);
  auto _eo_call_69 = slog::Int("c"s, 3);
  auto _eo_call_70 = slog::Group(""s, slice<any>::of({_eo_call_69}));
  auto _eo_call_71 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey, slog::MessageKey, "a"s}));
  auto _eo_call_72 = slog::Int("c"s, 3);
  auto _eo_call_73 = slog::Group("i"s, slice<any>::of({_eo_call_72}));
  auto _eo_call_74 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey, slog::MessageKey, "a"s, "b"s}));
  auto _eo_call_75 = slog::Int("c"s, 3);
  auto _eo_call_76 = slog::Group("i"s, slice<any>::of({_eo_call_75}));
  auto _eo_call_77 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey, slog::MessageKey, "a"s, "c"s}));
  auto _eo_call_78 = slog::Int("c"s, 3);
  auto _eo_call_79 = slog::Group("i"s, slice<any>::of({_eo_call_78}));
  auto _eo_call_80 = slog::Any("name"s, logValueName{"Perry"s, "Platypus"s});
  auto _eo_call_81 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey}));
  auto _eo_call_82 = slog::String(" needs quoting "s, "v"s);
  auto _eo_call_83 = slog::String("NotNeedsQuoting"s, "v"s);
  auto _eo_call_84 = slog::Group("prefix"s, slice<any>::of({_eo_call_82, _eo_call_83}));
  auto _eo_call_85 = slog::String(" needs quoting "s, "v"s);
  auto _eo_call_86 = slog::String("NotNeedsQuoting"s, "v"s);
  auto _eo_call_87 = slog::Group("prefix needs quoting"s, slice<any>::of({_eo_call_85, _eo_call_86}));
  auto _eo_call_88 = removeKeys(slice<std::string>::of({slog::TimeKey, "a"s}));
  auto _eo_call_89 = slog::Int("a"s, 1);
  auto _eo_call_90 = slog::Group("g"s, slice<any>::of({_eo_call_89}));
  auto _eo_call_91 = slog::Int("b"s, 2);
  auto _eo_call_92 = slog::Int("a"s, 1);
  auto _eo_call_93 = slog::Int("c"s, 3);
  auto _eo_call_94 = slog::Group("h"s, slice<any>::of({_eo_call_92, _eo_call_93}));
  auto _eo_call_95 = slog::Int("b"s, 1);
  auto _eo_call_96 = slog::Int("x"s, 1);
  auto _eo_call_97 = slog::Int("y"s, 2);
  auto _eo_call_98 = slog::Group("h"s, slice<any>::of({_eo_call_97}));
  auto _eo_call_99 = slog::Group("g"s, slice<any>::of({_eo_call_96, _eo_call_98}));
  auto _eo_call_100 = slog::Int("z"s, 3);
  auto _eo_call_101 = removeKeys(slice<std::string>::of({slog::TimeKey}));
  return slice<handlerCase>::of({handlerCase{.name = "basic"s, .attrs = attrs},
    handlerCase{.name = "empty key"s,
      .attrs = eo::append(eo::subslice(attrs, 0, eo::len(attrs), eo::len(attrs)), {_eo_call_3})},
    handlerCase{.name = "cap keys"s, .replace = upperCaseKey, .attrs = attrs},
    handlerCase{.name = "remove all"s, .replace = removeAll, .attrs = attrs},
    handlerCase{.name = "preformatted"s, .with = withPre, .attrs = attrs},
    handlerCase{.name = "preformatted cap keys"s, .replace = upperCaseKey, .with = withPre, .attrs = attrs},
    handlerCase{.name = "preformatted remove all"s, .replace = removeAll, .with = withPre, .attrs = attrs},
    handlerCase{.name = "remove built-in"s, .replace = _eo_call_4, .attrs = attrs},
    handlerCase{.name = "preformatted remove built-in"s, .replace = _eo_call_5, .with = withPre, .attrs = attrs},
    handlerCase{.name = "groups"s,
      .replace = _eo_call_6,
      .attrs = slice<slog::Attr>::of({_eo_call_7, _eo_call_12, _eo_call_13})},
    handlerCase{.name = "empty group"s,
      .replace = _eo_call_14,
      .attrs = slice<slog::Attr>::of({_eo_call_15, _eo_call_17})},
    handlerCase{.name = "nested empty group"s, .replace = _eo_call_18, .attrs = slice<slog::Attr>::of({_eo_call_22})},
    handlerCase{.name = "nested non-empty group"s,
      .replace = _eo_call_23,
      .attrs = slice<slog::Attr>::of({_eo_call_28})},
    handlerCase{.name = "escapes"s, .replace = _eo_call_29, .attrs = slice<slog::Attr>::of({_eo_call_30, _eo_call_33})},
    handlerCase{.name = "LogValuer"s,
      .replace = _eo_call_34,
      .attrs = slice<slog::Attr>::of({_eo_call_35, _eo_call_36, _eo_call_37})},
    handlerCase{.name = "resolve"s, .attrs = slice<slog::Attr>::of({_eo_call_38, _eo_call_39})},
    handlerCase{.name = "with-group"s, .replace = _eo_call_40, .with = withPreGroup, .attrs = attrs},
    handlerCase{.name = "preformatted with-groups"s, .replace = _eo_call_41, .with = withGroups, .attrs = attrs},
    handlerCase{.name = "two with-groups"s, .replace = _eo_call_42, .with = withTwoGroups, .attrs = attrs},
    handlerCase{.name = "empty with-groups"s, .replace = _eo_call_43, .with = withEmptyGroups},
    handlerCase{.name = "empty with-groups, no non-empty attrs"s, .replace = _eo_call_44, .with = withEmptyGroupAttrs},
    handlerCase{.name = "one empty with-group"s,
      .replace = _eo_call_45,
      .with = withOneEmptyGroup,
      .attrs = slice<slog::Attr>::of({_eo_call_47})},
    handlerCase{.name = "GroupValue as Attr value"s,
      .replace = _eo_call_48,
      .attrs = slice<slog::Attr>::of({slog::Attr{.Key = "v"s, .Value = _eo_call_50}})},
    handlerCase{.name = "byte slice"s, .replace = _eo_call_51, .attrs = slice<slog::Attr>::of({_eo_call_52})},
    handlerCase{.name = "json.RawMessage"s, .replace = _eo_call_53, .attrs = slice<slog::Attr>::of({_eo_call_54})},
    handlerCase{.name = "inline group"s,
      .replace = _eo_call_55,
      .attrs = slice<slog::Attr>::of({_eo_call_56, _eo_call_59, _eo_call_60})},
    handlerCase{.name = "unavailable source"s, .replace = _eo_call_61, .addSource = true, .attrs = attrs},
    handlerCase{.name = "replace built-in with group"s, .replace = replaceGroupBuiltin},
    handlerCase{.name = "replace empty"s, .replace = removeAll, .attrs = slice<slog::Attr>::of({_eo_call_63})},
    handlerCase{.name = "replace empty 1"s,
      .replace = removeAll,
      .with = withGA,
      .attrs = slice<slog::Attr>::of({_eo_call_65})},
    handlerCase{.name = "replace empty 2"s,
      .replace = removeAll,
      .with = withGAHB,
      .attrs = slice<slog::Attr>::of({_eo_call_67})},
    handlerCase{.name = "replace empty 3"s,
      .replace = removeAll,
      .with = withG,
      .attrs = slice<slog::Attr>::of({_eo_call_68})},
    handlerCase{.name = "replace empty inline"s,
      .replace = removeAll,
      .with = withGAHB,
      .attrs = slice<slog::Attr>::of({_eo_call_70})},
    handlerCase{.name = "replace partial empty attrs 1"s,
      .replace = _eo_call_71,
      .with = withGAHB,
      .attrs = slice<slog::Attr>::of({_eo_call_73})},
    handlerCase{.name = "replace partial empty attrs 2"s,
      .replace = _eo_call_74,
      .with = withGANHB,
      .attrs = slice<slog::Attr>::of({_eo_call_76})},
    handlerCase{.name = "replace partial empty attrs 3"s,
      .replace = _eo_call_77,
      .with = withGXANHB,
      .attrs = slice<slog::Attr>::of({_eo_call_79})},
    handlerCase{.name = "replace resolved group"s,
      .replace = replaceResolvedGroup,
      .attrs = slice<slog::Attr>::of({_eo_call_80})},
    handlerCase{.name = "group and key (or both) needs quoting"s,
      .replace = _eo_call_81,
      .attrs = slice<slog::Attr>::of({_eo_call_84, _eo_call_87})},
    handlerCase{.name = "group emptied by ReplaceAttr"s,
      .replace = _eo_call_88,
      .attrs = slice<slog::Attr>::of({_eo_call_90, _eo_call_91, _eo_call_94})},
    handlerCase{.name = "replace with LogValuer"s,
      .replace = replaceWithLogValuer,
      .attrs = slice<slog::Attr>::of({_eo_call_95})},
    handlerCase{.name = "replace sees groups"s,
      .replace = replaceWithGroups,
      .with = withGroups,
      .attrs = slice<slog::Attr>::of({_eo_call_99, _eo_call_100})},
    handlerCase{.name = "empty WithAttrs"s, .replace = _eo_call_101, .with = withEmptyAttrs, .attrs = attrs}});
}

void handlers() {
  fmt::Println("-- handlers"s);
  for (auto [_eo_range_key, test] : eo::range(handlerCases())) {
    auto r = slog::NewRecord(testTime, slog::LevelInfo, "message"s, 0);
    slog::Record::AddAttrs(ref(r), test.attrs);
    auto buf = New<bytes::Buffer>();
    auto opts = slog::HandlerOptions{.AddSource = test.addSource, .ReplaceAttr = test.replace};
    auto _eo_call_0 = slog::NewTextHandler(buf, ref(opts));
    auto _eo_call_1 = slog::NewJSONHandler(buf, ref(opts));
    for (auto [_eo_range_key, h] : eo::range(slice<slog::Handler>::of({_eo_call_0, _eo_call_1}))) {
      if (test.with != nullptr) {
        h = test.with(h);
      }
      bytes::Buffer::Reset(buf);
      if (auto err = h.Handle(nullptr, r); err != nullptr) {
        fmt::Println(err);
      }
      fmt::Printf("%s: %s"s, test.name, bytes::Buffer::String(buf));
    }
  }
}

void textHandler() {
  fmt::Println("-- text handler"s);
  ptr<text> nilText{};
  auto _eo_call_0 = slog::Int("a"s, 1);
  auto _eo_call_1 = slog::String("x = y"s, R"(qu"o)"s);
  auto _eo_call_2 = slog::Any("name"s, name{"Ren"s, "Hoek"s});
  auto _eo_call_3 = slog::Any("x"s, New<pair>(pair{.A = 1, .b = 2}));
  auto _eo_call_4 = slog::Any("t"s, text{"abc"s});
  auto _eo_call_5 = slog::Any("t"s, text{""s});
  auto _eo_call_6 = slog::Any("t"s, nilText);
  auto _eo_call_7 = slog::Any("a"s, nullptr);
  auto _eo_call_8 = slog::Any("e"s, io::EOF_);
  auto _eo_call_9 = slog::Any("s"s, slice<std::string>::of({"a b"s, "c"s}));
  auto _eo_call_10 = slog::Any("m"s, map<std::string, int64_t>::of({{"z"s, 1}, {"a"s, 2}}));
  auto _eo_call_11 = slog::Any("l"s, slog::Level_{5});
  auto _eo_call_12 = slog::Any("k"s, slog::KindGroup);
  auto _eo_call_13 = slog::Float64("f"s, 1e-7);
  auto _eo_call_14 = math::NaN();
  auto _eo_call_15 = slog::Float64("nan"s, _eo_call_14);
  auto _eo_call_16 = slog::Duration("d"s, time::Duration{1500000000});
  auto _eo_call_17 = time::FixedZone(""s, -25200);
  auto _eo_call_18 = time::Date(2000, time::Month{1}, 2, 3, 4, 5, 123456789, _eo_call_17);
  auto _eo_call_19 = slog::Time("t"s, _eo_call_18);
  auto _eo_call_20 = slog::Time("t0"s, time::Time{});
  auto _eo_call_21 = slog::String("empty"s, ""s);
  auto _eo_call_22 = slog::String("utf8"s, "µåπ"s);
  auto _eo_call_23 = slog::String("bad"s, "badutf8\x{F6}"s);
  auto _eo_call_24 = slog::String("nbsp"s, "a\u00a0b"s);
  auto _eo_call_25 = slog::String("ctl"s, "\u0085"s);
  auto _eo_call_26 = slog::String("repl"s, "\ufffd"s);
  auto _eo_call_27 = slog::String("bs"s, R"(a\b)"s);
  auto _eo_call_28 = slog::Any("bytes"s, eo::bytes_from_string("a\"b"s));
  auto _eo_call_29 = slog::Any("rawjson"s, json::RawMessage(eo::bytes_from_string(R"({"a":1})"s)));
  for (auto [_eo_range_key, a] : eo::range(slice<slog::Attr>::of({_eo_call_0,
         _eo_call_1,
         _eo_call_2,
         _eo_call_3,
         _eo_call_4,
         _eo_call_5,
         _eo_call_6,
         _eo_call_7,
         _eo_call_8,
         _eo_call_9,
         _eo_call_10,
         _eo_call_11,
         _eo_call_12,
         _eo_call_13,
         _eo_call_15,
         _eo_call_16,
         _eo_call_19,
         _eo_call_20,
         _eo_call_21,
         _eo_call_22,
         _eo_call_23,
         _eo_call_24,
         _eo_call_25,
         _eo_call_26,
         _eo_call_27,
         _eo_call_28,
         _eo_call_29}))) {
    for (auto [_eo_range_key, opts] : eo::range(slice<slog::HandlerOptions>::of(
           {slog::HandlerOptions{}, slog::HandlerOptions{.ReplaceAttr = upperCaseKey}}))) {
      auto buf = New<bytes::Buffer>();
      auto h = slog::NewTextHandler(buf, ref(opts));
      auto r = slog::NewRecord(testTime, slog::LevelInfo, "a message"s, 0);
      slog::Record::AddAttrs(ref(r), slice<slog::Attr>::of({a}));
      if (auto err = slog::TextHandler::Handle(h, context::Background(), r); err != nullptr) {
        fmt::Println(err);
      }
      fmt::Print(bytes::Buffer::String(buf));
    }
  }

  auto buf = New<bytes::Buffer>();
  slog::Handler h = slog::NewTextHandler(buf, nullptr);
  auto _eo_call_30 = slog::Duration("dur"s, time::Minute);
  auto _eo_call_31 = slog::Bool("b"s, true);
  h = h.WithAttrs(slice<slog::Attr>::of({_eo_call_30, _eo_call_31}));
  // Also test omitting time.
  auto r = slog::NewRecord(time::Time{}, slog::Level_{0} /* 0 Level is INFO */, "m"s, 0);
  auto _eo_call_32 = slog::Int("a"s, 1);
  slog::Record::AddAttrs(ref(r), slice<slog::Attr>::of({_eo_call_32}));
  h.Handle(context::Background(), r);
  fmt::Print(bytes::Buffer::String(buf));

  auto _eo_call_33 = time::Date(2000, time::Month{1}, 2, 3, 4, 5, 0, time::UTC);
  auto _eo_call_34 = time::FixedZone("A"s, 19800);
  auto _eo_call_35 = time::Date(2000, time::Month{1}, 2, 3, 4, 5, 400, _eo_call_34);
  auto _eo_call_36 = time::Date(2000, time::Month{11}, 12, 3, 4, 500, 50000000, time::UTC);
  auto _eo_call_37 = time::Date(2000, time::Month{11}, 12, 3, 4, 5, 999999999, time::UTC);
  auto _eo_call_38 = time::Date(-1, time::Month{1}, 1, 0, 0, 0, 0, time::UTC);
  auto _eo_call_39 = time::Date(12345, time::Month{1}, 1, 0, 0, 0, 0, time::UTC);
  for (auto [_eo_range_key, tm] :
    eo::range(slice<time::Time>::of({_eo_call_33, _eo_call_35, _eo_call_36, _eo_call_37, _eo_call_38, _eo_call_39}))) {
    bytes::Buffer::Reset(buf);
    auto _eo_shadow_h = slog::NewTextHandler(buf, nullptr);
    slog::TextHandler::Handle(_eo_shadow_h, nullptr, slog::NewRecord(tm, slog::LevelDebug, "t"s, 0));
    fmt::Print(bytes::Buffer::String(buf));
    bytes::Buffer::Reset(buf);
    auto j = slog::NewJSONHandler(buf, nullptr);
    slog::JSONHandler::Handle(j, nullptr, slog::NewRecord(tm, slog::LevelDebug, "t"s, 0));
    fmt::Print(bytes::Buffer::String(buf));
  }
}

void jsonHandler() {
  fmt::Println("-- json handler"s);
  for (auto [_eo_range_key, opts] : eo::range(slice<slog::HandlerOptions>::of(
         {slog::HandlerOptions{}, slog::HandlerOptions{.ReplaceAttr = upperCaseKey}}))) {
    auto buf = New<bytes::Buffer>();
    auto h = slog::NewJSONHandler(buf, ref(opts));
    auto r = slog::NewRecord(testTime, slog::LevelInfo, "m"s, 0);
    auto _eo_call_0 = slog::Int("a"s, 1);
    auto _eo_call_1 = slog::Any("m"s, map<std::string, int64_t>::of({{"b"s, 2}}));
    slog::Record::AddAttrs(ref(r), slice<slog::Attr>::of({_eo_call_0, _eo_call_1}));
    slog::JSONHandler::Handle(h, context::Background(), r);
    fmt::Print(bytes::Buffer::String(buf));
  }

  auto _eo_call_2 = math::NaN();
  auto _eo_call_3 = math::Inf(+1);
  auto _eo_call_4 = math::Inf(-1);
  for (auto [_eo_range_key, value] : eo::range(slice<any>::of({"hello\r\n\t\a"s,
         R"("[{escape}]")"s,
         "<escapeHTML&>"s,
         "\u03B8\u2028\u2029\uFFFF\x{F6}"s,
         R"(-123)"s,
         int64_t{-9200123456789123456},
         uint64_t{9200123456789123456u},
         double{-12.75},
         double{1.23e-09},
         double{1e+21},
         double{1e+20},
         double{1e-06},
         float{0.1f},
         false,
         time::Minute,
         testTime,
         jsonMarshaler{"xyz"s},
         jsonMarshalerError{jsonMarshaler{"pqr"s}},
         slog::LevelWarn,
         slice<int64_t>::of({1, 2}),
         map<std::string, any>::of({{"b"s, nullptr}, {"a"s, eo::bytes_from_string("x"s)}}),
         pair{1, 2},
         _eo_call_2,
         _eo_call_3,
         _eo_call_4,
         io::EOF_,
         jsonMarshaler{""s},
         New<jsonMarshaler>(jsonMarshaler{"p"s}),
         ptr<jsonMarshaler>{},
         nullptr}))) {
    auto buf = New<bytes::Buffer>();
    auto _eo_call_5 = removeKeys(slice<std::string>::of({slog::TimeKey, slog::LevelKey, slog::MessageKey}));
    auto h = slog::NewJSONHandler(buf, New<slog::HandlerOptions>(slog::HandlerOptions{.ReplaceAttr = _eo_call_5}));
    auto r = slog::NewRecord(time::Time{}, slog::LevelInfo, ""s, 0);
    auto _eo_call_6 = slog::Any("v"s, value);
    slog::Record::AddAttrs(ref(r), slice<slog::Attr>::of({_eo_call_6}));
    slog::JSONHandler::Handle(h, nullptr, r);
    auto want = New<bytes::Buffer>();
    auto enc = json::NewEncoder(want);
    json::Encoder::SetEscapeHTML(enc, false);
    auto err = json::Encoder::Encode(enc, value);
    auto _eo_call_7 = bytes::Buffer::String(buf);
    auto _eo_call_8 = strings::TrimSuffix(_eo_call_7, "\n"s);
    auto _eo_call_9 = bytes::Buffer::String(want);
    auto _eo_call_10 = strings::TrimSuffix(_eo_call_9, "\n"s);
    fmt::Printf("%s %s %v\n"s, _eo_call_8, _eo_call_10, err);
  }
}

void handlerEnabled() {
  fmt::Println("-- handler enabled"s);
  auto levelVar = [=](slog::Level_ l) mutable -> ptr<slog::LevelVar> {
    auto al = New<slog::LevelVar>();
    slog::LevelVar::Set(al, l);
    return al;
  };
  auto _eo_call_0 = levelVar(slog::LevelWarn);
  auto _eo_call_1 = levelVar(slog::LevelDebug);
  for (auto [_eo_range_key, leveler] : eo::range(slice<slog::Leveler>::of(
         {nullptr, slog::LevelWarn, New<slog::LevelVar>(), _eo_call_0, slog::LevelDebug, _eo_call_1}))) {
    auto h = slog::NewTextHandler(io::Discard, New<slog::HandlerOptions>(slog::HandlerOptions{.Level = leveler}));
    auto j = slog::NewJSONHandler(io::Discard, New<slog::HandlerOptions>(slog::HandlerOptions{.Level = leveler}));
    auto _eo_call_2 = slog::TextHandler::Enabled(h, nullptr, slog::LevelInfo);
    auto _eo_call_3 = context::Background();
    auto _eo_call_4 = slog::JSONHandler::Enabled(j, _eo_call_3, slog::LevelInfo);
    auto _eo_call_5 = slog::TextHandler::Enabled(h, nullptr, slog::LevelError);
    fmt::Println(_eo_call_2, _eo_call_4, _eo_call_5);
  }
  auto lv = levelVar(slog::LevelError);
  auto h = slog::NewTextHandler(io::Discard, New<slog::HandlerOptions>(slog::HandlerOptions{.Level = lv}));
  fmt::Println(slog::TextHandler::Enabled(h, nullptr, slog::LevelWarn));
  slog::LevelVar::Set(lv, slog::LevelWarn);
  fmt::Println(slog::TextHandler::Enabled(h, nullptr, slog::LevelWarn));
  auto d = slog::DiscardHandler;
  auto _eo_call_6 = d.Enabled(nullptr, slog::LevelError);
  auto _eo_call_7 = d.Handle(nullptr, slog::Record{});
  auto _eo_call_8 = d.WithAttrs(nullptr);
  auto _eo_call_9 = d.WithGroup("g"s);
  fmt::Println(_eo_call_6, _eo_call_7, _eo_call_8 == d, _eo_call_9 == d);
  auto l = slog::New(slog::DiscardHandler);
  slog::Logger::Info(l, "msg"s, slice<any>::of({"a"s, int64_t{1}, "b"s, int64_t{2}}));
  auto _eo_call_10 = slog::Int("a"s, 1);
  auto _eo_call_11 = slog::String("b"s, "two"s);
  slog::Logger::Log(l, nullptr, slog::Level_{5}, "w"s, slice<any>::of({_eo_call_10, _eo_call_11}));
  auto _eo_call_12 = slog::Int("a"s, 1);
  auto _eo_call_13 = slog::String("b"s, "two"s);
  slog::Logger::LogAttrs(l, nullptr, slog::Level_{1}, "a b c"s, slice<slog::Attr>::of({_eo_call_12, _eo_call_13}));
}

auto recordGroups(slice<std::string> gs, slog::Attr a) -> slog::Attr {
  auto v = slog::Value::String(a.Value);
  if (a.Key == slog::TimeKey) {
    v = "<now>"s;
  }
  auto _eo_call_0 = strings::Join(gs, ","s);
  replaceAttrGroups = eo::append(replaceAttrGroups, {ga{_eo_call_0, a.Key, v}});
  return a;
}

void loggers() {
  fmt::Println("-- loggers"s);
  auto buf = New<bytes::Buffer>();
  auto _eo_call_0 =
    slog::NewTextHandler(buf, New<slog::HandlerOptions>(slog::HandlerOptions{.ReplaceAttr = removeTime}));
  auto l = slog::New(_eo_call_0);
  slog::Logger::Info(l, "msg"s, slice<any>::of({"a"s, int64_t{1}, "b"s, int64_t{2}}));
  auto _eo_call_1 = slog::Int("a"s, 1);
  slog::Logger::Debug(l, "bg"s, slice<any>::of({_eo_call_1, "b"s, int64_t{2}}));
  auto _eo_call_2 = slog::Duration("dur"s, time::Duration{3000000000});
  slog::Logger::Warn(l, "w"s, slice<any>::of({_eo_call_2}));
  slog::Logger::Error(l, "bad"s, slice<any>::of({"a"s, int64_t{1}}));
  auto _eo_call_3 = slog::Int("a"s, 1);
  auto _eo_call_4 = slog::String("b"s, "two"s);
  slog::Logger::Log(l, nullptr, slog::Level_{5}, "w"s, slice<any>::of({_eo_call_3, _eo_call_4}));
  auto _eo_call_5 = context::Background();
  auto _eo_call_6 = slog::Int("a"s, 1);
  auto _eo_call_7 = slog::String("b"s, "two"s);
  slog::Logger::LogAttrs(l, _eo_call_5, slog::Level_{1}, "a b c"s, slice<slog::Attr>::of({_eo_call_6, _eo_call_7}));
  auto _eo_call_8 = slog::Int("i"s, 1);
  slog::Logger::Info(l, "info"s, slice<any>::of({"a"s, slice<slog::Attr>::of({_eo_call_8})}));
  auto _eo_call_9 = slog::Int("i"s, 1);
  auto _eo_call_10 = slog::GroupValue(slice<slog::Attr>::of({_eo_call_9}));
  slog::Logger::Info(l, "info"s, slice<any>::of({"a"s, _eo_call_10}));
  slog::Logger::DebugContext(l, nullptr, "dc"s, nullptr);
  slog::Logger::InfoContext(l, nullptr, "ic"s, slice<any>::of({"k"s, "v"s}));
  auto _eo_call_11 = context::Background();
  slog::Logger::WarnContext(l, _eo_call_11, "wc"s, nullptr);
  slog::Logger::ErrorContext(l, nullptr, "ec"s, slice<any>::of({"err"s, io::EOF_, "c"s, int64_t{3}}));
  auto args = slice<any>::of({"err"s, io::EOF_, "a"s});
  slog::Logger::Error(l, "msg"s, args);
  fmt::Print(bytes::Buffer::String(buf));
  auto _eo_call_12 = slog::Logger::Enabled(l, nullptr, slog::LevelDebug);
  auto _eo_call_13 = slog::Logger::Enabled(l, nullptr, slog::LevelInfo);
  fmt::Println(_eo_call_12, _eo_call_13);

  // A second call to Logger.With does not corrupt the original.
  bytes::Buffer::Reset(buf);
  auto _eo_call_14 =
    slog::NewTextHandler(buf, New<slog::HandlerOptions>(slog::HandlerOptions{.ReplaceAttr = removeTime}));
  auto _eo_call_15 = slog::New(_eo_call_14);
  auto _eo_call_16 = slog::String("app"s, "playground"s);
  auto _eo_call_17 = slog::String("role"s, "tester"s);
  auto _eo_call_18 = slog::Int("data_version"s, 2);
  auto logger = slog::Logger::With(_eo_call_15, slice<any>::of({_eo_call_16, _eo_call_17, _eo_call_18}));
  auto appLogger = slog::Logger::With(logger, slice<any>::of({"type"s, "log"s})); // this becomes type=met
  slog::Logger::With(logger, slice<any>::of({"type"s, "metric"s}));
  slog::Logger::Info(appLogger, "foo"s, nullptr);
  auto _eo_call_19 = slog::Logger::WithGroup(logger, "g"s);
  auto _eo_call_20 = slog::Logger::With(_eo_call_19, slice<any>::of({"a"s, int64_t{1}}));
  auto _eo_call_21 = slog::Logger::WithGroup(_eo_call_20, "h"s);
  slog::Logger::Info(_eo_call_21, "bar"s, slice<any>::of({"b"s, int64_t{2}}));
  auto _eo_call_22 = slog::Logger::WithGroup(logger, "g"s);
  auto _eo_call_23 = slog::Logger::WithGroup(_eo_call_22, ""s);
  slog::Logger::Info(_eo_call_23, "baz"s, nullptr);
  fmt::Print(bytes::Buffer::String(buf));

  // ReplaceAttr is called with the correct groups.
  auto h =
    slog::NewTextHandler(io::Discard, New<slog::HandlerOptions>(slog::HandlerOptions{.ReplaceAttr = recordGroups}));
  auto _eo_call_24 = slog::New(h);
  auto _eo_call_25 = slog::Int("a"s, 1);
  auto _eo_call_26 = slog::Logger::With(_eo_call_24, slice<any>::of({_eo_call_25}));
  auto _eo_call_27 = slog::Logger::WithGroup(_eo_call_26, "g1"s);
  auto _eo_call_28 = slog::Int("b"s, 2);
  auto _eo_call_29 = slog::Logger::With(_eo_call_27, slice<any>::of({_eo_call_28}));
  auto _eo_call_30 = slog::Logger::WithGroup(_eo_call_29, "g2"s);
  auto _eo_call_31 = slog::Int("c"s, 3);
  auto _eo_call_32 = slog::Int("d"s, 4);
  auto _eo_call_33 = slog::Group("g3"s, slice<any>::of({_eo_call_32}));
  auto _eo_call_34 = slog::Int("e"s, 5);
  auto _eo_call_35 = slog::Logger::With(_eo_call_30, slice<any>::of({_eo_call_31, _eo_call_33, _eo_call_34}));
  auto _eo_call_36 = slog::Int("f"s, 6);
  auto _eo_call_37 = slog::Int("h"s, 7);
  auto _eo_call_38 = slog::Group("g4"s, slice<any>::of({_eo_call_37}));
  auto _eo_call_39 = slog::Int("i"s, 8);
  slog::Logger::Info(_eo_call_35, "m"s, slice<any>::of({_eo_call_36, _eo_call_38, _eo_call_39}));
  for (auto [_eo_range_key, g] : eo::range(replaceAttrGroups)) {
    fmt::Printf("%q %q %q\n"s, g.groups, g.key, g.val);
  }

  // Attrs go to the handler.
  auto _eo_call_40 = slog::New(New<captureHandler>(captureHandler{}));
  auto l1 = slog::Logger::With(_eo_call_40, slice<any>::of({"a"s, int64_t{1}}));
  auto _eo_call_41 = slog::Logger::Handler(l1);
  auto _eo_call_42 = slog::New(_eo_call_41);
  auto _eo_call_43 = slog::Logger::With(_eo_call_42, slice<any>::of({"b"s, int64_t{2}}));
  auto l2 = slog::Logger::WithGroup(_eo_call_43, "G"s);
  slog::Logger::Info(l2, "m"s, slice<any>::of({"c"s, int64_t{3}}));
  auto _eo_call_44 = slog::Logger::Handler(l2);
  auto ch = eo::type_assert<ptr<captureHandler>>(_eo_call_44);
  // Go's Record.PC is the caller's program counter, which Eo does not have.
  auto _eo_call_45 = attrsSlice(ch->r);
  auto _eo_call_46 = time::Time::IsZero(ch->r.Time);
  fmt::Println(ch->attrs, _eo_call_45, ch->groups, ch->r.Message, ch->r.Level, _eo_call_46);
  for (auto [_eo_range_key, lv] :
    eo::range(slice<slog::Level_>::of({slog::LevelDebug, slog::LevelInfo, slog::LevelWarn, slog::LevelError}))) {
    ch->r = slog::Record{};
    auto l3 = slog::New(ch);
    if (auto _eo_switch = lv; _eo_switch == slog::LevelDebug) {
      auto _eo_call_47 = context::Background();
      slog::Logger::DebugContext(l3, _eo_call_47, "msg"s, nullptr);
    } else if (_eo_switch == slog::LevelInfo) {
      slog::Logger::InfoContext(l3, nullptr, "msg"s, nullptr);
    } else if (_eo_switch == slog::LevelWarn) {
      slog::Logger::WarnContext(l3, nullptr, "msg"s, nullptr);
    } else if (_eo_switch == slog::LevelError) {
      slog::Logger::ErrorContext(l3, nullptr, "msg"s, nullptr);
    }
    auto _eo_call_48 = context::Background();
    fmt::Println(ch->r.Level, ch->ctx == _eo_call_48);
  }

  // NewLogLogger
  bytes::Buffer::Reset(buf);
  auto _eo_call_49 =
    slog::NewTextHandler(buf, New<slog::HandlerOptions>(slog::HandlerOptions{.ReplaceAttr = removeTime}));
  auto ll = slog::NewLogLogger(_eo_call_49, slog::LevelWarn);
  log::Logger::Print(ll, slice<any>::of({"hello"s}));
  log::Logger::Printf(ll, "%d %s"s, slice<any>::of({int64_t{1}, "two\n"s}));
  log::Logger::Println(ll, slice<any>::of({"x"s, int64_t{3}}));
  fmt::Print(bytes::Buffer::String(buf));
  auto _eo_call_50 = log::Logger::Prefix(ll);
  auto _eo_call_51 = log::Logger::Flags(ll);
  fmt::Println(_eo_call_50 == ""s, _eo_call_51);

  // No-ops return the receiver.
  auto d = slog::Default();
  auto _eo_call_52 = slog::Logger::With(d, nullptr);
  auto _eo_call_53 = slog::With(nullptr);
  auto _eo_call_54 = slog::Logger::WithGroup(d, ""s);
  fmt::Println(_eo_call_52 == d, _eo_call_53 == d, _eo_call_54 == d);
}

void multiHandlers() {
  fmt::Println("-- multi handlers"s);
  auto buf1 = New<bytes::Buffer>();
  auto buf2 = New<bytes::Buffer>();
  auto h1 = slog::NewTextHandler(buf1, New<slog::HandlerOptions>(slog::HandlerOptions{.ReplaceAttr = removeTime}));
  auto h2 = slog::NewJSONHandler(buf2, New<slog::HandlerOptions>(slog::HandlerOptions{.ReplaceAttr = removeTime}));
  auto multi = slog::NewMultiHandler(slice<slog::Handler>::of({h1, h2}));
  auto logger = slog::New(multi);
  slog::Logger::Info(logger, "hello world"s, slice<any>::of({"user"s, "test"s}));
  auto _eo_call_0 = slog::Logger::With(logger, slice<any>::of({"request_id"s, "123"s}));
  slog::Logger::Info(_eo_call_0, "request processed"s, nullptr);
  auto _eo_call_1 = slog::Logger::WithGroup(logger, "req"s);
  slog::Logger::Info(_eo_call_1, "user login"s, slice<any>::of({"user_id"s, int64_t{42}}));
  auto _eo_call_2 = bytes::Buffer::String(buf1);
  auto _eo_call_3 = bytes::Buffer::String(buf2);
  fmt::Print(_eo_call_2, _eo_call_3);

  auto h3 =
    slog::NewTextHandler(io::Discard, New<slog::HandlerOptions>(slog::HandlerOptions{.Level = slog::LevelError}));
  auto h4 =
    slog::NewTextHandler(io::Discard, New<slog::HandlerOptions>(slog::HandlerOptions{.Level = slog::LevelInfo}));
  auto m2 = slog::NewMultiHandler(slice<slog::Handler>::of({h3, h4}));
  auto _eo_call_4 = context::Background();
  auto _eo_call_5 = slog::MultiHandler::Enabled(m2, _eo_call_4, slog::LevelInfo);
  auto _eo_call_6 = slog::MultiHandler::Enabled(m2, nullptr, slog::LevelError);
  auto _eo_call_7 = slog::MultiHandler::Enabled(m2, nullptr, slog::LevelDebug);
  fmt::Println(_eo_call_5, _eo_call_6, _eo_call_7);

  bytes::Buffer::Reset(buf1);
  bytes::Buffer::Reset(buf2);
  auto errFail = errors::New("mock failing"s);
  auto _eo_call_8 = slog::NewJSONHandler(buf2, nullptr);
  auto h5 = New<mockFailingHandler>(mockFailingHandler{.Handler = _eo_call_8, .err = errFail});
  auto m3 = slog::NewMultiHandler(slice<slog::Handler>::of({h5, h1, h5}));
  auto _eo_call_9 = context::Background();
  auto _eo_call_10 = slog::NewRecord(testTime, slog::LevelInfo, "test message"s, 0);
  auto err = slog::MultiHandler::Handle(m3, _eo_call_9, _eo_call_10);
  fmt::Println(errors::Is(err, errFail), err);
  auto _eo_call_11 = bytes::Buffer::String(buf1);
  auto _eo_call_12 = bytes::Buffer::String(buf2);
  fmt::Print(_eo_call_11, _eo_call_12);

  auto empty = slog::NewMultiHandler(nullptr);
  auto _eo_call_13 = slog::New(empty);
  slog::Logger::Info(_eo_call_13, "nothing"s, nullptr);
  auto _eo_call_14 = context::Background();
  auto _eo_call_15 = slog::NewRecord(testTime, slog::LevelInfo, "test"s, 0);
  auto _eo_call_16 = slog::MultiHandler::Handle(empty, _eo_call_14, _eo_call_15);
  auto _eo_call_17 = slog::MultiHandler::Enabled(empty, nullptr, slog::LevelError);
  fmt::Println(_eo_call_16, _eo_call_17);

  bytes::Buffer::Reset(buf1);
  auto hs = slice<slog::Handler>::of({h1});
  auto m4 = slog::NewMultiHandler(hs);
  eo::at(hs, 0) = nullptr;
  auto _eo_call_18 = context::Background();
  auto _eo_call_19 = slog::NewRecord(testTime, slog::LevelInfo, "test message"s, 0);
  fmt::Println(slog::MultiHandler::Handle(m4, _eo_call_18, _eo_call_19));
  fmt::Print(bytes::Buffer::String(buf1));
}

void bridge() {
  fmt::Println("-- bridge"s);
  auto logbuf = New<bytes::Buffer>();
  auto slogbuf = New<bytes::Buffer>();
  auto orig = slog::Default();
  auto origWriter = log::Writer();
  auto origFlags = log::Flags();
  fmt::Println(origFlags, origWriter == io::Writer(nullptr));

  // The default slog.Logger's handler uses the log package's default output.
  log::SetOutput(logbuf);
  log::SetFlags(0);
  slog::Info("msg"s, slice<any>::of({"a"s, int64_t{1}}));
  slog::Info("msg"s, slice<any>::of({"p"s, nullptr}));
  ptr<stringer> r{};
  slog::Info("msg"s, slice<any>::of({"r"s, r}));
  slog::Warn("msg"s, slice<any>::of({"b"s, int64_t{2}}));
  slog::Error("msg"s, slice<any>::of({"err"s, io::EOF_, "c"s, int64_t{3}}));
  slog::Debug("msg"s, slice<any>::of({"c"s, int64_t{3}}));
  slog::Log(nullptr, slog::Level_{1}, "log"s, slice<any>::of({"d"s, int64_t{4}}));
  auto _eo_call_0 = slog::Int("e"s, 5);
  slog::LogAttrs(nullptr, slog::Level_{3}, "logattrs"s, slice<slog::Attr>::of({_eo_call_0}));
  slog::InfoContext(nullptr, "ic"s, nullptr);
  slog::DebugContext(nullptr, "dc"s, nullptr);
  slog::WarnContext(nullptr, "wc"s, nullptr);
  slog::ErrorContext(nullptr, "ec"s, nullptr);
  auto _eo_call_1 = slog::With(slice<any>::of({"w"s, int64_t{1}}));
  auto _eo_call_2 = slog::Logger::WithGroup(_eo_call_1, "g"s);
  slog::Logger::Info(_eo_call_2, "with"s, slice<any>::of({"x"s, int64_t{2}}));
  log::SetPrefix("pfx: "s);
  slog::Info("prefixed"s, nullptr);
  log::SetFlags(log::Lmsgprefix);
  slog::Info("msgprefix"s, nullptr);
  log::SetPrefix(""s);
  log::SetFlags(0);
  // Wrapping the default handler.
  auto _eo_call_3 = slog::Default();
  auto _eo_call_4 = slog::Logger::Handler(_eo_call_3);
  auto logger = slog::New(wrappingHandler{_eo_call_4});
  slog::Logger::Info(logger, "msg"s, slice<any>::of({"d"s, int64_t{4}}));
  fmt::Print(bytes::Buffer::String(logbuf));
  bytes::Buffer::Reset(logbuf);

  // The level of the bridge.
  for (auto [_eo_range_key, lv] :
    eo::range(slice<slog::Level_>::of({slog::LevelDebug, slog::LevelInfo, slog::LevelWarn}))) {
    auto old = slog::SetLogLoggerLevel(lv);
    slog::Debug("a"s, nullptr);
    slog::Info("a"s, nullptr);
    fmt::Println(old);
  }
  slog::SetLogLoggerLevel(slog::LevelInfo);
  fmt::Print(bytes::Buffer::String(logbuf));
  bytes::Buffer::Reset(logbuf);

  // Panics in values.
  for (auto [_eo_range_key, in] : eo::range(slice<any>::of({ptr<panicTextAndJsonMarshaler>{},
         panicTextAndJsonMarshaler{io::ErrUnexpectedEOF},
         panicTextAndJsonMarshaler{"panicking"s},
         panicTextAndJsonMarshaler{int64_t{42}}}))) {
    slog::Info("msg"s, slice<any>::of({"p"s, in}));
  }
  fmt::Print(bytes::Buffer::String(logbuf));
  bytes::Buffer::Reset(logbuf);

  // Once slog.SetDefault is called, the direction is reversed: the default log.Logger's output goes
  // through the handler, and SetDefault clears the flags.
  log::SetFlags(log::Lmsgprefix);
  auto _eo_call_5 =
    slog::NewTextHandler(slogbuf, New<slog::HandlerOptions>(slog::HandlerOptions{.ReplaceAttr = removeTime}));
  slog::SetDefault(slog::New(_eo_call_5));
  auto _eo_call_6 = log::Flags();
  auto _eo_call_7 = slog::Default();
  fmt::Println(_eo_call_6, _eo_call_7 != orig);
  log::Print(slice<any>::of({"msg2"s}));
  log::Printf("%s %d\n\n"s, slice<any>::of({"two newlines"s, int64_t{2}}));
  log::Println(slice<any>::of({"ln"s, int64_t{3}}));
  log::Output(1, "output"s);
  slog::Info("direct"s, slice<any>::of({"a"s, int64_t{1}}));
  slog::SetLogLoggerLevel(slog::LevelError);
  log::Print(slice<any>::of({"error"s}));
  slog::SetLogLoggerLevel(slog::LevelInfo);
  fmt::Print(bytes::Buffer::String(slogbuf));
  bytes::Buffer::Reset(slogbuf);

  // Panics in values go through the JSON handler.
  auto _eo_call_8 =
    slog::NewJSONHandler(slogbuf, New<slog::HandlerOptions>(slog::HandlerOptions{.ReplaceAttr = removeTime}));
  slog::SetDefault(slog::New(_eo_call_8));
  for (auto [_eo_range_key, in] : eo::range(slice<any>::of({ptr<panicTextAndJsonMarshaler>{},
         panicTextAndJsonMarshaler{io::ErrUnexpectedEOF},
         panicTextAndJsonMarshaler{"panicking"s},
         panicTextAndJsonMarshaler{int64_t{42}}}))) {
    slog::Info("msg"s, slice<any>::of({"p"s, in}));
  }
  log::Print(slice<any>::of({"via log"s}));
  fmt::Print(bytes::Buffer::String(slogbuf));
  bytes::Buffer::Reset(slogbuf);

  // The default log.Logger always outputs at Info level.
  auto _eo_call_9 =
    slog::NewTextHandler(slogbuf, New<slog::HandlerOptions>(slog::HandlerOptions{.Level = slog::LevelWarn}));
  slog::SetDefault(slog::New(_eo_call_9));
  log::Print(slice<any>::of({"should not appear"s}));
  fmt::Printf("%q\n"s, bytes::Buffer::String(slogbuf));

  // Setting the default to a Logger with the default handler does not redirect log again, and
  // does not deadlock.
  slog::SetDefault(orig);
  slog::SetDefault(slog::Default());
  log::SetOutput(logbuf);
  log::SetFlags(0);
  slog::Info("A"s, nullptr);
  log::Print(slice<any>::of({"B"s}));
  fmt::Print(bytes::Buffer::String(logbuf));
  bytes::Buffer::Reset(logbuf);

  // Setting log's output again breaks the connection.
  auto _eo_call_10 = slog::NewTextHandler(slogbuf, nullptr);
  slog::SetDefault(slog::New(_eo_call_10));
  bytes::Buffer::Reset(slogbuf);
  log::SetOutput(logbuf);
  log::Print(slice<any>::of({"msg3"s}));
  auto _eo_call_11 = bytes::Buffer::String(logbuf);
  auto _eo_call_12 = bytes::Buffer::String(slogbuf);
  fmt::Printf("%q %q\n"s, _eo_call_11, _eo_call_12);

  slog::SetDefault(orig);
  log::SetOutput(origWriter);
  log::SetFlags(origFlags);
}

void logPackage() {
  fmt::Println("-- log"s);
  auto b = New<bytes::Buffer>();
  auto l = log::New(b, "Test:"s, 0);
  log::Logger::Println(l, slice<any>::of({"hello"s, int64_t{23}, "world"s}));
  log::Logger::Printf(l, "hello %d world"s, slice<any>::of({int64_t{23}}));
  log::Logger::Print(l, slice<any>::of({"hello"s, int64_t{23}, "world"s}));
  log::Logger::Print(l, slice<any>::of({"a"s, "b"s, int64_t{1}, int64_t{2}, "c"s}));
  log::Logger::Print(l, nullptr);
  log::Logger::Println(l, nullptr);
  log::Logger::Printf(l, ""s, nullptr);
  log::Logger::Output(l, 2, "out"s);
  log::Logger::SetFlags(l, log::Lmsgprefix);
  log::Logger::Print(l, slice<any>::of({"msgprefix"s}));
  log::Logger::SetPrefix(l, ""s);
  log::Logger::Print(l, slice<any>::of({"noprefix"s}));
  fmt::Print(bytes::Buffer::String(b));
  auto _eo_call_0 = log::Logger::Prefix(l);
  auto _eo_call_1 = log::Logger::Flags(l);
  auto _eo_call_2 = log::Logger::Writer(l);
  fmt::Println(_eo_call_0 == ""s, _eo_call_1, _eo_call_2 == io::Writer(b));

  // Flags with a time: check the shape of the header.
  bytes::Buffer::Reset(b);
  auto l2 = log::New(b, "P "s, log::Ldate | log::Ltime | log::Lmicroseconds | log::LUTC);
  log::Logger::Print(l2, slice<any>::of({"timed"s}));
  fmt::Println(shape(bytes::Buffer::String(b)));
  bytes::Buffer::Reset(b);
  log::Logger::SetFlags(l2, log::LstdFlags | log::Lmsgprefix);
  log::Logger::Print(l2, slice<any>::of({"timed"s}));
  fmt::Println(shape(bytes::Buffer::String(b)));
  bytes::Buffer::Reset(b);
  log::Logger::SetFlags(l2, log::Ltime);
  log::Logger::Print(l2, slice<any>::of({"timed"s}));
  fmt::Println(shape(bytes::Buffer::String(b)));
  bytes::Buffer::Reset(b);
  log::Logger::SetFlags(l2, log::Ldate);
  log::Logger::Print(l2, slice<any>::of({"timed"s}));
  fmt::Println(shape(bytes::Buffer::String(b)));
  bytes::Buffer::Reset(b);
  log::Logger::SetFlags(l2, log::Lmicroseconds | log::LUTC);
  log::Logger::Print(l2, slice<any>::of({"timed"s}));
  fmt::Println(shape(bytes::Buffer::String(b)));

  // Panic, Panicf, and Panicln log, then panic with the message.
  bytes::Buffer::Reset(b);
  log::Logger::SetFlags(l, 0);
  log::Logger::SetPrefix(l, "p:"s);
  fmt::Printf("%q\n"s,
    panics([=]() mutable { log::Logger::Panic(l, slice<any>::of({"a"s, int64_t{1}, int64_t{2}, "b"s})); }));
  fmt::Printf("%q\n"s,
    panics([=]() mutable { log::Logger::Panicf(l, "%d-%d"s, slice<any>::of({int64_t{1}, int64_t{2}})); }));
  fmt::Printf("%q\n"s, panics([=]() mutable { log::Logger::Panicln(l, slice<any>::of({"x"s, int64_t{1}})); }));
  fmt::Print(bytes::Buffer::String(b));

  // The package-level functions use the standard logger.
  bytes::Buffer::Reset(b);
  auto std_ = log::Default();
  log::SetOutput(b);
  log::SetFlags(0);
  log::SetPrefix("std "s);
  log::Print(slice<any>::of({"p"s, int64_t{1}}));
  log::Printf("%x"s, slice<any>::of({int64_t{255}}));
  log::Println(slice<any>::of({"ln"s}));
  log::Output(1, "output"s);
  fmt::Printf("%q\n"s, panics([=]() mutable { log::Panic(slice<any>::of({"x"s})); }));
  fmt::Printf("%q\n"s, panics([=]() mutable { log::Panicf("%v"s, slice<any>::of({true})); }));
  fmt::Printf("%q\n"s, panics([=]() mutable { log::Panicln(slice<any>::of({"y"s})); }));
  fmt::Print(bytes::Buffer::String(b));
  auto _eo_call_3 = log::Prefix();
  auto _eo_call_4 = log::Flags();
  auto _eo_call_5 = log::Writer();
  auto _eo_call_6 = log::Default();
  auto _eo_call_7 = log::Logger::Prefix(std_);
  fmt::Println(_eo_call_3, _eo_call_4, _eo_call_5 == io::Writer(b), std_ == _eo_call_6, _eo_call_7);
  log::SetPrefix(""s);

  // A Logger that writes to io.Discard formats nothing.
  auto l3 = log::New(io::Discard, ""s, 0);
  log::Logger::Print(l3, slice<any>::of({panicTextAndJsonMarshaler{"never"s}}));
  fmt::Println(log::Logger::Writer(l3) == io::Discard);

  // A zero Logger has no writer until SetOutput.
  auto l4 = New<log::Logger>();
  log::Logger::SetOutput(l4, b);
  bytes::Buffer::Reset(b);
  log::Logger::Print(l4, slice<any>::of({"zero logger"s}));
  fmt::Print(bytes::Buffer::String(b));
}

// shape replaces each digit with 9, so that a header with the time prints the same each run.
auto shape(std::string s) -> std::string {
  auto out = eo::bytes_from_string(s);
  for (auto i : eo::range(eo::len(out))) {
    if (eo::at(out, i) >= '0' && eo::at(out, i) <= '9') {
      eo::at(out, i) = '9';
    }
  }
  return eo::string_from_bytes(out);
}

auto runCheck(map<std::string, any> m, ::check c) -> std::string {
  for (auto [_eo_range_key, g] : eo::range(c.group)) {
    auto [v, ok] = eo::map_get_ok(m, g);
    if (!ok) {
      return fmt::Sprintf("missing group %q"s, g);
    }
    map<std::string, any> gm{};
    std::tie(gm, ok) = eo::type_assert_ok<map<std::string, any>>(v);
    if (!ok) {
      return fmt::Sprintf("value for group %q is not map[string]any"s, g);
    }
    m = gm;
  }
  auto [v, ok] = eo::map_get_ok(m, c.key);
  if (auto _eo_switch = c.op; _eo_switch == "missing"s) {
    if (ok) {
      return fmt::Sprintf("unexpected key %q"s, c.key);
    }
  } else if (_eo_switch == "has"s) {
    if (!ok) {
      return fmt::Sprintf("missing key %q"s, c.key);
    }
  } else {
    if (!ok) {
      return fmt::Sprintf("missing key %q"s, c.key);
    }
    if (v != c.want) {
      return fmt::Sprintf("%q: got %#v, want %#v"s, c.key, v, c.want);
    }
  }
  return ""s;
}

auto slogtestWrapper::Handle(ptr<slogtestWrapper> h, context::Context* ctx, slog::Record _eo_param_r) -> error {
  auto r = New<slog::Record>(_eo_param_r);
  h->mod(r);
  return h->Handler.Handle(ctx, *r);
}

auto slogtestCases() -> slice<slogtestCase> {
  return slice<slogtestCase>::of(
    {slogtestCase{.name = "built-ins"s,
       .f = [=](ptr<slog::Logger> l) mutable { slog::Logger::Info(l, "message"s, nullptr); },
       .checks = slice<::check>::of({::check{.op = "has"s, .key = slog::TimeKey},
         ::check{.op = "has"s, .key = slog::LevelKey},
         ::check{.op = "attr"s, .key = slog::MessageKey, .want = "message"s}})},
      slogtestCase{.name = "attrs"s,
        .f = [=](ptr<slog::Logger> l) mutable { slog::Logger::Info(l, "message"s, slice<any>::of({"k"s, "v"s})); },
        .checks = slice<::check>::of({::check{.op = "attr"s, .key = "k"s, .want = "v"s}})},
      slogtestCase{.name = "empty-attr"s,
        .f =
          [=](ptr<slog::Logger> l) mutable {
            slog::Logger::Info(l, "msg"s, slice<any>::of({"a"s, "b"s, ""s, nullptr, "c"s, "d"s}));
          },
        .checks = slice<::check>::of({::check{.op = "attr"s, .key = "a"s, .want = "b"s},
          ::check{.op = "missing"s, .key = ""s},
          ::check{.op = "attr"s, .key = "c"s, .want = "d"s}})},
      slogtestCase{.name = "zero-time"s,
        .f = [=](ptr<slog::Logger> l) mutable { slog::Logger::Info(l, "msg"s, slice<any>::of({"k"s, "v"s})); },
        .mod = [=](ptr<slog::Record> r) mutable { r->Time = time::Time{}; },
        .checks = slice<::check>::of({::check{.op = "missing"s, .key = slog::TimeKey}})},
      slogtestCase{.name = "WithAttrs"s,
        .f =
          [=](ptr<slog::Logger> l) mutable {
            auto l2 = slog::Logger::With(l, slice<any>::of({"a"s, "b"s}));
            slog::Logger::Info(l2, "msg"s, slice<any>::of({"k"s, "v"s}));
          },
        .checks = slice<::check>::of(
          {::check{.op = "attr"s, .key = "a"s, .want = "b"s}, ::check{.op = "attr"s, .key = "k"s, .want = "v"s}})},
      slogtestCase{.name = "groups"s,
        .f =
          [=](ptr<slog::Logger> l) mutable {
            auto c = slog::String("c"s, "d"s);
            auto g = slog::Group("G"s, slice<any>::of({c}));
            slog::Logger::Info(l, "msg"s, slice<any>::of({"a"s, "b"s, g, "e"s, "f"s}));
          },
        .checks = slice<::check>::of({::check{.op = "attr"s, .key = "a"s, .want = "b"s},
          ::check{.op = "attr"s, .group = slice<std::string>::of({"G"s}), .key = "c"s, .want = "d"s},
          ::check{.op = "attr"s, .key = "e"s, .want = "f"s}})},
      slogtestCase{.name = "empty-group"s,
        .f =
          [=](ptr<slog::Logger> l) mutable {
            auto g = slog::Group("G"s, nullptr);
            slog::Logger::Info(l, "msg"s, slice<any>::of({"a"s, "b"s, g, "e"s, "f"s}));
          },
        .checks = slice<::check>::of({::check{.op = "attr"s, .key = "a"s, .want = "b"s},
          ::check{.op = "missing"s, .key = "G"s},
          ::check{.op = "attr"s, .key = "e"s, .want = "f"s}})},
      slogtestCase{.name = "inline-group"s,
        .f =
          [=](ptr<slog::Logger> l) mutable {
            auto c = slog::String("c"s, "d"s);
            auto g = slog::Group(""s, slice<any>::of({c}));
            slog::Logger::Info(l, "msg"s, slice<any>::of({"a"s, "b"s, g, "e"s, "f"s}));
          },
        .checks = slice<::check>::of({::check{.op = "attr"s, .key = "a"s, .want = "b"s},
          ::check{.op = "attr"s, .key = "c"s, .want = "d"s},
          ::check{.op = "attr"s, .key = "e"s, .want = "f"s}})},
      slogtestCase{.name = "WithGroup"s,
        .f =
          [=](ptr<slog::Logger> l) mutable {
            auto l2 = slog::Logger::WithGroup(l, "G"s);
            slog::Logger::Info(l2, "msg"s, slice<any>::of({"a"s, "b"s}));
          },
        .checks = eo::append(eo::subslice(builtins, 0, 3, 3),
          {::check{.op = "missing"s, .key = "a"s},
            ::check{.op = "attr"s, .group = slice<std::string>::of({"G"s}), .key = "a"s, .want = "b"s}})},
      slogtestCase{.name = "multi-With"s,
        .f =
          [=](ptr<slog::Logger> l) mutable {
            auto _eo_call_0 = slog::Logger::With(l, slice<any>::of({"a"s, "b"s}));
            auto _eo_call_1 = slog::Logger::WithGroup(_eo_call_0, "G"s);
            auto _eo_call_2 = slog::Logger::With(_eo_call_1, slice<any>::of({"c"s, "d"s}));
            auto l2 = slog::Logger::WithGroup(_eo_call_2, "H"s);
            slog::Logger::Info(l2, "msg"s, slice<any>::of({"e"s, "f"s}));
          },
        .checks = eo::append(eo::subslice(builtins, 0, 3, 3),
          {::check{.op = "attr"s, .key = "a"s, .want = "b"s},
            ::check{.op = "attr"s, .group = slice<std::string>::of({"G"s}), .key = "c"s, .want = "d"s},
            ::check{.op = "attr"s, .group = slice<std::string>::of({"G"s, "H"s}), .key = "e"s, .want = "f"s}})},
      slogtestCase{.name = "empty-group-record"s,
        .f =
          [=](ptr<slog::Logger> l) mutable {
            auto _eo_call_3 = slog::Logger::With(l, slice<any>::of({"a"s, "b"s}));
            auto _eo_call_4 = slog::Logger::WithGroup(_eo_call_3, "G"s);
            auto _eo_call_5 = slog::Logger::With(_eo_call_4, slice<any>::of({"c"s, "d"s}));
            auto l2 = slog::Logger::WithGroup(_eo_call_5, "H"s);
            slog::Logger::Info(l2, "msg"s, nullptr);
          },
        .checks = eo::append(eo::subslice(builtins, 0, 3, 3),
          {::check{.op = "attr"s, .key = "a"s, .want = "b"s},
            ::check{.op = "attr"s, .group = slice<std::string>::of({"G"s}), .key = "c"s, .want = "d"s},
            ::check{.op = "missing"s, .group = slice<std::string>::of({"G"s}), .key = "H"s}})},
      slogtestCase{.name = "nested-empty-group-record"s,
        .f =
          [=](ptr<slog::Logger> l) mutable {
            auto _eo_call_6 = slog::Logger::With(l, slice<any>::of({"a"s, "b"s}));
            auto _eo_call_7 = slog::Logger::WithGroup(_eo_call_6, "G"s);
            auto _eo_call_8 = slog::Logger::With(_eo_call_7, slice<any>::of({"c"s, "d"s}));
            auto _eo_call_9 = slog::Logger::WithGroup(_eo_call_8, "H"s);
            auto l2 = slog::Logger::WithGroup(_eo_call_9, "I"s);
            slog::Logger::Info(l2, "msg"s, nullptr);
          },
        .checks = eo::append(eo::subslice(builtins, 0, 3, 3),
          {::check{.op = "attr"s, .key = "a"s, .want = "b"s},
            ::check{.op = "attr"s, .group = slice<std::string>::of({"G"s}), .key = "c"s, .want = "d"s},
            ::check{.op = "missing"s, .group = slice<std::string>::of({"G"s}), .key = "H"s},
            ::check{.op = "missing"s, .group = slice<std::string>::of({"G"s}), .key = "I"s}})},
      slogtestCase{.name = "resolve"s,
        .f =
          [=](ptr<slog::Logger> l) mutable {
            auto v = slog::StringValue("replaced"s);
            slog::Logger::Info(l, "msg"s, slice<any>::of({"k"s, New<replace>(replace{v})}));
          },
        .checks = slice<::check>::of({::check{.op = "attr"s, .key = "k"s, .want = "replaced"s}})},
      slogtestCase{.name = "resolve-groups"s,
        .f =
          [=](ptr<slog::Logger> l) mutable {
            auto a = slog::String("a"s, "v1"s);
            auto v = slog::StringValue("v2"s);
            auto b = slog::Any("b"s, New<replace>(replace{v}));
            auto g = slog::Group("G"s, slice<any>::of({a, b}));
            slog::Logger::Info(l, "msg"s, slice<any>::of({g}));
          },
        .checks = slice<::check>::of(
          {::check{.op = "attr"s, .group = slice<std::string>::of({"G"s}), .key = "a"s, .want = "v1"s},
            ::check{.op = "attr"s, .group = slice<std::string>::of({"G"s}), .key = "b"s, .want = "v2"s}})},
      slogtestCase{.name = "resolve-WithAttrs"s,
        .f =
          [=](ptr<slog::Logger> l) mutable {
            auto v = slog::StringValue("replaced"s);
            l = slog::Logger::With(l, slice<any>::of({"k"s, New<replace>(replace{v})}));
            slog::Logger::Info(l, "msg"s, nullptr);
          },
        .checks = slice<::check>::of({::check{.op = "attr"s, .key = "k"s, .want = "replaced"s}})},
      slogtestCase{.name = "resolve-WithAttrs-groups"s,
        .f =
          [=](ptr<slog::Logger> l) mutable {
            auto a = slog::String("a"s, "v1"s);
            auto v = slog::StringValue("v2"s);
            auto b = slog::Any("b"s, New<replace>(replace{v}));
            auto g = slog::Group("G"s, slice<any>::of({a, b}));
            l = slog::Logger::With(l, slice<any>::of({g}));
            slog::Logger::Info(l, "msg"s, nullptr);
          },
        .checks = slice<::check>::of(
          {::check{.op = "attr"s, .group = slice<std::string>::of({"G"s}), .key = "a"s, .want = "v1"s},
            ::check{.op = "attr"s, .group = slice<std::string>::of({"G"s}), .key = "b"s, .want = "v2"s}})},
      slogtestCase{.name = "empty-PC"s,
        .f = [=](ptr<slog::Logger> l) mutable { slog::Logger::Info(l, "message"s, nullptr); },
        .mod = [=](ptr<slog::Record> r) mutable { r->PC = 0; },
        .checks = slice<::check>::of({::check{.op = "missing"s, .key = slog::SourceKey}})}});
}

void slogtest() {
  fmt::Println("-- slogtest"s);
  auto buf = New<bytes::Buffer>();
  for (auto [_eo_range_key, c] : eo::range(slogtestCases())) {
    bytes::Buffer::Reset(buf);
    slog::Handler h = slog::NewJSONHandler(buf, nullptr);
    if (c.mod != nullptr) {
      h = New<slogtestWrapper>(slogtestWrapper{h, c.mod});
    }
    auto l = slog::New(h);
    c.f(l);
    auto m = New<map<std::string, any>>();
    if (auto err = json::Unmarshal(bytes::Buffer::Bytes(buf), m); err != nullptr) {
      fmt::Println(c.name, err);
      continue;
    }
    auto failed = int64_t{0};
    for (auto [_eo_range_key, ck] : eo::range(c.checks)) {
      if (auto s = runCheck(*m, ck); s != ""s) {
        fmt::Println(c.name, s);
        failed++;
      }
    }
    eo::delete_(*m, slog::TimeKey);
    fmt::Println(c.name, failed, *m);
  }
}

func<> concurrentWrites() {
  fmt::Println("-- concurrent writes"s);
  auto count = int64_t{500};
  for (auto [_eo_range_key, json] : eo::range(slice<bool>::of({false, true}))) {
    auto buf = New<bytes::Buffer>();
    slog::Handler h{};
    if (json) {
      h = slog::NewJSONHandler(buf, nullptr);
    } else {
      h = slog::NewTextHandler(buf, nullptr);
    }
    auto _eo_call_0 = slog::Bool("sub1"s, true);
    auto sub1 = h.WithAttrs(slice<slog::Attr>::of({_eo_call_0}));
    auto _eo_call_1 = slog::Bool("sub2"s, true);
    auto sub2 = h.WithAttrs(slice<slog::Attr>::of({_eo_call_1}));
    auto wg = New<sync::WaitGroup>();
    for (auto i = int64_t{0}; i < count; i++) {
      auto sub1Record = New<slog::Record>(slog::NewRecord(time::Time{}, slog::LevelInfo, "hello from sub1"s, 0));
      auto _eo_call_2 = slog::Int("i"s, i);
      slog::Record::AddAttrs(sub1Record, slice<slog::Attr>::of({_eo_call_2}));
      auto sub2Record = New<slog::Record>(slog::NewRecord(time::Time{}, slog::LevelInfo, "hello from sub2"s, 0));
      auto _eo_call_3 = slog::Int("i"s, i);
      slog::Record::AddAttrs(sub2Record, slice<slog::Attr>::of({_eo_call_3}));
      wg->Add(1);
      go([=]() mutable {
        eo_defer_scope;
        try {
          eo_defer([&] { wg->Done(); });
          sub1.Handle(nullptr, *sub1Record);
          sub2.Handle(nullptr, *sub2Record);
          eo_defer_run;
        } catch (...) {
          eo_defer_panic;
        }
      });
    }
    co_await wg->Wait();
    auto s = bytes::Buffer::String(buf);
    auto _eo_call_4 = strings::Count(s, "hello from sub1"s);
    auto _eo_call_5 = strings::Count(s, "hello from sub2"s);
    auto _eo_call_6 = strings::Count(s, "\n"s);
    fmt::Println(json, _eo_call_4, _eo_call_5, _eo_call_6);
  }
}

func<> eo_main() {
  kinds();
  valueEqual();
  valueString();
  anyValue();
  valueAny();
  accessors();
  logValue();
  valueTime();
  emptyGroup();
  attrs();
  levels();
  records();
  handlers();
  textHandler();
  jsonHandler();
  handlerEnabled();
  loggers();
  multiHandlers();
  bridge();
  logPackage();
  slogtest();
  co_await concurrentWrites();
  co_return;
}

func<> eo_init() {
  testTime = time::Date(2000, time::Month{1}, 2, 3, 4, 5, 0, time::UTC);
  builtins = slice<::check>::of({::check{.op = "has"s, .key = slog::TimeKey},
    ::check{.op = "has"s, .key = slog::LevelKey},
    ::check{.op = "attr"s, .key = slog::MessageKey, .want = "msg"s}});
  co_return;
}
