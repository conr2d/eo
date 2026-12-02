// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#pragma once
#include <eo/context.h>
#include <eo/core.h>
#include <eo/io.h>
#include <eo/log.h>
#include <eo/sync.h>
#include <eo/sync/atomic.h>
#include <eo/time.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

// Go's log/slog, ported from Go 1.26's attr.go, handler.go, json_handler.go, level.go, logger.go,
// multi_handler.go, record.go, text_handler.go, value.go, and internal/buffer. slog.cpp holds the code.
//
// A Context parameter is a context::Context*, the type of context::Background(), as a provisional
// form: Eo has no mapping of context.Context yet. A nil context is nullptr.
//
// Value keeps Go's two fields, num and any, with Go's meaning, except that what Go keeps behind an
// unsafe pointer is an Eo value in any: the string of a KindString Value (stringptr), the Attrs of a
// KindGroup Value (groupptr), and the Location or Time of a KindTime Value (timeLocation, timeTime).
// The numeric kinds keep the Kind in any, as Go does, and a Kind given to AnyValue is wrapped in kind.
namespace eo::slog {

struct Attr;
struct Value;
struct LogValuer;
struct Record;
struct Source;
struct Handler;
struct Logger;

// Go's slog.Kind: the kind of a Value.
struct Kind : eo::defined<Kind, int64_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "slog.Kind";

  static auto String(Kind k) -> std::string;

  using _eo_methods = eo::methods<eo::method<&Kind::String, "String">>;
};

inline constexpr Kind KindAny = Kind{0};
inline constexpr Kind KindBool = Kind{1};
inline constexpr Kind KindDuration = Kind{2};
inline constexpr Kind KindFloat64 = Kind{3};
inline constexpr Kind KindInt64 = Kind{4};
inline constexpr Kind KindString = Kind{5};
inline constexpr Kind KindTime = Kind{6};
inline constexpr Kind KindUint64 = Kind{7};
inline constexpr Kind KindGroup = Kind{8};
inline constexpr Kind KindLogValuer = Kind{9};

// Go's slog.Level. It has a method Level, so C++, which cannot declare a member named like its class,
// names it Level_, as runtime.Error is runtime::Error_.
struct Level_ : eo::defined<Level_, int64_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "slog.Level";

  static auto String(Level_ l) -> std::string;
  static auto MarshalJSON(Level_ l) -> std::tuple<slice<uint8_t>, error>;
  static auto UnmarshalJSON(ptr<Level_> l, slice<uint8_t> data) -> error;
  static auto AppendText(Level_ l, slice<uint8_t> b) -> std::tuple<slice<uint8_t>, error>;
  static auto MarshalText(Level_ l) -> std::tuple<slice<uint8_t>, error>;
  static auto UnmarshalText(ptr<Level_> l, slice<uint8_t> data) -> error;
  static auto parse(ptr<Level_> l, std::string s) -> error;
  static auto Level(Level_ l) -> Level_;

  using _eo_methods = eo::methods<eo::method<&Level_::String, "String">,
    eo::method<&Level_::MarshalJSON, "MarshalJSON">,
    eo::method<&Level_::UnmarshalJSON, "UnmarshalJSON">,
    eo::method<&Level_::AppendText, "AppendText">,
    eo::method<&Level_::MarshalText, "MarshalText">,
    eo::method<&Level_::UnmarshalText, "UnmarshalText">,
    eo::method<&Level_::Level, "Level">>;
};

inline constexpr Level_ LevelDebug = Level_{-4};
inline constexpr Level_ LevelInfo = Level_{0};
inline constexpr Level_ LevelWarn = Level_{4};
inline constexpr Level_ LevelError = Level_{8};

// Go's slog.LevelVar: a Level that may change while handlers read it. It holds an atomic, so it
// cannot be copied, as Go's must not be. Like the other structs of the packages that Eo maps, it is
// not an aggregate, and reflect sees no fields in it.
struct LevelVar {
  static constexpr std::string_view _eo_name = "slog.LevelVar";

  LevelVar() = default;

  atomic::Int64 val;

