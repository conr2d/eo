// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
// Go's log/slog, ported from Go 1.26's attr.go, handler.go, json_handler.go, level.go, logger.go,
// multi_handler.go, record.go, text_handler.go, value.go, and internal/buffer/buffer.go. Go's int is
// int64_t, and each function keeps Go's name and order of operations, so that each output byte is
// Go's. Go's deferred calls are scope guards, and its recovers are catch handlers.
#include <eo/bytes.h>
#include <eo/encoding.h>
#include <eo/encoding/json.h>
#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/log/slog.h>
#include <eo/reflect.h>
#include <eo/runtime/callers.h>
#include <eo/slices.h>
#include <eo/strconv.h>
#include <eo/strings.h>
#include <eo/unicode.h>
#include <eo/unicode/utf8.h>
#include <eo/utf8.h>

#include <array>
#include <bit>
#include <exception>
#include <string_view>
#include <utility>

namespace eo::slog {

using namespace std::string_literals;

namespace {

  // Runs f when the scope ends, also by a panic, as a Go deferred call does.
  template<typename F>
  struct scope_exit {
    F f;

    ~scope_exit() {
      f();
    }
  };

  template<typename F>
  scope_exit(F) -> scope_exit<F>;

  using internal::buffer::Buffer;

  // value.go

  constexpr auto kindStrings = std::array<std::string_view, 10>{
    "Any", "Bool", "Duration", "Float64", "Int64", "String", "Time", "Uint64", "Group", "LogValuer"};

  // The Kind of a numeric Value in its any. Go converts the Kind constant to an interface without
  // allocating, and these are made once and shared.
  auto kindAny(Kind k) -> const eo::any& {
    static const auto& anys = *new std::array<eo::any, 10>{eo::any{KindAny},
      eo::any{KindBool},
      eo::any{KindDuration},
      eo::any{KindFloat64},
      eo::any{KindInt64},
      eo::any{KindString},
      eo::any{KindTime},
      eo::any{KindUint64},
      eo::any{KindGroup},
      eo::any{KindLogValuer}};
    return anys[static_cast<std::size_t>(int64_t(k))];
  }

  auto countEmptyGroups(slice<Attr> as) -> int64_t {
    auto n = int64_t{0};
    for (const auto& a : as) {
      if (Value::isEmptyGroup(a.Value)) {
        n++;
      }
    }
    return n;
  }

  constexpr int64_t maxLogValues = 100;

  auto stack(int64_t skip, int64_t nFrames) -> std::string {
    auto pcs = eo::make_slice<uintptr_t>(nFrames + 1);
    auto n = runtime::Callers(skip + 1, pcs);
    if (n == 0) {
      return "(no stack)";
    }
    auto frames = runtime::CallersFrames(eo::subslice(pcs, 0, n));
    auto b = std::string{};
    auto i = int64_t{0};
    for (;;) {
      auto [frame, more] = runtime::Frames::Next(frames);
      b += fmt::Sprintf("called from %s (%s:%d)\n"s, frame.Function, frame.File, frame.Line);
      if (!more) {
        break;
      }
      i++;
      if (i >= nFrames) {
        b += fmt::Sprintf("(rest of stack elided)\n"s);
        break;
      }
    }
    return b;
  }

  // record.go

  const std::string badKey = "!BADKEY";

  // countAttrs returns the number of Attrs that would be created from args.
  auto countAttrs(slice<eo::any> args) -> int64_t {
    auto n = int64_t{0};
    for (auto i = int64_t{0}; i < eo::len(args); i++) {
      n++;
      if (eo::holds<std::string>(eo::at(args, i))) {
        i++;
      }
    }
    return n;
  }

  // argsToAttr turns a prefix of the nonempty args slice into an Attr and returns the unconsumed
  // portion of the slice. If args[0] is an Attr, it returns it. If args[0] is a string, it treats
  // the first two elements as a key-value pair. Otherwise, it treats args[0] as a value with a
  // missing key.
  auto argsToAttr(slice<eo::any> args) -> std::tuple<Attr, slice<eo::any>> {
    auto x = eo::at(args, 0);
    if (eo::holds<std::string>(x)) {
      auto key = eo::type_assert<std::string>(x);
      if (eo::len(args) == 1) {
        return {String(badKey, key), nullptr};
      }
      return {Any(key, eo::at(args, 1)), eo::subslice(args, 2)};
    }
    if (eo::holds<Attr>(x)) {
      return {eo::type_assert<Attr>(x), eo::subslice(args, 1)};
    }
    return {Any(badKey, x), eo::subslice(args, 1)};
  }

  // attr.go

  auto argsToAttrSlice(slice<eo::any> args) -> slice<Attr> {
    Attr attr{};
    slice<Attr> attrs{};
    while (eo::len(args) > 0) {
      std::tie(attr, args) = argsToAttr(args);
      attrs = eo::append(attrs, {attr});
    }
    return attrs;
  }

  // logger.go

  auto logLoggerLevel() -> LevelVar& {
    // Never destroyed, so a goroutine that logs while the program exits can still read it.
    static auto& v = *new LevelVar{};
    return v;
  }

  auto newDefaultHandler(fn<error(uintptr_t, slice<uint8_t>)> output) -> ptr<defaultHandler> {
    return eo::New<defaultHandler>(defaultHandler{
      .ch = eo::New<commonHandler>(commonHandler{.json = false}),
      .output = std::move(output),
    });
  }

  auto defaultLogger() -> atomic::Pointer<Logger>& {
    // Go stores the default Logger in the package's init function. It is stored on first use here,
    // after the log package's standard logger exists, and never destroyed.
    static auto& p = *[] {
      auto* p = new atomic::Pointer<Logger>();
      p->Store(New(newDefaultHandler(log::internal::DefaultOutput())));
      return p;
    }();
    return p;
  }

  // handler.go

  // Separator for group names and keys.
  constexpr uint8_t keyComponentSep = '.';

  auto groupPool() -> sync::Pool& {
    static auto& pool = *new sync::Pool{.New = []() -> eo::any {
      auto s = eo::New<slice<std::string>>(eo::make_slice<std::string>(0, 10));
      return s;
    }};
    return pool;
  }

  auto appendRFC3339Millis(slice<uint8_t> b, time::Time t) -> slice<uint8_t> {
    // Format according to time.RFC3339Nano since it is highly optimized,
    // but truncate it to use millisecond resolution.
    // Unfortunately, that format trims trailing 0s, so add 1/10 millisecond
    // to guarantee that there are exactly 4 digits after the period.
    constexpr int64_t prefixLen = 23; // len("2006-01-02T15:04:05.000")
    auto n = eo::len(b);
    t = time::Time::Add(time::Time::Truncate(t, time::Millisecond), time::Duration{100000});
    b = time::Time::AppendFormat(t, b, time::RFC3339Nano);
    b = eo::append_slice(eo::subslice(b, 0, n + prefixLen), eo::subslice(b, n + prefixLen + 1)); // drop the 4th digit
    return b;
  }

  // json_handler.go

  auto appendJSONValue(ptr<handleState> s, Value v) -> error;

  // Adapted from time.Time.MarshalJSON to avoid allocation.
  void appendJSONTime(ptr<handleState> s, time::Time t) {
    if (auto y = time::Time::Year(t); y < 0 || y >= 10000) {
      // RFC 3339 is clear that years are 4 digits exactly.
      // See golang.org/issue/4556#c15 for more discussion.
      handleState::appendError(s, errors::New("time.Time year outside of range [0,9999]"));
    }
    Buffer::WriteByte(s->buf, '"');
    *s->buf = time::Time::AppendFormat(t, *s->buf, time::RFC3339Nano);
    Buffer::WriteByte(s->buf, '"');
  }

  struct jsonEncoder {
    static constexpr std::string_view _eo_name = "slog.jsonEncoder";

    ptr<bytes::Buffer> buf{};
    // Use a json.Encoder to avoid escaping HTML.
    ptr<json::Encoder> json{};

    auto operator==(const jsonEncoder&) const -> bool = default;
  };

  auto jsonEncoderPool() -> sync::Pool& {
    static auto& pool = *new sync::Pool{.New = []() -> eo::any {
      auto enc = eo::New<jsonEncoder>(jsonEncoder{.buf = eo::New<bytes::Buffer>()});
      enc->json = json::NewEncoder(enc->buf);
      json::Encoder::SetEscapeHTML(enc->json, false);
      return enc;
    }};
    return pool;
  }

  auto appendJSONMarshal(ptr<Buffer> buf, eo::any v) -> error {
    auto j = eo::type_assert<ptr<jsonEncoder>>(jsonEncoderPool().Get());
    auto put = scope_exit{[&] {
      // To reduce peak allocation, return only smaller buffers to the pool.
      constexpr int64_t maxBufferSize = 16 << 10;
      if (bytes::Buffer::Cap(j->buf) > maxBufferSize) {
        return;
      }
      bytes::Buffer::Reset(j->buf);
      jsonEncoderPool().Put(j);
    }};

    if (auto err = json::Encoder::Encode(j->json, v); err != nullptr) {
      return err;
    }

    auto bs = bytes::Buffer::Bytes(j->buf);
    Buffer::Write(buf, eo::subslice(bs, 0, eo::len(bs) - 1)); // remove final newline
    return nullptr;
  }

  constexpr std::string_view hex = "0123456789abcdef";

  // Copied from encoding/json/tables.go.
  //
  // safeSet holds the value true if the ASCII character with the given array position can be
  // represented inside a JSON string without any further escaping.
  //
  // All values are true except for the ASCII control characters (0-31), the double quote ("), and
  // the backslash character ("\").
  constexpr auto safeSet = [] {
    auto set = std::array<bool, 128>{};
    for (auto c = 0x20; c < 0x80; c++) {
      set[static_cast<std::size_t>(c)] = c != '"' && c != '\\';
    }
    return set;
  }();

