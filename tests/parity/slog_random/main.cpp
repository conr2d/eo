#include <eo/bytes.h>
#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/log/slog.h>
#include <eo/math.h>
#include <eo/strings.h>
#include <eo/time.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

struct logValueName;
struct replace;
struct text;
struct pair;

struct logValueName {
  static constexpr std::string_view _eo_name = "main.logValueName";

  std::string first{}, last{};

  auto operator==(const logValueName&) const -> bool = default;

  static auto LogValue(logValueName n) -> slog::Value;

  using _eo_methods = eo::methods<eo::method<&logValueName::LogValue, "LogValue">>;
};

struct replace {
  static constexpr std::string_view _eo_name = "main.replace";

  std::string S{};
  int64_t N{};

  auto operator==(const replace&) const -> bool = default;

  static auto LogValue(ptr<replace> r) -> slog::Value;

  using _eo_methods = eo::methods<eo::method<&replace::LogValue, "LogValue">>;
};

struct text {
  static constexpr std::string_view _eo_name = "main.text";

  std::string s{};

  auto operator==(const text&) const -> bool = default;

  static auto MarshalText(text t) -> std::tuple<slice<uint8_t>, error>;

  using _eo_methods = eo::methods<eo::method<&text::MarshalText, "MarshalText">>;
};

struct pair {
  static constexpr std::string_view _eo_name = "main.pair";

  int64_t A{};
  std::string B{};

  auto operator==(const pair&) const -> bool = default;
};

auto randValue(int64_t depth) -> slog::Value;
auto randAttrs(int64_t depth) -> slice<slog::Attr>;
auto upperCaseKey(slice<std::string> _eo_arg_0, slog::Attr a) -> slog::Attr;
auto dropShort(slice<std::string> _eo_arg_0, slog::Attr a) -> slog::Attr;
auto groupPath(slice<std::string> groups, slog::Attr a) -> slog::Attr;
auto toLogValuer(slice<std::string> _eo_arg_0, slog::Attr a) -> slog::Attr;

constexpr int64_t rounds = 6000;

constexpr int64_t printed = 300;

uint64_t seed = 1;

slice<std::string> pieces;

slice<double> floats;

slice<ptr<time::Location>> zones;

slice<fn<slog::Attr(slice<std::string>, slog::Attr)>> replacers;

slice<slog::Level_> levels;

auto next() -> uint64_t {
  seed = seed * uint64_t{6364136223846793005u} + uint64_t{1442695040888963407u};
  return seed;
}

auto pick(int64_t m) -> int64_t {
  return int64_t(eo::rem(next() >> 32, uint64_t(m)));
}

auto randString() -> std::string {
  auto n = pick(4);
  auto s = ""s;
  for (auto i = int64_t{0}; i < n; i++) {
    auto _eo_call_0 = pick(eo::len(pieces));
    s += eo::at(pieces, _eo_call_0);
  }
  return s;
}

auto randTime() -> time::Time {
  if (auto _eo_switch = pick(4); _eo_switch == 0) {
    return time::Time{};
  } else if (_eo_switch == 1) {
    auto _eo_call_0 = pick(2000000000);
    auto _eo_call_1 = pick(1000000000);
    auto _eo_call_2 = time::Unix(int64_t(_eo_call_0), int64_t(_eo_call_1));
    auto _eo_call_3 = pick(eo::len(zones));
    return time::Time::In(_eo_call_2, eo::at(zones, _eo_call_3));
  } else if (_eo_switch == 2) {
    auto _eo_call_4 = pick(400);
    auto _eo_call_5 = pick(12);
    auto _eo_call_6 = pick(28);
    auto _eo_call_7 = pick(24);
    auto _eo_call_8 = pick(60);
    auto _eo_call_9 = pick(60);
    auto _eo_call_10 = pick(1000);
    auto _eo_call_11 = pick(eo::len(zones));
    return time::Date(2000 + _eo_call_4,
      time::Month(1 + _eo_call_5),
      1 + _eo_call_6,
      _eo_call_7,
      _eo_call_8,
      _eo_call_9,
      _eo_call_10 * 1000000,
      eo::at(zones, _eo_call_11));
  } else {
    auto _eo_call_12 = pick(9000);
    auto _eo_call_13 = pick(1000000000);
    return time::Date(1500 + _eo_call_12, time::January, 1, 0, 0, 0, _eo_call_13, time::UTC);
  }
}

auto logValueName::LogValue(logValueName n) -> slog::Value {
  auto a = slog::String("first"s, n.first);
  auto b = slog::String("last"s, n.last);
  return slog::GroupValue(slice<slog::Attr>::of({a, b}));
}

auto replace::LogValue(ptr<replace> r) -> slog::Value {
  if (r->N % 2 == 0) {
    return slog::IntValue(r->N);
  }
  return slog::AnyValue(logValueName{r->S, r->S});
}

auto text::MarshalText(text t) -> std::tuple<slice<uint8_t>, error> {
  if (t.s == ""s) {
    return {nullptr, errors::New("empty text"s)};
  }
  return {eo::bytes_from_string("<"s + t.s + ">"s), nullptr};
}