  static auto Level(ptr<LevelVar> v) -> Level_;
  static void Set(ptr<LevelVar> v, Level_ l);
  static auto String(ptr<LevelVar> v) -> std::string;
  static auto AppendText(ptr<LevelVar> v, slice<uint8_t> b) -> std::tuple<slice<uint8_t>, error>;
  static auto MarshalText(ptr<LevelVar> v) -> std::tuple<slice<uint8_t>, error>;
  static auto UnmarshalText(ptr<LevelVar> v, slice<uint8_t> data) -> error;

  using _eo_methods = eo::methods<eo::method<&LevelVar::Level, "Level">,
    eo::method<&LevelVar::Set, "Set">,
    eo::method<&LevelVar::String, "String">,
    eo::method<&LevelVar::AppendText, "AppendText">,
    eo::method<&LevelVar::MarshalText, "MarshalText">,
    eo::method<&LevelVar::UnmarshalText, "UnmarshalText">>;
};

// Go's slog.Leveler.
struct Leveler : eo::interface<Leveler> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "slog.Leveler";

  auto Level() const -> Level_;

  using _eo_methods = eo::methods<eo::method<&Leveler::Level, "Level">>;
};

inline auto Leveler::Level() const -> Level_ {
  return _eo_call<&Leveler::Level>();
}

// Go's slog.Value. Go forbids == on it, and so does C++: it declares no operator==.
struct Value {
  static constexpr std::string_view _eo_name = "slog.Value";

  uint64_t num{};
  eo::any any{};

  static auto Kind(Value v) -> slog::Kind;
  static auto Any(Value v) -> eo::any;
  static auto String(Value v) -> std::string;
  static auto Int64(Value v) -> int64_t;
  static auto Uint64(Value v) -> uint64_t;
  static auto Bool(Value v) -> bool;
  static auto Duration(Value v) -> time::Duration;
  static auto Float64(Value v) -> double;
  static auto Time(Value v) -> time::Time;
  static auto LogValuer(Value v) -> slog::LogValuer;
  static auto Group(Value v) -> slice<Attr>;
  static auto Equal(Value v, Value w) -> bool;
  static auto Resolve(Value v) -> Value;

  static auto str(Value v) -> std::string;
  static auto bool_(Value v) -> bool;
  static auto duration(Value v) -> time::Duration;
  static auto float_(Value v) -> double;
  static auto time(Value v) -> time::Time;
  static auto group(Value v) -> slice<Attr>;
  static auto isEmptyGroup(Value v) -> bool;
  static auto append(Value v, slice<uint8_t> dst) -> slice<uint8_t>;

  using _eo_methods = eo::methods<eo::method<&Value::Kind, "Kind">,
    eo::method<&Value::Any, "Any">,
    eo::method<&Value::String, "String">,
    eo::method<&Value::Int64, "Int64">,
    eo::method<&Value::Uint64, "Uint64">,
    eo::method<&Value::Bool, "Bool">,
    eo::method<&Value::Duration, "Duration">,
    eo::method<&Value::Float64, "Float64">,
    eo::method<&Value::Time, "Time">,
    eo::method<&Value::LogValuer, "LogValuer">,
    eo::method<&Value::Group, "Group">,
    eo::method<&Value::Equal, "Equal">,
    eo::method<&Value::Resolve, "Resolve">>;
};

// Go's slog.LogValuer.
struct LogValuer : eo::interface<LogValuer> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "slog.LogValuer";

  auto LogValue() const -> slog::Value;

  using _eo_methods = eo::methods<eo::method<&LogValuer::LogValue, "LogValue">>;
};

inline auto LogValuer::LogValue() const -> slog::Value {
  return _eo_call<&LogValuer::LogValue>();
}

// Go's slog.Attr: a key and a Value. Like Value, it has no ==.
struct Attr {
  static constexpr std::string_view _eo_name = "slog.Attr";

  std::string Key{};
  slog::Value Value{};

  static auto Equal(Attr a, Attr b) -> bool;
  static auto String(Attr a) -> std::string;
  static auto isEmpty(Attr a) -> bool;