  // appendEscapedJSONString escapes s for JSON and appends it to buf. It does not surround the
  // string in quotation marks.
  //
  // Modified from encoding/json/encode.go:encodeState.string, with escapeHTML set to false.
  auto appendEscapedJSONString(slice<uint8_t> buf, const std::string& s) -> slice<uint8_t> {
    auto char_ = [&](uint8_t b) { buf = eo::append(buf, {b}); };
    auto str = [&](std::string_view s) { buf = eo::append_slice(buf, std::string{s}); };
    auto sv = std::string_view{s};

    auto start = int64_t{0};
    for (auto i = int64_t{0}; i < eo::len(s);) {
      if (auto b = eo::at(s, i); b < utf8::RuneSelf) {
        if (safeSet[b]) {
          i++;
          continue;
        }
        if (start < i) {
          str(sv.substr(static_cast<std::size_t>(start), static_cast<std::size_t>(i - start)));
        }
        char_('\\');
        switch (b) {
        case '\\':
        case '"':
          char_(b);
          break;
        case '\n':
          char_('n');
          break;
        case '\r':
          char_('r');
          break;
        case '\t':
          char_('t');
          break;
        default:
          // This encodes bytes < 0x20 except for \t, \n and \r.
          str("u00");
          char_(uint8_t(hex[b >> 4]));
          char_(uint8_t(hex[b & 0xF]));
        }
        i++;
        start = i;
        continue;
      }
      auto [c, size] = eo::detail::decode_rune(sv, static_cast<std::size_t>(i));
      if (c == char32_t(utf8::RuneError) && size == 1) {
        if (start < i) {
          str(sv.substr(static_cast<std::size_t>(start), static_cast<std::size_t>(i - start)));
        }
        str("\\ufffd");
        i += int64_t(size);
        start = i;
        continue;
      }
      // U+2028 is LINE SEPARATOR.
      // U+2029 is PARAGRAPH SEPARATOR.
      // They are both technically valid characters in JSON strings,
      // but don't work in JSONP, which has to be evaluated as JavaScript,
      // and can lead to security holes there. It is valid JSON to
      // escape them, so we do so unconditionally.
      // See http://timelessrepo.com/json-isnt-a-javascript-subset for discussion.
      if (c == 0x2028 || c == 0x2029) {
        if (start < i) {
          str(sv.substr(static_cast<std::size_t>(start), static_cast<std::size_t>(i - start)));
        }
        str("\\u202");
        char_(uint8_t(hex[c & 0xF]));
        i += int64_t(size);
        start = i;
        continue;
      }
      i += int64_t(size);
    }
    if (start < eo::len(s)) {
      str(sv.substr(static_cast<std::size_t>(start)));
    }
    return buf;
  }

  auto appendJSONValue(ptr<handleState> s, Value v) -> error {
    auto k = Value::Kind(v);
    if (k == KindString) {
      handleState::appendString(s, Value::str(v));
    } else if (k == KindInt64) {
      *s->buf = strconv::AppendInt(*s->buf, Value::Int64(v), 10);
    } else if (k == KindUint64) {
      *s->buf = strconv::AppendUint(*s->buf, Value::Uint64(v), 10);
    } else if (k == KindFloat64) {
      // json.Marshal is funny about floats; it doesn't
      // always match strconv.AppendFloat. So just call it.
      // That's expensive, but floats are rare.
      if (auto err = appendJSONMarshal(s->buf, Value::Float64(v)); err != nullptr) {
        return err;
      }
    } else if (k == KindBool) {
      *s->buf = strconv::AppendBool(*s->buf, Value::Bool(v));
    } else if (k == KindDuration) {
      // Do what json.Marshal does.
      *s->buf = strconv::AppendInt(*s->buf, int64_t(Value::Duration(v)), 10);
    } else if (k == KindTime) {
      handleState::appendTime(s, Value::Time(v));
    } else if (k == KindAny) {
      auto a = Value::Any(v);
      auto jm = eo::holds<json::Marshaler>(a);
      if (auto [err, ok] = eo::type_assert_ok<error>(a); ok && !jm) {
        handleState::appendString(s, err.Error());
      } else {
        return appendJSONMarshal(s->buf, a);
      }
    } else {
      panic(fmt::Sprintf("bad kind: %s"s, k));
    }
    return nullptr;
  }

  // text_handler.go

  // byteSlice returns its argument as a []byte if the argument's underlying type is []byte, along
  // with a second return value of true. Otherwise it returns nil, false.
  auto byteSlice(eo::any a) -> std::tuple<slice<uint8_t>, bool> {
    if (auto [bs, ok] = eo::type_assert_ok<slice<uint8_t>>(a); ok) {
      return {bs, true};
    }
    // Like Printf's %s, we allow both the slice type and the byte element type to be named.
    auto t = reflect::TypeOf(a);
    if (t != nullptr && t.Kind() == reflect::Slice && t.Elem().Kind() == reflect::Uint8) {
      return {reflect::Value::Bytes(reflect::ValueOf(a)), true};
    }
    return {nullptr, false};
  }

  auto needsQuoting(const std::string& s) -> bool {
    if (eo::len(s) == 0) {
      return true;
    }
    for (auto i = int64_t{0}; i < eo::len(s);) {
      auto b = eo::at(s, i);
      if (b < utf8::RuneSelf) {
        // Quote anything except a backslash that would need quoting in a
        // JSON string, as well as space and '='
        if (b != '\\' && (b == ' ' || b == '=' || !safeSet[b])) {
          return true;
        }
        i++;
        continue;
      }
      auto [r, size] = eo::detail::decode_rune(s, static_cast<std::size_t>(i));
      if (int32_t(r) == utf8::RuneError || unicode::IsSpace(int32_t(r)) || !unicode::IsPrint(int32_t(r))) {
        return true;
      }
      i += int64_t(size);
    }
    return false;
  }