auto randAny(int64_t depth) -> any {
  if (auto _eo_switch = pick(18); _eo_switch == 0) {
    return randString();
  } else if (_eo_switch == 1) {
    auto _eo_call_0 = next();
    auto _eo_call_1 = pick(64);
    return eo::shr(int64_t(_eo_call_0), uint64_t(_eo_call_1));
  } else if (_eo_switch == 2) {
    auto _eo_call_2 = next();
    auto _eo_call_3 = pick(64);
    return eo::shr(_eo_call_2, uint64_t(_eo_call_3));
  } else if (_eo_switch == 3) {
    auto _eo_call_4 = pick(eo::len(floats));
    auto f = eo::at(floats, _eo_call_4);
    if (pick(2) == 0) {
      f = -f;
    }
    return f;
  } else if (_eo_switch == 4) {
    return pick(2) == 0;
  } else if (_eo_switch == 5) {
    auto _eo_call_5 = next();
    auto _eo_call_6 = pick(64);
    return time::Duration(eo::shr(int64_t(_eo_call_5), uint64_t(_eo_call_6)));
  } else if (_eo_switch == 6) {
    return randTime();
  } else if (_eo_switch == 7) {
    return randAttrs(depth + 1);
  } else if (_eo_switch == 8) {
    return logValueName{randString(), randString()};
  } else if (_eo_switch == 9) {
    return New<replace>(replace{randString(), pick(10)});
  } else if (_eo_switch == 10) {
    auto _eo_call_7 = randString();
    return eo::bytes_from_string(_eo_call_7);
  } else if (_eo_switch == 11) {
    return errors::New(randString());
  } else if (_eo_switch == 12) {
    return nullptr;
  } else if (_eo_switch == 13) {
    return slog::Level_(pick(30) - 15);
  } else if (_eo_switch == 14) {
    return pair{pick(100), randString()};
  } else if (_eo_switch == 15) {
    auto _eo_call_8 = pick(10);
    auto _eo_call_9 = pick(10);
    return slice<int64_t>::of({_eo_call_8, _eo_call_9});
  } else if (_eo_switch == 16) {
    auto _eo_call_10 = randString();
    auto _eo_call_11 = pick(10);
    auto _eo_call_12 = randString();
    auto _eo_call_13 = pick(10);
    return map<std::string, int64_t>::of({{_eo_call_10, _eo_call_11}, {_eo_call_12, _eo_call_13}});
  } else {
    return text{randString()};
  }
}

auto randValue(int64_t depth) -> slog::Value {
  if (auto _eo_switch = pick(4); _eo_switch == 0) {
    auto v = randAny(depth);
    return slog::AnyValue(v);
  } else if (_eo_switch == 1) {
    auto as = randAttrs(depth + 1);
    return slog::GroupValue(as);
  } else if (_eo_switch == 2) {
    return slog::Float64Value(math::NaN());
  } else {
    auto s = randString();
    return slog::StringValue(s);
  }
}

auto randAttr(int64_t depth) -> slog::Attr {
  auto key = randString();
  if (depth < 3 && pick(5) == 0) {
    auto v = randValue(depth);
    return slog::Attr{.Key = key, .Value = v};
  }
  auto v = randAny(depth);
  return slog::Any(key, v);
}

auto randAttrs(int64_t depth) -> slice<slog::Attr> {
  if (depth >= 3) {
    return nullptr;
  }
  auto n = pick(4);
  slice<slog::Attr> as{};
  for (auto i = int64_t{0}; i < n; i++) {
    auto a = randAttr(depth);
    as = eo::append(as, {a});
  }
  return as;
}

auto upperCaseKey(slice<std::string> _eo_arg_0, slog::Attr a) -> slog::Attr {
  a.Key = strings::ToUpper(a.Key);
  return a;
}

auto dropShort(slice<std::string> _eo_arg_0, slog::Attr a) -> slog::Attr {
  if (eo::len(a.Key) == 1 || a.Key == slog::TimeKey) {
    return slog::Attr{};
  }
  return a;
}

auto groupPath(slice<std::string> groups, slog::Attr a) -> slog::Attr {
  a.Key = strings::Join(groups, "/"s) + "|"s + a.Key;
  if (slog::Value::Kind(a.Value) == slog::KindTime) {
    return slog::String(a.Key, time::Time::Format(slog::Value::Time(a.Value), time::RFC3339));
  }
  return a;
}

auto toLogValuer(slice<std::string> _eo_arg_0, slog::Attr a) -> slog::Attr {
  if (slog::Value::Kind(a.Value) == slog::KindBool) {
    return slog::Any(a.Key, logValueName{"t"s, a.Key});
  }
  if (slog::Value::Kind(a.Value) == slog::KindString) {
    {
      auto _eo_call_0 = slog::Value::String(a.Value);
      auto n = eo::len(_eo_call_0);
      if (n > 3) {
        return slog::Group(a.Key, slice<any>::of({"len"s, n}));
      }
    }
  }
  return a;
}