  using _eo_methods = eo::methods<eo::method<&Attr::Equal, "Equal">, eo::method<&Attr::String, "String">>;
};

// The representations that Go keeps behind unsafe pointers in Value.any (see above).
namespace detail {

  struct stringptr {
    static constexpr std::string_view _eo_name = "slog.stringptr";

    std::string s{};

    auto operator==(const stringptr&) const -> bool = default;
  };

  struct groupptr {
    static constexpr std::string_view _eo_name = "slog.groupptr";

    slice<Attr> as{};

    auto operator==(const groupptr&) const -> bool = delete;
  };

  struct timeLocation {
    static constexpr std::string_view _eo_name = "slog.timeLocation";

    ptr<time::Location> loc{};

    auto operator==(const timeLocation&) const -> bool = default;
  };

  struct timeTime {
    static constexpr std::string_view _eo_name = "slog.timeTime";

    time::Time t{};

    auto operator==(const timeTime&) const -> bool = default;
  };

  // Go's kind, a Kind given to AnyValue, which is a value of KindAny.
  struct kind : eo::defined<kind, int64_t> {
    using defined::defined;
    static constexpr std::string_view _eo_name = "slog.kind";
  };

} // namespace detail

auto StringValue(std::string value) -> Value;
auto IntValue(int64_t v) -> Value;
auto Int64Value(int64_t v) -> Value;
auto Uint64Value(uint64_t v) -> Value;
auto Float64Value(double v) -> Value;
auto BoolValue(bool v) -> Value;
auto TimeValue(time::Time v) -> Value;
auto DurationValue(time::Duration v) -> Value;
auto GroupValue(slice<Attr> as) -> Value;
auto AnyValue(eo::any v) -> Value;

auto String(std::string key, std::string value) -> Attr;
auto Int64(std::string key, int64_t value) -> Attr;
auto Int(std::string key, int64_t value) -> Attr;
auto Uint64(std::string key, uint64_t v) -> Attr;
auto Float64(std::string key, double v) -> Attr;
auto Bool(std::string key, bool v) -> Attr;
auto Time(std::string key, time::Time v) -> Attr;
auto Duration(std::string key, time::Duration v) -> Attr;
auto Group(std::string key, slice<eo::any> args) -> Attr;
auto GroupAttrs(std::string key, slice<Attr> attrs) -> Attr;
auto Any(std::string key, eo::any value) -> Attr;

// The size of Record's inline array of Attrs.
inline constexpr int64_t nAttrsInline = 5;

// Go's slog.Source.
struct Source {
  static constexpr std::string_view _eo_name = "slog.Source";

  std::string Function{};
  std::string File{};
  int64_t Line{};

  static constexpr eo::field _eo_fields[] = {
    {.tag = "json:\"function\""}, {.tag = "json:\"file\""}, {.tag = "json:\"line\""}};

  auto operator==(const Source&) const -> bool = default;

  static auto group(ptr<Source> s) -> slog::Value;
  static auto isEmpty(ptr<Source> s) -> bool;
};

// Go's slog.Record. Copies of a Record share the array of its Attrs past the first five, as in Go.
struct Record {
  static constexpr std::string_view _eo_name = "slog.Record";

  time::Time Time{};
  std::string Message{};
  Level_ Level{};
  uintptr_t PC{};
  std::array<Attr, nAttrsInline> front{};
  int64_t nFront{};
  slice<Attr> back{};

  static auto Clone(Record r) -> Record;
  static auto NumAttrs(Record r) -> int64_t;
  static void Attrs(Record r, fn<bool(Attr)> f);
  static void AddAttrs(ptr<Record> r, slice<Attr> attrs);
  static void Add(ptr<Record> r, slice<eo::any> args);
  static auto Source(Record r) -> ptr<slog::Source>;

  using _eo_methods = eo::methods<eo::method<&Record::Clone, "Clone">,
    eo::method<&Record::NumAttrs, "NumAttrs">,
    eo::method<&Record::Attrs, "Attrs">,
    eo::method<&Record::AddAttrs, "AddAttrs">,
    eo::method<&Record::Add, "Add">,
    eo::method<&Record::Source, "Source">>;
};