  auto appendTextValue(ptr<handleState> s, Value v) -> error {
    auto k = Value::Kind(v);
    if (k == KindString) {
      handleState::appendString(s, Value::str(v));
    } else if (k == KindTime) {
      handleState::appendTime(s, Value::time(v));
    } else if (k == KindAny) {
      if (auto [tm, ok] = eo::type_assert_ok<encoding::TextMarshaler>(v.any); ok) {
        auto [data, err] = tm.MarshalText();
        if (err != nullptr) {
          return err;
        }
        // TODO: avoid the conversion to string.
        handleState::appendString(s, eo::string_from_bytes(data));
        return nullptr;
      }
      if (auto [bs, ok] = byteSlice(v.any); ok) {
        // As of Go 1.19, this only allocates for strings longer than 32 bytes.
        Buffer::WriteString(s->buf, strconv::Quote(eo::string_from_bytes(bs)));
        return nullptr;
      }
      handleState::appendString(s, fmt::Sprintf("%+v"s, Value::Any(v)));
    } else {
      *s->buf = Value::append(v, *s->buf);
    }
    return nullptr;
  }

} // namespace

// value.go

auto Kind::String(Kind k) -> std::string {
  if (k >= Kind{0} && int64_t(k) < int64_t(kindStrings.size())) {
    return std::string{kindStrings[static_cast<std::size_t>(int64_t(k))]};
  }
  return "<unknown slog.Kind>";
}

// Kind returns v's Kind.
auto Value::Kind(Value v) -> slog::Kind {
  const auto& x = v.any;
  if (eo::holds<slog::Kind>(x)) {
    return eo::type_assert<slog::Kind>(x);
  }
  if (eo::holds<detail::stringptr>(x)) {
    return KindString;
  }
  if (eo::holds<detail::timeLocation>(x) || eo::holds<detail::timeTime>(x)) {
    return KindTime;
  }
  if (eo::holds<detail::groupptr>(x)) {
    return KindGroup;
  }
  if (eo::holds<slog::LogValuer>(x)) {
    return KindLogValuer;
  }
  if (eo::holds<detail::kind>(x)) { // a kind is just a wrapper for a Kind
    return KindAny;
  }
  return KindAny;
}

// StringValue returns a new Value for a string.
auto StringValue(std::string value) -> Value {
  auto n = uint64_t(eo::len(value));
  return Value{.num = n, .any = detail::stringptr{std::move(value)}};
}

// IntValue returns a Value for an int.
auto IntValue(int64_t v) -> Value {
  return Int64Value(v);
}

// Int64Value returns a Value for an int64.
auto Int64Value(int64_t v) -> Value {
  return Value{.num = uint64_t(v), .any = kindAny(KindInt64)};
}

// Uint64Value returns a Value for a uint64.
auto Uint64Value(uint64_t v) -> Value {
  return Value{.num = v, .any = kindAny(KindUint64)};
}

// Float64Value returns a Value for a floating-point number.
auto Float64Value(double v) -> Value {
  return Value{.num = std::bit_cast<uint64_t>(v), .any = kindAny(KindFloat64)};
}

// BoolValue returns a Value for a bool.
auto BoolValue(bool v) -> Value {
  auto u = uint64_t{0};
  if (v) {
    u = 1;
  }
  return Value{.num = u, .any = kindAny(KindBool)};
}

// TimeValue returns a Value for a time.Time. It discards the monotonic portion.
auto TimeValue(time::Time v) -> Value {
  if (time::Time::IsZero(v)) {
    // UnixNano on the zero time is undefined, so represent the zero time
    // with a nil *time.Location instead. time.Time.Location method never
    // returns nil, so a Value with any == timeLocation(nil) cannot be
    // mistaken for any other Value, time.Time or otherwise.
    return Value{.any = detail::timeLocation{nullptr}};
  }
  auto nsec = time::Time::UnixNano(v);
  auto t = time::Unix(0, nsec);
  if (time::Time::Equal(v, t)) {
    // UnixNano correctly represents the time, so use a zero-alloc representation.
    return Value{.num = uint64_t(nsec), .any = detail::timeLocation{time::Time::Location(v)}};
  }
  // Fall back to the general form.
  // Strip the monotonic portion to match the other representation.
  return Value{.any = detail::timeTime{time::Time::Round(v, time::Duration{0})}};
}

// DurationValue returns a Value for a time.Duration.
auto DurationValue(time::Duration v) -> Value {
  return Value{.num = uint64_t(time::Duration::Nanoseconds(v)), .any = kindAny(KindDuration)};
}

// GroupValue returns a new Value for a list of Attrs. The caller must not subsequently mutate the
// argument slice.
auto GroupValue(slice<Attr> as) -> Value {
  // Remove empty groups.
  // It is simpler overall to do this at construction than
  // to check each Group recursively for emptiness.
  if (auto n = countEmptyGroups(as); n > 0) {
    auto as2 = eo::make_slice<Attr>(0, eo::len(as) - n);
    for (const auto& a : as) {
      if (!Value::isEmptyGroup(a.Value)) {
        as2 = eo::append(as2, {a});
      }
    }
    as = as2;
  }
  // Go keeps a pointer to the first Attr and the length, which unsafe.Slice turns back into a slice
  // whose capacity is its length.
  auto n = eo::len(as);
  return Value{.num = uint64_t(n), .any = detail::groupptr{eo::subslice(as, 0, n, n)}};
}

// AnyValue returns a Value for the supplied value.
auto AnyValue(eo::any v) -> Value {
  if (eo::holds<std::string>(v)) {
    return StringValue(eo::type_assert<std::string>(v));
  }
  if (eo::holds<int64_t>(v)) {
    return Int64Value(eo::type_assert<int64_t>(v));
  }
  if (eo::holds<uint64_t>(v)) {
    return Uint64Value(eo::type_assert<uint64_t>(v));
  }
  if (eo::holds<bool>(v)) {
    return BoolValue(eo::type_assert<bool>(v));
  }
  if (eo::holds<time::Duration>(v)) {
    return DurationValue(eo::type_assert<time::Duration>(v));
  }
  if (eo::holds<time::Time>(v)) {
    return TimeValue(eo::type_assert<time::Time>(v));
  }
  if (eo::holds<uint8_t>(v)) {
    return Uint64Value(uint64_t(eo::type_assert<uint8_t>(v)));
  }
  if (eo::holds<uint16_t>(v)) {
    return Uint64Value(uint64_t(eo::type_assert<uint16_t>(v)));
  }
  if (eo::holds<uint32_t>(v)) {
    return Uint64Value(uint64_t(eo::type_assert<uint32_t>(v)));
  }
  if (eo::holds<int8_t>(v)) {
    return Int64Value(int64_t(eo::type_assert<int8_t>(v)));
  }
  if (eo::holds<int16_t>(v)) {
    return Int64Value(int64_t(eo::type_assert<int16_t>(v)));
  }
  if (eo::holds<int32_t>(v)) {
    return Int64Value(int64_t(eo::type_assert<int32_t>(v)));
  }
  if (eo::holds<double>(v)) {
    return Float64Value(eo::type_assert<double>(v));
  }
  if (eo::holds<float>(v)) {
    return Float64Value(double(eo::type_assert<float>(v)));
  }
  if (eo::holds<slice<Attr>>(v)) {
    return GroupValue(eo::type_assert<slice<Attr>>(v));
  }
  if (eo::holds<slog::Kind>(v)) {
    return Value{.any = detail::kind{int64_t(eo::type_assert<slog::Kind>(v))}};
  }
  if (eo::holds<Value>(v)) {
    return eo::type_assert<Value>(v);
  }
  return Value{.any = std::move(v)};
}

// Any returns v's value as an any.
auto Value::Any(Value v) -> eo::any {
  auto k = Value::Kind(v);
  if (k == KindAny) {
    if (auto [k2, ok] = eo::type_assert_ok<detail::kind>(v.any); ok) {
      return slog::Kind{int64_t(k2)};
    }
    return v.any;
  }
  if (k == KindLogValuer) {
    return v.any;
  }
  if (k == KindGroup) {
    return Value::group(v);
  }
  if (k == KindInt64) {
    return int64_t(v.num);
  }
  if (k == KindUint64) {
    return v.num;
  }
  if (k == KindFloat64) {
    return Value::float_(v);
  }
  if (k == KindString) {
    return Value::str(v);
  }
  if (k == KindBool) {
    return Value::bool_(v);
  }
  if (k == KindDuration) {
    return Value::duration(v);
  }
  if (k == KindTime) {
    return Value::time(v);
  }
  panic(fmt::Sprintf("bad kind: %s"s, Value::Kind(v)));
}

// String returns Value's value as a string, formatted like fmt.Sprint. Unlike the methods Int64,
// Float64, and so on, which panic if v is of the wrong kind, String never panics.
auto Value::String(Value v) -> std::string {
  if (auto [sp, ok] = eo::type_assert_ok<detail::stringptr>(v.any); ok) {
    return sp.s;
  }
  slice<uint8_t> buf{};
  return eo::string_from_bytes(Value::append(v, buf));
}

auto Value::str(Value v) -> std::string {
  return eo::type_assert<detail::stringptr>(v.any).s;
}

// Int64 returns v's value as an int64. It panics if v is not a signed integer.
auto Value::Int64(Value v) -> int64_t {
  if (auto g = Value::Kind(v), w = KindInt64; g != w) {
    panic(fmt::Sprintf("Value kind is %s, not %s"s, g, w));
  }
  return int64_t(v.num);
}

// Uint64 returns v's value as a uint64. It panics if v is not an unsigned integer.
auto Value::Uint64(Value v) -> uint64_t {
  if (auto g = Value::Kind(v), w = KindUint64; g != w) {
    panic(fmt::Sprintf("Value kind is %s, not %s"s, g, w));
  }
  return v.num;
}

// Bool returns v's value as a bool. It panics if v is not a bool.
auto Value::Bool(Value v) -> bool {
  if (auto g = Value::Kind(v), w = KindBool; g != w) {
    panic(fmt::Sprintf("Value kind is %s, not %s"s, g, w));
  }
  return Value::bool_(v);
}

auto Value::bool_(Value v) -> bool {
  return v.num == 1;
}

// Duration returns v's value as a time.Duration. It panics if v is not a time.Duration.
auto Value::Duration(Value v) -> time::Duration {
  if (auto g = Value::Kind(v), w = KindDuration; g != w) {
    panic(fmt::Sprintf("Value kind is %s, not %s"s, g, w));
  }

  return Value::duration(v);
}

auto Value::duration(Value v) -> time::Duration {
  return time::Duration{int64_t(v.num)};
}

// Float64 returns v's value as a float64. It panics if v is not a float64.
auto Value::Float64(Value v) -> double {
  if (auto g = Value::Kind(v), w = KindFloat64; g != w) {
    panic(fmt::Sprintf("Value kind is %s, not %s"s, g, w));
  }

  return Value::float_(v);
}

auto Value::float_(Value v) -> double {
  return std::bit_cast<double>(v.num);
}

// Time returns v's value as a time.Time. It panics if v is not a time.Time.
auto Value::Time(Value v) -> time::Time {
  if (auto g = Value::Kind(v), w = KindTime; g != w) {
    panic(fmt::Sprintf("Value kind is %s, not %s"s, g, w));
  }
  return Value::time(v);
}

// See TimeValue to understand how times are represented.
auto Value::time(Value v) -> time::Time {
  if (auto [a, ok] = eo::type_assert_ok<detail::timeLocation>(v.any); ok) {
    if (a.loc == nullptr) {
      return time::Time{};
    }
    return time::Time::In(time::Unix(0, int64_t(v.num)), a.loc);
  }
  if (auto [a, ok] = eo::type_assert_ok<detail::timeTime>(v.any); ok) {
    return a.t;
  }
  panic(fmt::Sprintf("bad time type %T"s, v.any));
}

// LogValuer returns v's value as a LogValuer. It panics if v is not a LogValuer.
auto Value::LogValuer(Value v) -> slog::LogValuer {
  return eo::type_assert<slog::LogValuer>(v.any);
}

// Group returns v's value as a []Attr. It panics if v's Kind is not KindGroup.
auto Value::Group(Value v) -> slice<Attr> {
  if (auto [sp, ok] = eo::type_assert_ok<detail::groupptr>(v.any); ok) {
    return sp.as;
  }
  panic("Group: bad kind"s);
}

auto Value::group(Value v) -> slice<Attr> {
  return eo::type_assert<detail::groupptr>(v.any).as;
}

// Equal reports whether v and w represent the same Go value.
auto Value::Equal(Value v, Value w) -> bool {
  auto k1 = Value::Kind(v);
  auto k2 = Value::Kind(w);
  if (k1 != k2) {
    return false;
  }
  if (k1 == KindInt64 || k1 == KindUint64 || k1 == KindBool || k1 == KindDuration) {
    return v.num == w.num;
  }
  if (k1 == KindString) {
    return Value::str(v) == Value::str(w);
  }
  if (k1 == KindFloat64) {
    return Value::float_(v) == Value::float_(w);
  }
  if (k1 == KindTime) {
    return time::Time::Equal(Value::time(v), Value::time(w));
  }
  if (k1 == KindAny || k1 == KindLogValuer) {
    return v.any == w.any; // may panic if non-comparable
  }
  if (k1 == KindGroup) {
    return slices::EqualFunc(Value::group(v), Value::group(w), Attr::Equal);
  }
  panic(fmt::Sprintf("bad kind: %s"s, k1));
}

// isEmptyGroup reports whether v is a group that has no attributes.
auto Value::isEmptyGroup(Value v) -> bool {
  if (Value::Kind(v) != KindGroup) {
    return false;
  }
  // We do not need to recursively examine the group's Attrs for emptiness,
  // because GroupValue removed them when the group was constructed, and
  // groups are immutable.
  return eo::len(Value::group(v)) == 0;
}

// append appends a text representation of v to dst. v is formatted as with fmt.Sprint.
auto Value::append(Value v, slice<uint8_t> dst) -> slice<uint8_t> {
  auto k = Value::Kind(v);
  if (k == KindString) {
    return eo::append_slice(dst, Value::str(v));
  }
  if (k == KindInt64) {
    return strconv::AppendInt(dst, int64_t(v.num), 10);
  }
  if (k == KindUint64) {
    return strconv::AppendUint(dst, v.num, 10);
  }
  if (k == KindFloat64) {
    return strconv::AppendFloat(dst, Value::float_(v), 'g', -1, 64);
  }
  if (k == KindBool) {
    return strconv::AppendBool(dst, Value::bool_(v));
  }
  if (k == KindDuration) {
    return eo::append_slice(dst, time::Duration::String(Value::duration(v)));
  }
  if (k == KindTime) {
    return eo::append_slice(dst, time::Time::String(Value::time(v)));
  }
  if (k == KindGroup) {
    return fmt::Append(dst, Value::group(v));
  }
  if (k == KindAny || k == KindLogValuer) {
    return fmt::Append(dst, v.any);
  }
  panic(fmt::Sprintf("bad kind: %s"s, k));
}

// Resolve repeatedly calls LogValue on v while it implements LogValuer, and returns the result. If
// v resolves to a group, the group's attributes' values are not recursively resolved. If the number
// of LogValue calls exceeds a threshold, a Value containing an error is returned. Resolve's return
// value is guaranteed not to be of Kind KindLogValuer.
auto Value::Resolve(Value v) -> Value {
  auto orig = v;
  try {
    for (auto i = int64_t{0}; i < maxLogValues; i++) {
      if (Value::Kind(v) != KindLogValuer) {
        return v;
      }
      v = Value::LogValuer(v).LogValue();
    }
    auto err = fmt::Errorf("LogValue called too many times on Value of type %T"s, Value::Any(orig));
    return AnyValue(err);
  } catch (const eo::detail::goexit_signal&) {
    // Go's recover returns nil during a Goexit, which goes on.
    throw;
  } catch (...) {
    // Go's deferred recover, which catches a panic in LogValue.
    return AnyValue(fmt::Errorf("LogValue panicked\n%s"s, stack(3, 5)));
  }
}

// attr.go

// String returns an Attr for a string value.
auto String(std::string key, std::string value) -> Attr {
  return Attr{std::move(key), StringValue(std::move(value))};
}

// Int64 returns an Attr for an int64.
auto Int64(std::string key, int64_t value) -> Attr {
  return Attr{std::move(key), Int64Value(value)};
}

// Int converts an int to an int64 and returns an Attr with that value.
auto Int(std::string key, int64_t value) -> Attr {
  return Int64(std::move(key), value);
}

// Uint64 returns an Attr for a uint64.
auto Uint64(std::string key, uint64_t v) -> Attr {
  return Attr{std::move(key), Uint64Value(v)};
}

// Float64 returns an Attr for a floating-point number.
auto Float64(std::string key, double v) -> Attr {
  return Attr{std::move(key), Float64Value(v)};
}

// Bool returns an Attr for a bool.
auto Bool(std::string key, bool v) -> Attr {
  return Attr{std::move(key), BoolValue(v)};
}

// Time returns an Attr for a time.Time. It discards the monotonic portion.
auto Time(std::string key, time::Time v) -> Attr {
  return Attr{std::move(key), TimeValue(v)};
}

// Duration returns an Attr for a time.Duration.
auto Duration(std::string key, time::Duration v) -> Attr {
  return Attr{std::move(key), DurationValue(v)};
}

// Group returns an Attr for a Group Value. The first argument is the key; the remaining arguments
// are converted to Attrs as in Logger.Log.
auto Group(std::string key, slice<eo::any> args) -> Attr {
  return Attr{std::move(key), GroupValue(argsToAttrSlice(std::move(args)))};
}

// GroupAttrs returns an Attr for a Group Value consisting of the given Attrs.
auto GroupAttrs(std::string key, slice<Attr> attrs) -> Attr {
  return Attr{std::move(key), GroupValue(std::move(attrs))};
}

// Any returns an Attr for the supplied value. See AnyValue for how values are treated.
auto Any(std::string key, eo::any value) -> Attr {
  return Attr{std::move(key), AnyValue(std::move(value))};
}

// Equal reports whether a and b have equal keys and values.
auto Attr::Equal(Attr a, Attr b) -> bool {
  return a.Key == b.Key && Value::Equal(a.Value, b.Value);
}

auto Attr::String(Attr a) -> std::string {
  return a.Key + "=" + Value::String(a.Value);
}

// isEmpty reports whether a has an empty key and a nil value. That can be written as Attr{} or
// Any("", nil).
auto Attr::isEmpty(Attr a) -> bool {
  return a.Key == "" && a.Value.num == 0 && a.Value.any == nullptr;
}

// level.go

// String returns a name for the level. If the level has a name, then that name in uppercase is
// returned. If the level is between named values, then an integer is appended to the uppercased
// name.
auto Level_::String(Level_ l) -> std::string {
  auto str = [](std::string base, Level_ val) -> std::string {
    if (val == Level_{0}) {
      return base;
    }
    auto sval = strconv::Itoa(int64_t(val));
    if (val > Level_{0}) {
      sval = "+" + sval;
    }
    return base + sval;
  };

  if (l < LevelInfo) {
    return str("DEBUG", l - LevelDebug);
  }
  if (l < LevelWarn) {
    return str("INFO", l - LevelInfo);
  }
  if (l < LevelError) {
    return str("WARN", l - LevelWarn);
  }
  return str("ERROR", l - LevelError);
}

// MarshalJSON implements encoding/json.Marshaler by quoting the output of Level.String.
auto Level_::MarshalJSON(Level_ l) -> std::tuple<slice<uint8_t>, error> {
  // AppendQuote is sufficient for JSON-encoding all Level strings.
  // They don't contain any runes that would produce invalid JSON
  // when escaped.
  return {strconv::AppendQuote(nullptr, Level_::String(l)), nullptr};
}

// UnmarshalJSON implements encoding/json.Unmarshaler. It accepts any string produced by
// Level.MarshalJSON, ignoring case. It also accepts numeric offsets that would result in a different
// string on output. For example, "Error-8" would marshal as "INFO".
auto Level_::UnmarshalJSON(ptr<Level_> l, slice<uint8_t> data) -> error {
  auto [s, err] = strconv::Unquote(eo::string_from_bytes(data));
  if (err != nullptr) {
    return err;
  }
  return Level_::parse(l, s);
}

// AppendText implements encoding.TextAppender by calling Level.String.
auto Level_::AppendText(Level_ l, slice<uint8_t> b) -> std::tuple<slice<uint8_t>, error> {
  return {eo::append_slice(b, Level_::String(l)), nullptr};
}

// MarshalText implements encoding.TextMarshaler by calling Level.AppendText.
auto Level_::MarshalText(Level_ l) -> std::tuple<slice<uint8_t>, error> {
  return Level_::AppendText(l, nullptr);
}

// UnmarshalText implements encoding.TextUnmarshaler. It accepts any string produced by
// Level.MarshalText, ignoring case. It also accepts numeric offsets that would result in a different
// string on output. For example, "Error-8" would marshal as "INFO".
auto Level_::UnmarshalText(ptr<Level_> l, slice<uint8_t> data) -> error {
  return Level_::parse(l, eo::string_from_bytes(data));
}

auto Level_::parse(ptr<Level_> l, std::string s) -> error {
  error err{};
  // Go's deferred wrapping of a non-nil result.
  auto wrap = [&]() -> error {
    if (err != nullptr) {
      err = fmt::Errorf("slog: level string %q: %w"s, s, err);
    }
    return err;
  };

  auto name = s;
  auto offset = int64_t{0};
  if (auto i = strings::IndexAny(s, "+-"); i >= 0) {
    name = eo::substr(s, 0, i);
    std::tie(offset, err) = strconv::Atoi(eo::substr(s, i));
    if (err != nullptr) {
      return wrap();
    }
  }
  auto upper = strings::ToUpper(name);
  if (upper == "DEBUG") {
    *l = LevelDebug;
  } else if (upper == "INFO") {
    *l = LevelInfo;
  } else if (upper == "WARN") {
    *l = LevelWarn;
  } else if (upper == "ERROR") {
    *l = LevelError;
  } else {
    err = errors::New("unknown name");
    return wrap();
  }
  *l += Level_{offset};
  err = nullptr;
  return wrap();
}

// Level returns the receiver. It implements Leveler.
auto Level_::Level(Level_ l) -> Level_ {
  return l;
}

// Level returns v's level.
auto LevelVar::Level(ptr<LevelVar> v) -> Level_ {
  return Level_{int64_t(v->val.Load())};
}

// Set sets v's level to l.
void LevelVar::Set(ptr<LevelVar> v, Level_ l) {
  v->val.Store(int64_t(l));
}

auto LevelVar::String(ptr<LevelVar> v) -> std::string {
  return fmt::Sprintf("LevelVar(%s)"s, LevelVar::Level(v));
}

// AppendText implements encoding.TextAppender by calling Level.AppendText.
auto LevelVar::AppendText(ptr<LevelVar> v, slice<uint8_t> b) -> std::tuple<slice<uint8_t>, error> {
  return Level_::AppendText(LevelVar::Level(v), b);
}

// MarshalText implements encoding.TextMarshaler by calling LevelVar.AppendText.
auto LevelVar::MarshalText(ptr<LevelVar> v) -> std::tuple<slice<uint8_t>, error> {
  return LevelVar::AppendText(v, nullptr);
}

// UnmarshalText implements encoding.TextUnmarshaler by calling Level.UnmarshalText.
auto LevelVar::UnmarshalText(ptr<LevelVar> v, slice<uint8_t> data) -> error {
  Level_ l{};
  if (auto err = Level_::UnmarshalText(ref(l), data); err != nullptr) {
    return err;
  }
  LevelVar::Set(v, l);
  return nullptr;
}

// record.go

// NewRecord creates a Record from the given arguments. Use Record.AddAttrs to add attributes to the
// Record.
auto NewRecord(time::Time t, Level_ level, std::string msg, uintptr_t pc) -> Record {
  return Record{
    .Time = t,
    .Message = std::move(msg),
    .Level = level,
    .PC = pc,
  };
}

// Clone returns a copy of the record with no shared state. The original record and the clone can
// both be modified without interfering with each other.
auto Record::Clone(Record r) -> Record {
  r.back = slices::Clip(r.back); // prevent append from mutating shared array
  return r;
}

// NumAttrs returns the number of attributes in the Record.
auto Record::NumAttrs(Record r) -> int64_t {
  return r.nFront + eo::len(r.back);
}

// Attrs calls f on each Attr in the Record. Iteration stops if f returns false.
void Record::Attrs(Record r, fn<bool(Attr)> f) {
  for (auto i = int64_t{0}; i < r.nFront; i++) {
    if (!f(eo::at(r.front, i))) {
      return;
    }
  }
  for (auto a : r.back) {
    if (!f(a)) {
      return;
    }
  }
}

// AddAttrs appends the given Attrs to the Record's list of Attrs. It omits empty groups.
void Record::AddAttrs(ptr<Record> r, slice<Attr> attrs) {
  int64_t i{};
  for (i = 0; i < eo::len(attrs) && r->nFront < eo::len(r->front); i++) {
    auto a = eo::at(attrs, i);
    if (Value::isEmptyGroup(a.Value)) {
      continue;
    }
    eo::at(r->front, r->nFront) = a;
    r->nFront++;
  }
  // Check if a copy was modified by slicing past the end
  // and seeing if the Attr there is non-zero.
  if (eo::cap(r->back) > eo::len(r->back)) {
    auto end = eo::at(eo::subslice(r->back, 0, eo::len(r->back) + 1), eo::len(r->back));
    if (!Attr::isEmpty(end)) {
      // Don't panic; copy and muddle through.
      r->back = slices::Clip(r->back);
      r->back = eo::append(r->back,
        {String("!BUG", "AddAttrs unsafely called on copy of Record made without using Record.Clone")});
    }
  }
  auto ne = countEmptyGroups(eo::subslice(attrs, i));
  r->back = slices::Grow(r->back, eo::len(eo::subslice(attrs, i)) - ne);
  for (auto a : eo::subslice(attrs, i)) {
    if (!Value::isEmptyGroup(a.Value)) {
      r->back = eo::append(r->back, {a});
    }
  }
}

// Add converts the args to Attrs as described in Logger.Log, then appends the Attrs to the Record's
// list of Attrs. It omits empty groups.
void Record::Add(ptr<Record> r, slice<eo::any> args) {
  Attr a{};
  while (eo::len(args) > 0) {
    std::tie(a, args) = argsToAttr(args);
    if (Value::isEmptyGroup(a.Value)) {
      continue;
    }
    if (r->nFront < eo::len(r->front)) {
      eo::at(r->front, r->nFront) = a;
      r->nFront++;
    } else {
      if (r->back == nullptr) {
        r->back = eo::make_slice<Attr>(0, countAttrs(args) + 1);
      }
      r->back = eo::append(r->back, {a});
    }
  }
}

// group returns the non-zero fields of s as a slice of attrs. It is similar to a LogValue method,
// but we don't want Source to implement LogValuer because it would be resolved before the
// ReplaceAttr function was called.
auto Source::group(ptr<Source> s) -> slog::Value {
  slice<Attr> as{};
  if (s->Function != "") {
    as = eo::append(as, {String("function", s->Function)});
  }
  if (s->File != "") {
    as = eo::append(as, {String("file", s->File)});
  }
  if (s->Line != 0) {
    as = eo::append(as, {Int("line", s->Line)});
  }
  return GroupValue(as);
}

// isEmpty returns whether the Source struct is nil or only contains zero fields.
auto Source::isEmpty(ptr<Source> s) -> bool {
  return s == nullptr || *s == Source{};
}

// Source returns a new Source for the log event using r's PC. If the PC field is zero, meaning the
// Record was created without the necessary information or the location is unavailable, then nil is
// returned.
auto Record::Source(Record r) -> ptr<slog::Source> {
  if (r.PC == 0) {
    return nullptr;
  }

  auto fs = runtime::CallersFrames(slice<uintptr_t>::of({r.PC}));
  auto f = std::get<0>(runtime::Frames::Next(fs));
  return eo::New<slog::Source>(slog::Source{
    .Function = f.Function,
    .File = f.File,
    .Line = f.Line,
  });
}

// internal/buffer/buffer.go

namespace internal::buffer {