auto randArgs() -> slice<any> {
  auto n = pick(8);
  slice<any> args{};
  for (auto i = int64_t{0}; i < n; i++) {
    if (auto _eo_switch = pick(3); _eo_switch == 0) {
      auto a = randAttr(1);
      args = eo::append(args, {a});
    } else if (_eo_switch == 1) {
      auto v = randAny(1);
      args = eo::append(args, {v});
    } else {
      auto _eo_call_0 = randString();
      args = eo::append(args, {_eo_call_0});
    }
  }
  return args;
}

// fnv is FNV-1a over the bytes of s.
auto fnv(uint64_t h, std::string s) -> uint64_t {
  for (auto i = int64_t{0}; i < eo::len(s); i++) {
    h ^= uint64_t(eo::at(s, i));
    h *= uint64_t{1099511628211u};
  }
  return h;
}

func<> eo_main() {
  auto buf = New<bytes::Buffer>();
  auto hash = uint64_t{14695981039346656037u};
  for (auto round = int64_t{0}; round < rounds; round++) {
    auto _eo_call_0 = pick(eo::len(replacers));
    auto opts = slog::HandlerOptions{.ReplaceAttr = eo::at(replacers, _eo_call_0)};
    if (pick(4) == 0) {
      auto _eo_call_1 = pick(eo::len(levels));
      opts.Level = eo::at(levels, _eo_call_1);
    }
    slog::Handler h{};
    if (pick(2) == 0) {
      h = slog::NewTextHandler(buf, ref(opts));
    } else {
      h = slog::NewJSONHandler(buf, ref(opts));
    }
    auto ops = pick(4);
    for (auto i = int64_t{0}; i < ops; i++) {
      if (pick(2) == 0) {
        auto as = randAttrs(0);
        h = h.WithAttrs(as);
      } else {
        h = h.WithGroup(randString());
      }
    }
    auto _eo_call_2 = pick(eo::len(levels));
    auto level = eo::at(levels, _eo_call_2);
    auto msg = randString();
    auto r = slog::NewRecord(randTime(), level, msg, 0);
    if (pick(2) == 0) {
      auto as = randAttrs(0);
      slog::Record::AddAttrs(ref(r), as);
      as = randAttrs(0);
      slog::Record::AddAttrs(ref(r), as);
    } else {
      auto args = randArgs();
      slog::Record::Add(ref(r), args);
    }
    bytes::Buffer::Reset(buf);
    auto enabled = h.Enabled(nullptr, level);
    if (enabled) {
      if (auto err = h.Handle(nullptr, r); err != nullptr) {
        fmt::Println("error:"s, err);
      }
    }
    auto out = bytes::Buffer::String(buf);
    if (round < printed) {
      fmt::Printf("%d %t %q\n"s, round, enabled, out);
      slice<slog::Attr> as{};
      slog::Record::Attrs(r, [=, &as](slog::Attr a) mutable -> bool {
        as = eo::append(as, {a});
        return true;
      });
      auto g = slog::GroupValue(as);
      auto _eo_call_3 = slog::Record::NumAttrs(r);
      auto _eo_call_4 = slog::Value::String(g);
      fmt::Printf("  %d %q\n"s, _eo_call_3, _eo_call_4);
    }
    hash = fnv(hash, out);
    if ((round + 1) % 1000 == 0) {
      fmt::Printf("hash %d %016x\n"s, round + 1, hash);
    }
  }
  co_return;
}

func<> eo_init() {
  pieces = slice<std::string>::of({""s,
    "a"s,
    "key"s,
    "b c"s,
    "="s,
    "\""s,
    "\\"s,
    "\t"s,
    "\n"s,
    "\x{00}"s,
    "\x{1f}"s,
    "\x{7f}"s,
    "\x{ff}"s,
    "\x{c3}"s,
    "é"s,
    "µåπ"s,
    " "s,
    "\u0085"s,
    " "s,
    " "s,
    "�"s,
    "￿"s,
    "😀"s,
    "."s,
    "{"s,
    "}"s,
    "<&>"s,
    "x=y"s,
    "-"s,
    "0"s,
    "1.5"s,
    "true"s,
    "null"s,
    " "s});
  floats = slice<double>::of({0,
    1,
    -2.5,
    1e21,
    1e20,
    1e-7,
    0.000001,
    123.456,
    double{0x1.5555555555555p-02},
    5e-324,
    double{0x1.fffffffffffffp+1023}});
  auto _eo_call_0 = time::FixedZone("A"s, 3600);
  auto _eo_call_1 = time::FixedZone(""s, -19800);
  auto _eo_call_2 = time::FixedZone("Z"s, 0);
  zones = slice<ptr<time::Location>>::of({time::UTC, _eo_call_0, _eo_call_1, _eo_call_2});
  replacers = slice<fn<slog::Attr(slice<std::string>, slog::Attr)>>::of(
    {nullptr, upperCaseKey, dropShort, groupPath, toLogValuer});
  levels = slice<slog::Level_>::of({slog::LevelDebug,
    slog::LevelInfo,
    slog::LevelWarn,
    slog::LevelError,
    slog::Level_{2},
    slog::Level_{-7},
    slog::Level_{15}});
  co_return;
}