auto NewRecord(time::Time t, Level_ level, std::string msg, uintptr_t pc) -> Record;

// Go's slog.Handler.
struct Handler : eo::interface<Handler> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "slog.Handler";

  auto Enabled(context::Context* _eo_arg_0, Level_ _eo_arg_1) const -> bool;
  auto Handle(context::Context* _eo_arg_0, Record _eo_arg_1) const -> error;
  auto WithAttrs(slice<Attr> attrs) const -> Handler;
  auto WithGroup(std::string name) const -> Handler;

  using _eo_methods = eo::methods<eo::method<&Handler::Enabled, "Enabled">,
    eo::method<&Handler::Handle, "Handle">,
    eo::method<&Handler::WithAttrs, "WithAttrs">,
    eo::method<&Handler::WithGroup, "WithGroup">>;
};

inline auto Handler::Enabled(context::Context* _eo_arg_0, Level_ _eo_arg_1) const -> bool {
  return _eo_call<&Handler::Enabled>(_eo_arg_0, _eo_arg_1);
}

inline auto Handler::Handle(context::Context* _eo_arg_0, Record _eo_arg_1) const -> error {
  return _eo_call<&Handler::Handle>(_eo_arg_0, std::move(_eo_arg_1));
}

inline auto Handler::WithAttrs(slice<Attr> attrs) const -> Handler {
  return _eo_call<&Handler::WithAttrs>(std::move(attrs));
}

inline auto Handler::WithGroup(std::string name) const -> Handler {
  return _eo_call<&Handler::WithGroup>(std::move(name));
}

// Go's slog.HandlerOptions. It holds a function, so it has no ==, as in Go.
struct HandlerOptions {
  static constexpr std::string_view _eo_name = "slog.HandlerOptions";

  bool AddSource{};
  Leveler Level{};
  fn<Attr(slice<std::string>, Attr)> ReplaceAttr{};
};

// Keys for "built-in" attributes.
inline const std::string TimeKey = "time";
inline const std::string LevelKey = "level";
inline const std::string MessageKey = "msg";
inline const std::string SourceKey = "source";

// Go's log/slog/internal/buffer.
namespace internal::buffer {

  // Go's buffer.Buffer, a byte buffer that a pool keeps.
  struct Buffer : eo::defined<Buffer, slice<uint8_t>> {
    using defined::defined;
    static constexpr std::string_view _eo_name = "buffer.Buffer";

    static void Free(ptr<Buffer> b);
    static void Reset(ptr<Buffer> b);
    static auto Write(ptr<Buffer> b, slice<uint8_t> p) -> std::tuple<int64_t, error>;
    static auto WriteString(ptr<Buffer> b, std::string s) -> std::tuple<int64_t, error>;
    static auto WriteByte(ptr<Buffer> b, uint8_t c) -> error;
    static auto String(ptr<Buffer> b) -> std::string;
    static auto Len(ptr<Buffer> b) -> int64_t;
    static void SetLen(ptr<Buffer> b, int64_t n);

    using _eo_methods = eo::methods<eo::method<&Buffer::Free, "Free">,
      eo::method<&Buffer::Reset, "Reset">,
      eo::method<&Buffer::Write, "Write">,
      eo::method<&Buffer::WriteString, "WriteString">,
      eo::method<&Buffer::WriteByte, "WriteByte">,
      eo::method<&Buffer::String, "String">,
      eo::method<&Buffer::Len, "Len">,
      eo::method<&Buffer::SetLen, "SetLen">>;
  };

  auto New() -> ptr<Buffer>;

} // namespace internal::buffer

struct handleState;

// Go's commonHandler, the state that TextHandler and JSONHandler share. Its mutex is shared by every
// handler derived from one NewTextHandler or NewJSONHandler, and locked with BlockingLock: the
// critical section calls only the writer's Write, which is not a coroutine.
struct commonHandler {
  static constexpr std::string_view _eo_name = "slog.commonHandler";