  namespace {

    // Having an initial size gives a dramatic speedup.
    auto bufPool() -> sync::Pool& {
      static auto& pool = *new sync::Pool{.New = []() -> eo::any {
        auto b = eo::New<slice<uint8_t>>(eo::make_slice<uint8_t>(0, 1024));
        return eo::ptr_cast<Buffer>(b);
      }};
      return pool;
    }

  } // namespace

  auto New() -> ptr<Buffer> {
    return eo::type_assert<ptr<Buffer>>(bufPool().Get());
  }

  void Buffer::Free(ptr<Buffer> b) {
    // To reduce peak allocation, return only smaller buffers to the pool.
    constexpr int64_t maxBufferSize = 16 << 10;
    if (eo::cap(*b) <= maxBufferSize) {
      *b = eo::subslice(*b, 0, 0);
      bufPool().Put(b);
    }
  }

  void Buffer::Reset(ptr<Buffer> b) {
    Buffer::SetLen(b, 0);
  }

  auto Buffer::Write(ptr<Buffer> b, slice<uint8_t> p) -> std::tuple<int64_t, error> {
    *b = eo::append_slice(*b, p);
    return {eo::len(p), nullptr};
  }

  auto Buffer::WriteString(ptr<Buffer> b, std::string s) -> std::tuple<int64_t, error> {
    *b = eo::append_slice(*b, s);
    return {eo::len(s), nullptr};
  }