  bool json{};
  HandlerOptions opts{};
  slice<uint8_t> preformattedAttrs{};
  std::string groupPrefix{};
  slice<std::string> groups{};
  int64_t nOpenGroups{};
  ptr<sync::Mutex> mu{};
  io::Writer w{};

  static auto clone(ptr<commonHandler> h) -> ptr<commonHandler>;
  static auto enabled(ptr<commonHandler> h, Level_ l) -> bool;
  static auto withAttrs(ptr<commonHandler> h, slice<Attr> as) -> ptr<commonHandler>;
  static auto withGroup(ptr<commonHandler> h, std::string name) -> ptr<commonHandler>;
  static auto handle(ptr<commonHandler> h, Record r) -> error;
  static auto attrSep(ptr<commonHandler> h) -> std::string;
  static auto newHandleState(
    ptr<commonHandler> h, ptr<internal::buffer::Buffer> buf, bool freeBuf, std::string sep) -> handleState;
};

// Go's handleState: the state of one call of commonHandler.handle.
struct handleState {
  static constexpr std::string_view _eo_name = "slog.handleState";

  ptr<commonHandler> h{};
  ptr<internal::buffer::Buffer> buf{};
  bool freeBuf{};
  std::string sep{};
  ptr<internal::buffer::Buffer> prefix{};
  ptr<slice<std::string>> groups{};

  static void appendNonBuiltIns(ptr<handleState> s, Record r);
  static void free(ptr<handleState> s);
  static void openGroups(ptr<handleState> s);
  static void openGroup(ptr<handleState> s, std::string name);
  static void closeGroup(ptr<handleState> s, std::string name);
  static auto appendAttrs(ptr<handleState> s, slice<Attr> as) -> bool;
  static auto appendAttr(ptr<handleState> s, Attr a) -> bool;
  static void appendError(ptr<handleState> s, error err);
  static void appendKey(ptr<handleState> s, std::string key);
  static void appendTwoStrings(ptr<handleState> s, std::string x, std::string y);
  static void appendString(ptr<handleState> s, std::string str);
  static void appendValue(ptr<handleState> s, slog::Value v);
  static void appendTime(ptr<handleState> s, time::Time t);
};

// Go's slog.TextHandler.
struct TextHandler {
  static constexpr std::string_view _eo_name = "slog.TextHandler";

  ptr<slog::commonHandler> commonHandler{};

  auto operator==(const TextHandler&) const -> bool = default;

  static auto Enabled(ptr<TextHandler> h, context::Context* _eo_arg_0, Level_ level) -> bool;
  static auto WithAttrs(ptr<TextHandler> h, slice<Attr> attrs) -> slog::Handler;
  static auto WithGroup(ptr<TextHandler> h, std::string name) -> slog::Handler;
  static auto Handle(ptr<TextHandler> h, context::Context* _eo_arg_0, Record r) -> error;

  using _eo_methods = eo::methods<eo::method<&TextHandler::Enabled, "Enabled">,
    eo::method<&TextHandler::WithAttrs, "WithAttrs">,
    eo::method<&TextHandler::WithGroup, "WithGroup">,
    eo::method<&TextHandler::Handle, "Handle">>;
};

auto NewTextHandler(io::Writer w, ptr<HandlerOptions> opts) -> ptr<TextHandler>;

// Go's slog.JSONHandler.
struct JSONHandler {
  static constexpr std::string_view _eo_name = "slog.JSONHandler";

  ptr<slog::commonHandler> commonHandler{};

  auto operator==(const JSONHandler&) const -> bool = default;

  static auto Enabled(ptr<JSONHandler> h, context::Context* _eo_arg_0, Level_ level) -> bool;
  static auto WithAttrs(ptr<JSONHandler> h, slice<Attr> attrs) -> slog::Handler;
  static auto WithGroup(ptr<JSONHandler> h, std::string name) -> slog::Handler;
  static auto Handle(ptr<JSONHandler> h, context::Context* _eo_arg_0, Record r) -> error;

  using _eo_methods = eo::methods<eo::method<&JSONHandler::Enabled, "Enabled">,
    eo::method<&JSONHandler::WithAttrs, "WithAttrs">,
    eo::method<&JSONHandler::WithGroup, "WithGroup">,
    eo::method<&JSONHandler::Handle, "Handle">>;
};