  auto Buffer::WriteByte(ptr<Buffer> b, uint8_t c) -> error {
    *b = eo::append(*b, {c});
    return nullptr;
  }

  auto Buffer::String(ptr<Buffer> b) -> std::string {
    return eo::string_from_bytes(*b);
  }

  auto Buffer::Len(ptr<Buffer> b) -> int64_t {
    return eo::len(*b);
  }

  void Buffer::SetLen(ptr<Buffer> b, int64_t n) {
    *b = eo::subslice(*b, 0, n);
  }

} // namespace internal::buffer

// handler.go

auto defaultHandler::Enabled(ptr<defaultHandler> _eo_receiver, context::Context* _eo_arg_0, Level_ l) -> bool {
  static_cast<void>(_eo_receiver);
  static_cast<void>(_eo_arg_0);
  return l >= LevelVar::Level(ref(logLoggerLevel()));
}

// Collect the level, attributes and message in a string and write it with the default log.Logger.
// Let the log.Logger handle time and file/line.
auto defaultHandler::Handle(ptr<defaultHandler> h, context::Context* ctx, Record r) -> error {
  static_cast<void>(ctx);
  auto buf = internal::buffer::New();
  Buffer::WriteString(buf, Level_::String(r.Level));
  Buffer::WriteByte(buf, ' ');
  Buffer::WriteString(buf, r.Message);
  auto state = commonHandler::newHandleState(h->ch, buf, true, " ");
  auto free = scope_exit{[&] { handleState::free(ref(state)); }};
  handleState::appendNonBuiltIns(ref(state), r);
  return h->output(r.PC, *buf);
}

auto defaultHandler::WithAttrs(ptr<defaultHandler> h, slice<Attr> as) -> slog::Handler {
  return eo::New<defaultHandler>(defaultHandler{commonHandler::withAttrs(h->ch, std::move(as)), h->output});
}

auto defaultHandler::WithGroup(ptr<defaultHandler> h, std::string name) -> slog::Handler {
  return eo::New<defaultHandler>(defaultHandler{commonHandler::withGroup(h->ch, std::move(name)), h->output});
}

auto commonHandler::clone(ptr<commonHandler> h) -> ptr<commonHandler> {
  // We can't use assignment because we can't copy the mutex.
  return eo::New<commonHandler>(commonHandler{
    .json = h->json,
    .opts = h->opts,
    .preformattedAttrs = slices::Clip(h->preformattedAttrs),
    .groupPrefix = h->groupPrefix,
    .groups = slices::Clip(h->groups),
    .nOpenGroups = h->nOpenGroups,
    .mu = h->mu, // mutex shared among all clones of this handler
    .w = h->w,
  });
}

// enabled reports whether l is greater than or equal to the minimum level.
auto commonHandler::enabled(ptr<commonHandler> h, Level_ l) -> bool {
  auto minLevel = LevelInfo;
  if (h->opts.Level != nullptr) {
    minLevel = h->opts.Level.Level();
  }
  return l >= minLevel;
}

auto commonHandler::withAttrs(ptr<commonHandler> h, slice<Attr> as) -> ptr<commonHandler> {
  // We are going to ignore empty groups, so if the entire slice consists of
  // them, there is nothing to do.
  if (countEmptyGroups(as) == eo::len(as)) {
    return h;
  }
  auto h2 = commonHandler::clone(h);
  // Pre-format the attributes as an optimization.
  auto state =
    commonHandler::newHandleState(h2, eo::ptr_cast<Buffer>(ptr<slice<uint8_t>>(h2, &h2->preformattedAttrs)), false, "");
  auto s = ref(state);
  auto free = scope_exit{[&] { handleState::free(s); }};
  Buffer::WriteString(state.prefix, h->groupPrefix);
  if (auto pfa = h2->preformattedAttrs; eo::len(pfa) > 0) {
    state.sep = commonHandler::attrSep(h);
    if (h2->json && eo::at(pfa, eo::len(pfa) - 1) == '{') {
      state.sep = "";
    }
  }
  // Remember the position in the buffer, in case all attrs are empty.
  auto pos = Buffer::Len(state.buf);
  handleState::openGroups(s);
  if (!handleState::appendAttrs(s, as)) {
    Buffer::SetLen(state.buf, pos);
  } else {
    // Remember the new prefix for later keys.
    h2->groupPrefix = Buffer::String(state.prefix);
    // Remember how many opened groups are in preformattedAttrs,
    // so we don't open them again when we handle a Record.
    h2->nOpenGroups = eo::len(h2->groups);
  }
  return h2;
}

auto commonHandler::withGroup(ptr<commonHandler> h, std::string name) -> ptr<commonHandler> {
  auto h2 = commonHandler::clone(h);
  h2->groups = eo::append(h2->groups, {std::move(name)});
  return h2;
}

// handle is the internal implementation of Handler.Handle used by TextHandler and JSONHandler.
auto commonHandler::handle(ptr<commonHandler> h, Record r) -> error {
  auto state = commonHandler::newHandleState(h, internal::buffer::New(), true, "");
  auto s = ref(state);
  auto free = scope_exit{[&] { handleState::free(s); }};
  if (h->json) {
    Buffer::WriteByte(state.buf, '{');
  }
  // Built-in attributes. They are not in a group.
  auto stateGroups = state.groups;
  state.groups = nullptr; // So ReplaceAttrs sees no groups instead of the pre groups.
  auto rep = h->opts.ReplaceAttr;
  // time
  if (!time::Time::IsZero(r.Time)) {
    auto key = TimeKey;
    auto val = time::Time::Round(r.Time, time::Duration{0}); // strip monotonic to match Attr behavior
    if (rep == nullptr) {
      handleState::appendKey(s, key);
      handleState::appendTime(s, val);
    } else {
      handleState::appendAttr(s, Time(key, val));
    }
  }
  // level
  auto key = LevelKey;
  auto val = r.Level;
  if (rep == nullptr) {
    handleState::appendKey(s, key);
    handleState::appendString(s, Level_::String(val));
  } else {
    handleState::appendAttr(s, Any(key, val));
  }
  // source
  if (h->opts.AddSource) {
    auto src = Record::Source(r);
    if (src == nullptr) {
      src = eo::New<slog::Source>();
    }
    handleState::appendAttr(s, Any(SourceKey, src));
  }
  key = MessageKey;
  auto msg = r.Message;
  if (rep == nullptr) {
    handleState::appendKey(s, key);
    handleState::appendString(s, msg);
  } else {
    handleState::appendAttr(s, String(key, msg));
  }
  state.groups = stateGroups; // Restore groups passed to ReplaceAttrs.
  handleState::appendNonBuiltIns(s, r);
  Buffer::WriteByte(state.buf, '\n');

  h->mu->BlockingLock();
  auto unlock = scope_exit{[&] { h->mu->Unlock(); }};
  auto err = std::get<1>(h->w.Write(*state.buf));
  return err;
}

void handleState::appendNonBuiltIns(ptr<handleState> s, Record r) {
  // preformatted Attrs
  if (auto pfa = s->h->preformattedAttrs; eo::len(pfa) > 0) {
    Buffer::WriteString(s->buf, s->sep);
    Buffer::Write(s->buf, pfa);
    s->sep = commonHandler::attrSep(s->h);
    if (s->h->json && eo::at(pfa, eo::len(pfa) - 1) == '{') {
      s->sep = "";
    }
  }
  // Attrs in Record -- unlike the built-in ones, they are in groups started
  // from WithGroup.
  // If the record has no Attrs, don't output any groups.
  auto nOpenGroups = s->h->nOpenGroups;
  if (Record::NumAttrs(r) > 0) {
    Buffer::WriteString(s->prefix, s->h->groupPrefix);
    // The group may turn out to be empty even though it has attrs (for
    // example, ReplaceAttr may delete all the attrs).
    // So remember where we are in the buffer, to restore the position
    // later if necessary.
    auto pos = Buffer::Len(s->buf);
    handleState::openGroups(s);
    nOpenGroups = eo::len(s->h->groups);
    auto empty = true;
    Record::Attrs(r, [&](Attr a) -> bool {
      if (handleState::appendAttr(s, a)) {
        empty = false;
      }
      return true;
    });
    if (empty) {
      Buffer::SetLen(s->buf, pos);
      nOpenGroups = s->h->nOpenGroups;
    }
  }
  if (s->h->json) {
    // Close all open groups.
    for (auto k = int64_t{0}; k < eo::len(eo::subslice(s->h->groups, 0, nOpenGroups)); k++) {
      Buffer::WriteByte(s->buf, '}');
    }
    // Close the top-level object.
    Buffer::WriteByte(s->buf, '}');
  }
}

// attrSep returns the separator between attributes.
auto commonHandler::attrSep(ptr<commonHandler> h) -> std::string {
  if (h->json) {
    return ",";
  }
  return " ";
}

auto commonHandler::newHandleState(
  ptr<commonHandler> h, ptr<Buffer> buf, bool freeBuf, std::string sep) -> handleState {
  auto s = handleState{
    .h = h,
    .buf = std::move(buf),
    .freeBuf = freeBuf,
    .sep = std::move(sep),
    .prefix = internal::buffer::New(),
  };
  if (h->opts.ReplaceAttr != nullptr) {
    s.groups = eo::type_assert<ptr<slice<std::string>>>(groupPool().Get());
    *s.groups = eo::append_slice(*s.groups, eo::subslice(h->groups, 0, h->nOpenGroups));
  }
  return s;
}

void handleState::free(ptr<handleState> s) {
  if (s->freeBuf) {
    Buffer::Free(s->buf);
  }
  if (auto gs = s->groups; gs != nullptr) {
    *gs = eo::subslice(*gs, 0, 0);
    groupPool().Put(gs);
  }
  Buffer::Free(s->prefix);
}

void handleState::openGroups(ptr<handleState> s) {
  for (auto n : eo::subslice(s->h->groups, s->h->nOpenGroups)) {
    handleState::openGroup(s, n);
  }
}

// openGroup starts a new group of attributes with the given name.
void handleState::openGroup(ptr<handleState> s, std::string name) {
  if (s->h->json) {
    handleState::appendKey(s, name);
    Buffer::WriteByte(s->buf, '{');
    s->sep = "";
  } else {
    Buffer::WriteString(s->prefix, name);
    Buffer::WriteByte(s->prefix, keyComponentSep);
  }
  // Collect group names for ReplaceAttr.
  if (s->groups != nullptr) {
    *s->groups = eo::append(*s->groups, {name});
  }
}

// closeGroup ends the group with the given name.
void handleState::closeGroup(ptr<handleState> s, std::string name) {
  if (s->h->json) {
    Buffer::WriteByte(s->buf, '}');
  } else {
    *s->prefix = eo::subslice(*s->prefix, 0, eo::len(*s->prefix) - eo::len(name) - 1 /* for keyComponentSep */);
  }
  s->sep = commonHandler::attrSep(s->h);
  if (s->groups != nullptr) {
    *s->groups = eo::subslice(*s->groups, 0, eo::len(*s->groups) - 1);
  }
}

// appendAttrs appends the slice of Attrs. It reports whether something was appended.
auto handleState::appendAttrs(ptr<handleState> s, slice<Attr> as) -> bool {
  auto nonEmpty = false;
  for (auto a : as) {
    if (handleState::appendAttr(s, a)) {
      nonEmpty = true;
    }
  }
  return nonEmpty;
}

// appendAttr appends the Attr's key and value. It handles replacement and checking for an empty
// key. It reports whether something was appended.
auto handleState::appendAttr(ptr<handleState> s, Attr a) -> bool {
  a.Value = Value::Resolve(a.Value);
  if (auto rep = s->h->opts.ReplaceAttr; rep != nullptr && Value::Kind(a.Value) != KindGroup) {
    slice<std::string> gs{};
    if (s->groups != nullptr) {
      gs = *s->groups;
    }
    // a.Value is resolved before calling ReplaceAttr, so the user doesn't have to.
    a = rep(gs, a);
    // The ReplaceAttr function may return an unresolved Attr.
    a.Value = Value::Resolve(a.Value);
  }
  // Elide empty Attrs.
  if (Attr::isEmpty(a)) {
    return false;
  }
  // Special case: Source.
  if (auto v = a.Value; Value::Kind(v) == KindAny) {
    if (auto [src, ok] = eo::type_assert_ok<ptr<slog::Source>>(Value::Any(v)); ok) {
      if (slog::Source::isEmpty(src)) {
        return false;
      }
      if (s->h->json) {
        a.Value = slog::Source::group(src);
      } else {
        a.Value = StringValue(fmt::Sprintf("%s:%d"s, src->File, src->Line));
      }
    }
  }
  if (Value::Kind(a.Value) == KindGroup) {
    auto attrs = Value::Group(a.Value);
    // Output only non-empty groups.
    if (eo::len(attrs) > 0) {
      // The group may turn out to be empty even though it has attrs (for
      // example, ReplaceAttr may delete all the attrs).
      // So remember where we are in the buffer, to restore the position
      // later if necessary.
      auto pos = Buffer::Len(s->buf);
      // Inline a group with an empty key.
      if (a.Key != "") {
        handleState::openGroup(s, a.Key);
      }
      if (!handleState::appendAttrs(s, attrs)) {
        Buffer::SetLen(s->buf, pos);
        return false;
      }
      if (a.Key != "") {
        handleState::closeGroup(s, a.Key);
      }
    }
  } else {
    handleState::appendKey(s, a.Key);
    handleState::appendValue(s, a.Value);
  }
  return true;
}

void handleState::appendError(ptr<handleState> s, error err) {
  handleState::appendString(s, fmt::Sprintf("!ERROR:%v"s, err));
}

void handleState::appendKey(ptr<handleState> s, std::string key) {
  Buffer::WriteString(s->buf, s->sep);
  if (s->prefix != nullptr && eo::len(*s->prefix) > 0) {
    handleState::appendTwoStrings(s, eo::string_from_bytes(*s->prefix), key);
  } else {
    handleState::appendString(s, key);
  }
  if (s->h->json) {
    Buffer::WriteByte(s->buf, ':');
  } else {
    Buffer::WriteByte(s->buf, '=');
  }
  s->sep = commonHandler::attrSep(s->h);
}

// appendTwoStrings implements appendString(prefix + key), but faster.
void handleState::appendTwoStrings(ptr<handleState> s, std::string x, std::string y) {
  auto buf = *s->buf;
  if (s->h->json) {
    Buffer::WriteByte(ref(buf), '"');
    buf = appendEscapedJSONString(buf, x);
    buf = appendEscapedJSONString(buf, y);
    Buffer::WriteByte(ref(buf), '"');
  } else if (!needsQuoting(x) && !needsQuoting(y)) {
    Buffer::WriteString(ref(buf), x);
    Buffer::WriteString(ref(buf), y);
  } else {
    buf = strconv::AppendQuote(buf, x + y);
  }
  *s->buf = buf;
}

void handleState::appendString(ptr<handleState> s, std::string str) {
  if (s->h->json) {
    Buffer::WriteByte(s->buf, '"');
    *s->buf = appendEscapedJSONString(*s->buf, str);
    Buffer::WriteByte(s->buf, '"');
  } else {
    // text
    if (needsQuoting(str)) {
      *s->buf = strconv::AppendQuote(*s->buf, str);
    } else {
      Buffer::WriteString(s->buf, str);
    }
  }
}

void handleState::appendValue(ptr<handleState> s, slog::Value v) {
  try {
    error err{};
    if (s->h->json) {
      err = appendJSONValue(s, v);
    } else {
      err = appendTextValue(s, v);
    }
    if (err != nullptr) {
      handleState::appendError(s, err);
    }
  } catch (const eo::detail::goexit_signal&) {
    // Go's recover returns nil during a Goexit, which goes on.
    throw;
  } catch (...) {
    // Go's deferred recover.
    auto r = eo::detail::panic_value(std::current_exception());
    // If it panics with a nil pointer, the most likely cases are
    // an encoding.TextMarshaler or error fails to guard against nil,
    // in which case "<nil>" seems to be the feasible choice.
    //
    // Adapted from the code in fmt/print.go.
    if (auto rv = reflect::ValueOf(v.any); reflect::Value::Kind(rv) == reflect::Pointer && reflect::Value::IsNil(rv)) {
      handleState::appendString(s, "<nil>");
      return;
    }

    // Otherwise just print the original panic message.
    handleState::appendString(s, fmt::Sprintf("!PANIC: %v"s, r));
  }
}

void handleState::appendTime(ptr<handleState> s, time::Time t) {
  if (s->h->json) {
    appendJSONTime(s, t);
  } else {
    *s->buf = appendRFC3339Millis(*s->buf, t);
  }
}

auto discardHandler::Enabled(discardHandler dh, context::Context* _eo_arg_0, Level_ _eo_arg_1) -> bool {
  static_cast<void>(dh);
  static_cast<void>(_eo_arg_0);
  static_cast<void>(_eo_arg_1);
  return false;
}

auto discardHandler::Handle(discardHandler dh, context::Context* _eo_arg_0, Record _eo_arg_1) -> error {
  static_cast<void>(dh);
  static_cast<void>(_eo_arg_0);
  static_cast<void>(_eo_arg_1);
  return nullptr;
}

auto discardHandler::WithAttrs(discardHandler dh, slice<Attr> attrs) -> slog::Handler {
  static_cast<void>(attrs);
  return dh;
}

auto discardHandler::WithGroup(discardHandler dh, std::string name) -> slog::Handler {
  static_cast<void>(name);
  return dh;
}

// text_handler.go

// NewTextHandler creates a TextHandler that writes to w, using the given options. If opts is nil,
// the default options are used.
auto NewTextHandler(io::Writer w, ptr<HandlerOptions> opts) -> ptr<TextHandler> {
  if (opts == nullptr) {
    opts = eo::New<HandlerOptions>();
  }
  return eo::New<TextHandler>(TextHandler{
    eo::New<commonHandler>(commonHandler{
      .json = false,
      .opts = *opts,
      .mu = eo::New<sync::Mutex>(),
      .w = std::move(w),
    }),
  });
}

// Enabled reports whether the handler handles records at the given level. The handler ignores
// records whose level is lower.
auto TextHandler::Enabled(ptr<TextHandler> h, context::Context* _eo_arg_0, Level_ level) -> bool {
  static_cast<void>(_eo_arg_0);
  return commonHandler::enabled(h->commonHandler, level);
}

// WithAttrs returns a new TextHandler whose attributes consists of h's attributes followed by attrs.
auto TextHandler::WithAttrs(ptr<TextHandler> h, slice<Attr> attrs) -> slog::Handler {
  return eo::New<TextHandler>(TextHandler{.commonHandler = commonHandler::withAttrs(h->commonHandler, attrs)});
}

auto TextHandler::WithGroup(ptr<TextHandler> h, std::string name) -> slog::Handler {
  return eo::New<TextHandler>(TextHandler{.commonHandler = commonHandler::withGroup(h->commonHandler, name)});
}

// Handle formats its argument Record as a single line of space-separated key=value items.
auto TextHandler::Handle(ptr<TextHandler> h, context::Context* _eo_arg_0, Record r) -> error {
  static_cast<void>(_eo_arg_0);
  return commonHandler::handle(h->commonHandler, std::move(r));
}

// json_handler.go

// NewJSONHandler creates a JSONHandler that writes to w, using the given options. If opts is nil,
// the default options are used.
auto NewJSONHandler(io::Writer w, ptr<HandlerOptions> opts) -> ptr<JSONHandler> {
  if (opts == nullptr) {
    opts = eo::New<HandlerOptions>();
  }
  return eo::New<JSONHandler>(JSONHandler{
    eo::New<commonHandler>(commonHandler{
      .json = true,
      .opts = *opts,
      .mu = eo::New<sync::Mutex>(),
      .w = std::move(w),
    }),
  });
}

// Enabled reports whether the handler handles records at the given level. The handler ignores
// records whose level is lower.
auto JSONHandler::Enabled(ptr<JSONHandler> h, context::Context* _eo_arg_0, Level_ level) -> bool {
  static_cast<void>(_eo_arg_0);
  return commonHandler::enabled(h->commonHandler, level);
}

// WithAttrs returns a new JSONHandler whose attributes consists of h's attributes followed by attrs.
auto JSONHandler::WithAttrs(ptr<JSONHandler> h, slice<Attr> attrs) -> slog::Handler {
  return eo::New<JSONHandler>(JSONHandler{.commonHandler = commonHandler::withAttrs(h->commonHandler, attrs)});
}

auto JSONHandler::WithGroup(ptr<JSONHandler> h, std::string name) -> slog::Handler {
  return eo::New<JSONHandler>(JSONHandler{.commonHandler = commonHandler::withGroup(h->commonHandler, name)});
}

// Handle formats its argument Record as a JSON object on a single line.
auto JSONHandler::Handle(ptr<JSONHandler> h, context::Context* _eo_arg_0, Record r) -> error {
  static_cast<void>(_eo_arg_0);
  return commonHandler::handle(h->commonHandler, std::move(r));
}

// multi_handler.go

// NewMultiHandler creates a MultiHandler with the given Handlers.
auto NewMultiHandler(slice<Handler> handlers) -> ptr<MultiHandler> {
  auto h = eo::make_slice<Handler>(eo::len(handlers));
  eo::copy(h, handlers);
  return eo::New<MultiHandler>(MultiHandler{.multi = h});
}

auto MultiHandler::Enabled(ptr<MultiHandler> h, context::Context* ctx, Level_ l) -> bool {
  for (auto i = int64_t{0}; i < eo::len(h->multi); i++) {
    if (eo::at(h->multi, i).Enabled(ctx, l)) {
      return true;
    }
  }
  return false;
}

auto MultiHandler::Handle(ptr<MultiHandler> h, context::Context* ctx, Record r) -> error {
  slice<error> errs{};
  for (auto i = int64_t{0}; i < eo::len(h->multi); i++) {
    if (eo::at(h->multi, i).Enabled(ctx, r.Level)) {
      if (auto err = eo::at(h->multi, i).Handle(ctx, Record::Clone(r)); err != nullptr) {
        errs = eo::append(errs, {err});
      }
    }
  }
  return errors::Join(errs);
}

auto MultiHandler::WithAttrs(ptr<MultiHandler> h, slice<Attr> attrs) -> slog::Handler {
  auto handlers = eo::make_slice<slog::Handler>(0, eo::len(h->multi));
  for (auto i = int64_t{0}; i < eo::len(h->multi); i++) {
    handlers = eo::append(handlers, {eo::at(h->multi, i).WithAttrs(attrs)});
  }
  return eo::New<MultiHandler>(MultiHandler{.multi = handlers});
}

auto MultiHandler::WithGroup(ptr<MultiHandler> h, std::string name) -> slog::Handler {
  auto handlers = eo::make_slice<slog::Handler>(0, eo::len(h->multi));
  for (auto i = int64_t{0}; i < eo::len(h->multi); i++) {
    handlers = eo::append(handlers, {eo::at(h->multi, i).WithGroup(name)});
  }
  return eo::New<MultiHandler>(MultiHandler{.multi = handlers});
}

// logger.go

// SetLogLoggerLevel controls the level for the bridge to the log package. It returns the previous
// value.
auto SetLogLoggerLevel(Level_ level) -> Level_ {
  auto oldLevel = LevelVar::Level(ref(logLoggerLevel()));
  LevelVar::Set(ref(logLoggerLevel()), level);
  return oldLevel;
}

// Default returns the default Logger.
auto Default() -> ptr<Logger> {
  return defaultLogger().Load();
}

// SetDefault makes l the default Logger, which is used by the top-level functions Info, Debug and
// so on. After this call, output from the log package's default Logger (as with log.Print, etc.)
// will be logged using l's Handler, at a level controlled by SetLogLoggerLevel.
void SetDefault(ptr<Logger> l) {
  defaultLogger().Store(l);
  // If the default's handler is a defaultHandler, then don't use a handleWriter,
  // or we'll deadlock as they both try to acquire the log default mutex.
  // The defaultHandler will use whatever the log default writer is currently
  // set to, which is correct.
  // This can occur with SetDefault(Default()).
  // See TestSetDefault.
  if (auto ok = eo::type_assert_ok<ptr<defaultHandler>>(Logger::Handler(l)).second; !ok) {
    auto capturePC = (log::Flags() & (log::Lshortfile | log::Llongfile)) != 0;
    log::SetOutput(eo::New<handlerWriter>(handlerWriter{Logger::Handler(l), ref(logLoggerLevel()), capturePC}));
    log::SetFlags(0); // we want just the log message, no time or location
  }
}

auto handlerWriter::Write(ptr<handlerWriter> w, slice<uint8_t> buf) -> std::tuple<int64_t, error> {
  auto level = w->level.Level();
  if (!w->h.Enabled(context::Background(), level)) {
    return {0, nullptr};
  }
  uintptr_t pc{};
  if (!internal::IgnorePC && w->capturePC) {
    // skip [runtime.Callers, w.Write, Logger.Output, log.Print]
    auto pcs = std::array<uintptr_t, 1>{};
    runtime::Callers(4, eo::subslice(ref(pcs), 0));
    pc = eo::at(pcs, 0);
  }

  // Remove final newline.
  auto origLen = eo::len(buf); // Report that the entire buf was written.
  buf = bytes::TrimSuffix(buf, slice<uint8_t>::of({'\n'}));
  auto r = NewRecord(time::Now(), level, eo::string_from_bytes(buf), pc);
  return {origLen, w->h.Handle(context::Background(), r)};
}

auto Logger::clone(ptr<Logger> l) -> ptr<Logger> {
  auto c = *l;
  return eo::New<Logger>(c);
}

// Handler returns l's Handler.
auto Logger::Handler(ptr<Logger> l) -> slog::Handler {
  return l->handler;
}

// With returns a Logger that includes the given attributes in each output operation. Arguments are
// converted to attributes as if by Logger.Log.
auto Logger::With(ptr<Logger> l, slice<eo::any> args) -> ptr<Logger> {
  if (eo::len(args) == 0) {
    return l;
  }
  auto c = Logger::clone(l);
  c->handler = l->handler.WithAttrs(argsToAttrSlice(args));
  return c;
}

// WithGroup returns a Logger that starts a group, if name is non-empty. If name is empty, WithGroup
// returns the receiver.
auto Logger::WithGroup(ptr<Logger> l, std::string name) -> ptr<Logger> {
  if (name == "") {
    return l;
  }
  auto c = Logger::clone(l);
  c->handler = l->handler.WithGroup(name);
  return c;
}

// New creates a new Logger with the given non-nil Handler.
auto New(Handler h) -> ptr<Logger> {
  if (h == nullptr) {
    panic("nil Handler"s);
  }
  return eo::New<Logger>(Logger{.handler = h});
}

// With calls Logger.With on the default logger.
auto With(slice<eo::any> args) -> ptr<Logger> {
  return Logger::With(Default(), std::move(args));
}

// Enabled reports whether l emits log records at the given context and level.
auto Logger::Enabled(ptr<Logger> l, context::Context* ctx, Level_ level) -> bool {
  if (ctx == nullptr) {
    ctx = context::Background();
  }
  return Logger::Handler(l).Enabled(ctx, level);
}

// NewLogLogger returns a new log.Logger such that each call to its Output method dispatches a Record
// to the specified handler. The logger acts as a bridge from the older log API to newer structured
// logging handlers.
auto NewLogLogger(Handler h, Level_ level) -> ptr<log::Logger> {
  return log::New(eo::New<handlerWriter>(handlerWriter{h, level, true}), "", 0);
}

// Log emits a log record with the current time and the given level and message.
void Logger::Log(ptr<Logger> l, context::Context* ctx, Level_ level, std::string msg, slice<eo::any> args) {
  Logger::log(l, ctx, level, std::move(msg), std::move(args));
}

// LogAttrs is a more efficient version of Logger.Log that accepts only Attrs.
void Logger::LogAttrs(ptr<Logger> l, context::Context* ctx, Level_ level, std::string msg, slice<Attr> attrs) {
  Logger::logAttrs(l, ctx, level, std::move(msg), std::move(attrs));
}

// Debug logs at LevelDebug.
void Logger::Debug(ptr<Logger> l, std::string msg, slice<eo::any> args) {
  Logger::log(l, context::Background(), LevelDebug, std::move(msg), std::move(args));
}

// DebugContext logs at LevelDebug with the given context.
void Logger::DebugContext(ptr<Logger> l, context::Context* ctx, std::string msg, slice<eo::any> args) {
  Logger::log(l, ctx, LevelDebug, std::move(msg), std::move(args));
}

// Info logs at LevelInfo.
void Logger::Info(ptr<Logger> l, std::string msg, slice<eo::any> args) {
  Logger::log(l, context::Background(), LevelInfo, std::move(msg), std::move(args));
}

// InfoContext logs at LevelInfo with the given context.
void Logger::InfoContext(ptr<Logger> l, context::Context* ctx, std::string msg, slice<eo::any> args) {
  Logger::log(l, ctx, LevelInfo, std::move(msg), std::move(args));
}

// Warn logs at LevelWarn.
void Logger::Warn(ptr<Logger> l, std::string msg, slice<eo::any> args) {
  Logger::log(l, context::Background(), LevelWarn, std::move(msg), std::move(args));
}

// WarnContext logs at LevelWarn with the given context.
void Logger::WarnContext(ptr<Logger> l, context::Context* ctx, std::string msg, slice<eo::any> args) {
  Logger::log(l, ctx, LevelWarn, std::move(msg), std::move(args));
}

// Error logs at LevelError.
void Logger::Error(ptr<Logger> l, std::string msg, slice<eo::any> args) {
  Logger::log(l, context::Background(), LevelError, std::move(msg), std::move(args));
}

// ErrorContext logs at LevelError with the given context.
void Logger::ErrorContext(ptr<Logger> l, context::Context* ctx, std::string msg, slice<eo::any> args) {
  Logger::log(l, ctx, LevelError, std::move(msg), std::move(args));
}

// log is the low-level logging method for methods that take ...any. It must always be called
// directly by an exported logging method or function, because it uses a fixed call depth to obtain
// the pc.
void Logger::log(ptr<Logger> l, context::Context* ctx, Level_ level, std::string msg, slice<eo::any> args) {
  if (ctx == nullptr) {
    ctx = context::Background();
  }
  if (!Logger::Enabled(l, ctx, level)) {
    return;
  }
  uintptr_t pc{};
  if (!internal::IgnorePC) {
    auto pcs = std::array<uintptr_t, 1>{};
    // skip [runtime.Callers, this function, this function's caller]
    runtime::Callers(3, eo::subslice(ref(pcs), 0));
    pc = eo::at(pcs, 0);
  }
  auto r = NewRecord(time::Now(), level, std::move(msg), pc);
  Record::Add(ref(r), std::move(args));
  static_cast<void>(Logger::Handler(l).Handle(ctx, r));
}

// logAttrs is like Logger.log, but for methods that take ...Attr.
void Logger::logAttrs(ptr<Logger> l, context::Context* ctx, Level_ level, std::string msg, slice<Attr> attrs) {
  if (ctx == nullptr) {
    ctx = context::Background();
  }
  if (!Logger::Enabled(l, ctx, level)) {
    return;
  }
  uintptr_t pc{};
  if (!internal::IgnorePC) {
    auto pcs = std::array<uintptr_t, 1>{};
    // skip [runtime.Callers, this function, this function's caller]
    runtime::Callers(3, eo::subslice(ref(pcs), 0));
    pc = eo::at(pcs, 0);
  }
  auto r = NewRecord(time::Now(), level, std::move(msg), pc);
  Record::AddAttrs(ref(r), std::move(attrs));
  static_cast<void>(Logger::Handler(l).Handle(ctx, r));
}

// Debug calls Logger.Debug on the default logger.
void Debug(std::string msg, slice<eo::any> args) {
  Logger::log(Default(), context::Background(), LevelDebug, std::move(msg), std::move(args));
}

// DebugContext calls Logger.DebugContext on the default logger.
void DebugContext(context::Context* ctx, std::string msg, slice<eo::any> args) {
  Logger::log(Default(), ctx, LevelDebug, std::move(msg), std::move(args));
}

// Info calls Logger.Info on the default logger.
void Info(std::string msg, slice<eo::any> args) {
  Logger::log(Default(), context::Background(), LevelInfo, std::move(msg), std::move(args));
}

// InfoContext calls Logger.InfoContext on the default logger.
void InfoContext(context::Context* ctx, std::string msg, slice<eo::any> args) {
  Logger::log(Default(), ctx, LevelInfo, std::move(msg), std::move(args));
}

// Warn calls Logger.Warn on the default logger.
void Warn(std::string msg, slice<eo::any> args) {
  Logger::log(Default(), context::Background(), LevelWarn, std::move(msg), std::move(args));
}

// WarnContext calls Logger.WarnContext on the default logger.
void WarnContext(context::Context* ctx, std::string msg, slice<eo::any> args) {
  Logger::log(Default(), ctx, LevelWarn, std::move(msg), std::move(args));
}

// Error calls Logger.Error on the default logger.
void Error(std::string msg, slice<eo::any> args) {
  Logger::log(Default(), context::Background(), LevelError, std::move(msg), std::move(args));
}

// ErrorContext calls Logger.ErrorContext on the default logger.
void ErrorContext(context::Context* ctx, std::string msg, slice<eo::any> args) {
  Logger::log(Default(), ctx, LevelError, std::move(msg), std::move(args));
}

// Log calls Logger.Log on the default logger.
void Log(context::Context* ctx, Level_ level, std::string msg, slice<eo::any> args) {
  Logger::log(Default(), ctx, level, std::move(msg), std::move(args));
}

// LogAttrs calls Logger.LogAttrs on the default logger.
void LogAttrs(context::Context* ctx, Level_ level, std::string msg, slice<Attr> attrs) {
  Logger::logAttrs(Default(), ctx, level, std::move(msg), std::move(attrs));
}

} // namespace eo::slog