auto NewJSONHandler(io::Writer w, ptr<HandlerOptions> opts) -> ptr<JSONHandler>;

// Go's slog.MultiHandler.
struct MultiHandler {
  static constexpr std::string_view _eo_name = "slog.MultiHandler";

  slice<slog::Handler> multi{};

  static auto Enabled(ptr<MultiHandler> h, context::Context* ctx, Level_ l) -> bool;
  static auto Handle(ptr<MultiHandler> h, context::Context* ctx, Record r) -> error;
  static auto WithAttrs(ptr<MultiHandler> h, slice<Attr> attrs) -> slog::Handler;
  static auto WithGroup(ptr<MultiHandler> h, std::string name) -> slog::Handler;

  using _eo_methods = eo::methods<eo::method<&MultiHandler::Enabled, "Enabled">,
    eo::method<&MultiHandler::Handle, "Handle">,
    eo::method<&MultiHandler::WithAttrs, "WithAttrs">,
    eo::method<&MultiHandler::WithGroup, "WithGroup">>;
};

auto NewMultiHandler(slice<Handler> handlers) -> ptr<MultiHandler>;

// Go's discardHandler, the type of DiscardHandler.
struct discardHandler {
  static constexpr std::string_view _eo_name = "slog.discardHandler";

  auto operator==(const discardHandler&) const -> bool = default;

  static auto Enabled(discardHandler dh, context::Context* _eo_arg_0, Level_ _eo_arg_1) -> bool;
  static auto Handle(discardHandler dh, context::Context* _eo_arg_0, Record _eo_arg_1) -> error;
  static auto WithAttrs(discardHandler dh, slice<Attr> attrs) -> slog::Handler;
  static auto WithGroup(discardHandler dh, std::string name) -> slog::Handler;

  using _eo_methods = eo::methods<eo::method<&discardHandler::Enabled, "Enabled">,
    eo::method<&discardHandler::Handle, "Handle">,
    eo::method<&discardHandler::WithAttrs, "WithAttrs">,
    eo::method<&discardHandler::WithGroup, "WithGroup">>;
};

// Go's slog.DiscardHandler, a variable, as in Go.
inline Handler DiscardHandler = Handler(discardHandler{});

// Go's defaultHandler, the handler of the default Logger until SetDefault, which writes through the
// log package's standard logger.
struct defaultHandler {
  static constexpr std::string_view _eo_name = "slog.defaultHandler";

  ptr<commonHandler> ch{};
  // internal.DefaultOutput, except for testing
  fn<error(uintptr_t, slice<uint8_t>)> output{};

  static auto Enabled(ptr<defaultHandler> _eo_receiver, context::Context* _eo_arg_0, Level_ l) -> bool;
  static auto Handle(ptr<defaultHandler> h, context::Context* ctx, Record r) -> error;
  static auto WithAttrs(ptr<defaultHandler> h, slice<Attr> as) -> slog::Handler;
  static auto WithGroup(ptr<defaultHandler> h, std::string name) -> slog::Handler;

  using _eo_methods = eo::methods<eo::method<&defaultHandler::Enabled, "Enabled">,
    eo::method<&defaultHandler::Handle, "Handle">,
    eo::method<&defaultHandler::WithAttrs, "WithAttrs">,
    eo::method<&defaultHandler::WithGroup, "WithGroup">>;
};

// Go's handlerWriter: an io.Writer that calls a Handler, which links the log package's standard
// logger to the default Logger after SetDefault.
struct handlerWriter {
  static constexpr std::string_view _eo_name = "slog.handlerWriter";

  slog::Handler h{};
  Leveler level{};
  bool capturePC{};

  auto operator==(const handlerWriter&) const -> bool = default;

  static auto Write(ptr<handlerWriter> w, slice<uint8_t> buf) -> std::tuple<int64_t, error>;

  using _eo_methods = eo::methods<eo::method<&handlerWriter::Write, "Write">>;
};

// Go's slog.Logger.
struct Logger {
  static constexpr std::string_view _eo_name = "slog.Logger";

  slog::Handler handler{};

  auto operator==(const Logger&) const -> bool = default;

  static auto clone(ptr<Logger> l) -> ptr<Logger>;
  static auto Handler(ptr<Logger> l) -> slog::Handler;
  static auto With(ptr<Logger> l, slice<eo::any> args) -> ptr<Logger>;
  static auto WithGroup(ptr<Logger> l, std::string name) -> ptr<Logger>;
  static auto Enabled(ptr<Logger> l, context::Context* ctx, Level_ level) -> bool;
  static void Log(ptr<Logger> l, context::Context* ctx, Level_ level, std::string msg, slice<eo::any> args);
  static void LogAttrs(ptr<Logger> l, context::Context* ctx, Level_ level, std::string msg, slice<Attr> attrs);
  static void Debug(ptr<Logger> l, std::string msg, slice<eo::any> args);
  static void DebugContext(ptr<Logger> l, context::Context* ctx, std::string msg, slice<eo::any> args);
  static void Info(ptr<Logger> l, std::string msg, slice<eo::any> args);
  static void InfoContext(ptr<Logger> l, context::Context* ctx, std::string msg, slice<eo::any> args);
  static void Warn(ptr<Logger> l, std::string msg, slice<eo::any> args);
  static void WarnContext(ptr<Logger> l, context::Context* ctx, std::string msg, slice<eo::any> args);
  static void Error(ptr<Logger> l, std::string msg, slice<eo::any> args);
  static void ErrorContext(ptr<Logger> l, context::Context* ctx, std::string msg, slice<eo::any> args);
  static void log(ptr<Logger> l, context::Context* ctx, Level_ level, std::string msg, slice<eo::any> args);
  static void logAttrs(ptr<Logger> l, context::Context* ctx, Level_ level, std::string msg, slice<Attr> attrs);

  using _eo_methods = eo::methods<eo::method<&Logger::Handler, "Handler">,
    eo::method<&Logger::With, "With">,
    eo::method<&Logger::WithGroup, "WithGroup">,
    eo::method<&Logger::Enabled, "Enabled">,
    eo::method<&Logger::Log, "Log">,
    eo::method<&Logger::LogAttrs, "LogAttrs">,
    eo::method<&Logger::Debug, "Debug">,
    eo::method<&Logger::DebugContext, "DebugContext">,
    eo::method<&Logger::Info, "Info">,
    eo::method<&Logger::InfoContext, "InfoContext">,
    eo::method<&Logger::Warn, "Warn">,
    eo::method<&Logger::WarnContext, "WarnContext">,
    eo::method<&Logger::Error, "Error">,
    eo::method<&Logger::ErrorContext, "ErrorContext">>;
};

auto SetLogLoggerLevel(Level_ level) -> Level_;
auto Default() -> ptr<Logger>;
void SetDefault(ptr<Logger> l);
auto New(Handler h) -> ptr<Logger>;
auto With(slice<eo::any> args) -> ptr<Logger>;
auto NewLogLogger(Handler h, Level_ level) -> ptr<log::Logger>;
void Debug(std::string msg, slice<eo::any> args);
void DebugContext(context::Context* ctx, std::string msg, slice<eo::any> args);
void Info(std::string msg, slice<eo::any> args);
void InfoContext(context::Context* ctx, std::string msg, slice<eo::any> args);
void Warn(std::string msg, slice<eo::any> args);
void WarnContext(context::Context* ctx, std::string msg, slice<eo::any> args);
void Error(std::string msg, slice<eo::any> args);
void ErrorContext(context::Context* ctx, std::string msg, slice<eo::any> args);
void Log(context::Context* ctx, Level_ level, std::string msg, slice<eo::any> args);
void LogAttrs(context::Context* ctx, Level_ level, std::string msg, slice<Attr> attrs);

// Go's log/slog/internal.IgnorePC, which only Go's benchmarks set.
namespace internal {

  inline bool IgnorePC = false;

} // namespace internal

} // namespace eo::slog
