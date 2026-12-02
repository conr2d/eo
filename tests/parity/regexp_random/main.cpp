#include <eo/fmt.h>
#include <eo/regexp.h>
#include <eo/regexp/syntax.h>
#include <eo/strings.h>

#include <cstdint>
#include <string>
#include <tuple>

using namespace eo;

// Differential fuzzing of regexp and regexp/syntax: random patterns, valid and invalid, over random
// inputs with Unicode and invalid UTF-8, through every API. The first patterns print every result,
// and the rest print a digest of every result.

// A linear congruential generator, so that both programs draw the same values. The high bits have
// the longer periods.
auto seed = uint64_t{20261127};

slice<std::string> atoms;

slice<std::string> invalid;

slice<std::string> repeats;

auto groupID = int64_t{0};

slice<std::string> alphabet;

auto next() -> uint64_t {
  seed = seed * uint64_t{6364136223846793005u} + uint64_t{1442695040888963407u};
  return seed;
}

auto pick(int64_t m) -> int64_t {
  return int64_t(eo::rem(next() >> 32, uint64_t(m)));
}

// gen draws a random piece of a pattern. Each call is a statement of its own, so the pieces come
// from the generator in one order.
auto gen(int64_t depth) -> std::string {
  auto k = pick(20);
  if (k == 0) {
    auto n = pick(eo::len(invalid));
    return eo::at(invalid, n);
  } else if (k < 9 || depth >= 3) {
    auto n = pick(eo::len(atoms));
    return eo::at(atoms, n);
  } else if (k < 12) {
    auto x = gen(depth + 1);
    auto y = gen(depth + 1);
    return x + y;
  } else if (k < 14) {
    auto x = gen(depth + 1);
    auto y = gen(depth + 1);
    return x + "|"s + y;
  } else if (k < 16) {
    auto x = gen(depth + 1);
    auto n = pick(eo::len(repeats));
    return x + eo::at(repeats, n);
  } else if (k < 17) {
    auto x = gen(depth + 1);
    return "("s + x + ")"s;
  } else if (k < 18) {
    auto x = gen(depth + 1);
    return "(?:"s + x + ")"s;
  } else if (k < 19) {
    groupID++;
    auto id = groupID % 3;
    auto x = gen(depth + 1);
    return fmt::Sprintf("(?P<n%d>%s)"s, id, x);
  } else {
    auto x = gen(depth + 1);
    auto y = gen(depth + 1);
    auto n = pick(eo::len(repeats));
    return "("s + x + "|"s + y + ")"s + eo::at(repeats, n);
  }
}

auto genPattern() -> std::string {
  auto n = 1 + pick(4);
  strings::Builder b;
  for (auto i = int64_t{0}; i < n; i++) {
    b.WriteString(gen(0));
  }
  return b.String();
}

auto genInput() -> std::string {
  auto n = pick(9);
  strings::Builder b;
  for (auto i = int64_t{0}; i < n; i++) {
    auto n = pick(eo::len(alphabet));
    b.WriteString(eo::at(alphabet, n));
  }
  return b.String();
}

auto upper(std::string s) -> std::string {
  return "<"s + strings::ToUpper(s) + ">"s;
}

auto bang(slice<uint8_t> b) -> slice<uint8_t> {
  return eo::append_slice(eo::bytes_from_string("!"s), b);
}

auto mustCompile(std::string expr, bool posix) -> std::string {
  std::string msg{};
  eo_defer_scope;
  try {
    eo_defer([&] {
      if (auto r = recover(); r != nullptr) {
        msg = fmt::Sprint("panic: "s, r);
      }
    });
    if (posix) {
      msg = regexp::Regexp::String(regexp::MustCompilePOSIX(expr));
      eo_defer_run;
      return msg;
    }
    msg = regexp::Regexp::String(regexp::MustCompile(expr));
    eo_defer_run;
    return msg;
  } catch (...) {
    eo_defer_panic;
  }
  return msg;
}

auto showB(slice<uint8_t> b) -> std::string {
  if (b == nullptr) {
    return "nil"s;
  }
  return fmt::Sprintf("%q"s, b);
}

auto showBB(slice<slice<uint8_t>> bs) -> std::string {
  if (bs == nullptr) {
    return "nil"s;
  }
  strings::Builder sb;
  for (auto [_eo_range_key, b] : eo::range(bs)) {
    sb.WriteString(showB(b));
    sb.WriteString(fmt::Sprint(eo::cap(b) - eo::len(b)));
    sb.WriteString(","s);
  }
  return sb.String();
}

// search writes the results of every search of re over s to sb.
void search(ptr<strings::Builder> sb, ptr<regexp::Regexp> re, std::string s) {
  auto b = eo::bytes_from_string(s);
  auto m1 = regexp::Regexp::MatchString(re, s);
  auto m2 = regexp::Regexp::Match(re, b);
  auto m3 = regexp::Regexp::MatchReader(re, strings::NewReader(s));
  auto loc = regexp::Regexp::FindStringSubmatchIndex(re, s);
  fmt::Fprintf(sb, " %q: %v %v %v %v\n"s, s, m1, m2, m3, loc);
  auto rloc = regexp::Regexp::FindReaderSubmatchIndex(re, strings::NewReader(s));
  auto bloc = regexp::Regexp::FindSubmatchIndex(re, b);
  auto str = regexp::Regexp::FindString(re, s);
  auto sub = regexp::Regexp::FindStringSubmatch(re, s);
  fmt::Fprintf(sb, "  %v %v %q %q\n"s, rloc, bloc, str, sub);
  auto all = regexp::Regexp::FindAllStringSubmatchIndex(re, s, -1);
  auto ball = regexp::Regexp::FindAllIndex(re, b, 2);
  auto sall = regexp::Regexp::FindAllString(re, s, -1);
  auto bs = showBB(regexp::Regexp::FindAll(re, b, -1));
  fmt::Fprintf(sb, "  %v %v %q %s\n"s, all, ball, sall, bs);
  auto f = showB(regexp::Regexp::Find(re, b));
  auto fs = showBB(regexp::Regexp::FindSubmatch(re, b));
  auto ss = regexp::Regexp::FindAllStringSubmatch(re, s, 2);
  fmt::Fprintf(sb, "  %s %s %q\n"s, f, fs, ss);
  auto r1 = regexp::Regexp::ReplaceAllString(re, s, "<$0|$1|${n1}|$$>"s);
  auto r2 = regexp::Regexp::ReplaceAllLiteralString(re, s, "$1"s);
  auto r3 = regexp::Regexp::ReplaceAllStringFunc(re, s, upper);
  auto split = regexp::Regexp::Split(re, s, -1);
  auto split2 = regexp::Regexp::Split(re, s, 2);
  fmt::Fprintf(sb, "  %q %q %q %q %q\n"s, r1, r2, r3, split, split2);
  auto b1 = showB(regexp::Regexp::ReplaceAll(re, b, eo::bytes_from_string("[$1]"s)));
  auto b2 = showB(regexp::Regexp::ReplaceAllLiteral(re, b, nullptr));
  auto b3 = showB(regexp::Regexp::ReplaceAllFunc(re, b, bang));
  fmt::Fprintf(sb, "  %s %s %s\n"s, b1, b2, b3);
  slice<uint8_t> dst;
  for (auto [_eo_range_key, m] : eo::range(all)) {
    dst = regexp::Regexp::ExpandString(re, dst, "$0:${1}:$n2;"s, s, m);
  }
  fmt::Fprintf(sb, "  %s\n"s, showB(dst));
}

void run(int64_t i, bool verbose) {
  auto pattern = genPattern();
  auto sb = New<strings::Builder>();
  auto posix = pick(4) == 0;
  fmt::Fprintf(sb, "%d %q posix=%v\n"s, i, pattern, posix);
  ptr<regexp::Regexp> re;
  error err{};
  if (posix) {
    std::tie(re, err) = regexp::CompilePOSIX(pattern);
  } else {
    std::tie(re, err) = regexp::Compile(pattern);
  }
  fmt::Fprintf(sb, " %v %s\n"s, err, mustCompile(pattern, posix));
  auto flags = syntax::Perl;
  if (posix) {
    flags = syntax::POSIX;
  }
  auto [tree, perr] = syntax::Parse(pattern, flags);
  if (perr == nullptr) {
    auto simple = syntax::Regexp::Simplify(tree);
    auto [prog, cerr] = syntax::Compile(simple);
    auto [prefix, complete] = syntax::Prog::Prefix(prog);
    auto _eo_call_0 = syntax::Regexp::String(tree);
    auto _eo_call_1 = syntax::Regexp::String(simple);
    auto _eo_call_2 = syntax::Regexp::MaxCap(tree);
    auto _eo_call_3 = syntax::Regexp::CapNames(tree);
    auto _eo_call_4 = syntax::Prog::StartCond(prog);
    fmt::Fprintf(sb,
      " %q %q %d %q %v %v %d %d %d\n"s,
      _eo_call_0,
      _eo_call_1,
      _eo_call_2,
      _eo_call_3,
      cerr,
      eo::len(prog->Inst),
      _eo_call_4,
      prog->NumCap,
      prog->Start);
    fmt::Fprintf(sb, " %q %v\n"s, prefix, complete);
    if (eo::len(prog->Inst) <= 12) {
      sb->WriteString(syntax::Prog::String(prog));
    }
  }
  if (err == nullptr) {
    auto [prefix, complete] = regexp::Regexp::LiteralPrefix(re);
    auto _eo_call_5 = regexp::Regexp::NumSubexp(re);
    auto _eo_call_6 = regexp::Regexp::SubexpNames(re);
    auto _eo_call_7 = regexp::Regexp::SubexpIndex(re, "n1"s);
    fmt::Fprintf(sb, " %v %d %q %q %v %d\n"s, re, _eo_call_5, _eo_call_6, prefix, complete, _eo_call_7);
    auto longest = regexp::Regexp::Copy(re);
    regexp::Regexp::Longest(longest);
    for (auto k = int64_t{0}; k < 3; k++) {
      auto s = genInput();
      search(sb, re, s);
      auto _eo_call_8 = regexp::Regexp::FindStringSubmatchIndex(longest, s);
      auto _eo_call_9 = strings::NewReader(s);
      auto _eo_call_10 = regexp::Regexp::FindReaderSubmatchIndex(longest, _eo_call_9);
      auto _eo_call_11 = regexp::Regexp::FindAllString(longest, s, -1);
      fmt::Fprintf(sb, "  longest %v %v %q\n"s, _eo_call_8, _eo_call_10, _eo_call_11);
    }
    // A long input, for which the NFA runs where the backtracker would on a short one.
    auto longInput = strings::Repeat(genInput() + "z"s, 300);
    auto all = regexp::Regexp::FindAllStringIndex(re, longInput, -1);
    auto _eo_call_12 = regexp::Regexp::FindStringSubmatchIndex(re, longInput);
    auto _eo_call_13 = regexp::Regexp::FindStringSubmatchIndex(longest, longInput);
    fmt::Fprintf(sb, " long %d %d %v %v"s, eo::len(longInput), eo::len(all), _eo_call_12, _eo_call_13);
    if (eo::len(all) > 0) {
      fmt::Fprintf(sb, " %v %v"s, eo::at(all, 0), eo::at(all, eo::len(all) - 1));
    }
    sb->WriteString("\n"s);
  }
  if (verbose) {
    fmt::Print(sb->String());
    return;
  }
  // FNV-1a of the results.
  auto out = sb->String();
  auto h = uint64_t{14695981039346656037u};
  for (auto j = int64_t{0}; j < eo::len(out); j++) {
    h ^= uint64_t(eo::at(out, j));
    h *= uint64_t{1099511628211u};
  }
  fmt::Printf("%d %q %016x\n"s, i, pattern, h);
}

func<> eo_main() {
  for (auto i = int64_t{0}; i < 2000; i++) {
    run(i, i < 100);
  }
  co_return;
}

func<> eo_init() {
  atoms = slice<std::string>::of({"a"s,
    "b"s,
    "c"s,
    "A"s,
    "B"s,
    "k"s,
    "K"s,
    "s"s,
    "S"s,
    "\u212a"s,
    "\u017f"s,
    "é"s,
    "É"s,
    "日"s,
    "本"s,
    "ǅ"s,
    "σ"s,
    "Σ"s,
    "ς"s,
    "\n"s,
    " "s,
    "_"s,
    "1"s,
    "x"s,
    "-"s,
    "."s,
    "^"s,
    "$"s,
    R"(\b)"s,
    R"(\B)"s,
    R"(\A)"s,
    R"(\z)"s,
    R"(\d)"s,
    R"(\w)"s,
    R"(\s)"s,
    R"(\D)"s,
    R"(\W)"s,
    R"(\S)"s,
    R"(\pL)"s,
    R"(\p{Greek})"s,
    R"(\PN)"s,
    R"(\p{^Lu})"s,
    R"(\pZ)"s,
    R"(\p{Han})"s,
    R"(\p{Any})"s,
    R"(\p{Lu})"s,
    R"(\p{Latin})"s,
    R"(\p{Nd})"s,
    R"(\p{Cased_Letter})"s,
    R"([a-c])"s,
    R"([^a])"s,
    R"([^\n])"s,
    R"([[:alpha:]])"s,
    R"([[:^digit:]])"s,
    R"([\x{100}-\x{17f}])"s,
    R"([a-zA-Z_])"s,
    R"([\pL\d])"s,
    R"([^\PL])"s,
    R"([kK])"s,
    R"([Ss])"s,
    R"([aA][bB])"s,
    R"([^[:space:]])"s,
    R"([.])"s,
    R"([-a])"s,
    R"([a-])"s,
    R"([]a])"s,
    R"([\]])"s,
    R"(\x41)"s,
    R"(\x{65e5})"s,
    R"(\101)"s,
    R"(\n)"s,
    R"(\t)"s,
    R"(\.)"s,
    R"(\*)"s,
    R"(\Q.*\E)"s,
    R"(\Qa|b)"s,
    R"(\pS)"s,
    R"(\p{Sc})"s,
    R"((?i))"s,
    R"((?s))"s,
    R"((?m))"s,
    R"((?U))"s,
    R"((?-i))"s,
    R"((?i:k))"s,
    R"((?s:.))"s,
    R"((?m:^))"s,
    R"((?-m:$))"s,
    R"([!--])"s,
    R"([--/])"s,
    R"([+--])"s,
    R"([\x{1e900}-\x{1e943}])"s,
    R"(\x{1e943})"s,
    R"((?i:\x{1e921}))"s,
    R"([^\x{1e943}])"s});
  invalid = slice<std::string>::of({"("s,
    ")"s,
    "["s,
    "*"s,
    "+"s,
    "?"s,
    "{2,1}"s,
    R"(\)"s,
    R"(\8)"s,
    R"(\xZ)"s,
    "(?P<"s,
    "\x{ff}"s,
    "[z-a]"s,
    R"(\p{Foo})"s,
    "(?z)"s,
    "a**"s,
    "x{1001}"s,
    "(?P<n>"s,
    "(?P<>a)"s,
    "[[:foo:]]"s,
    R"(\C)"s,
    "\x{c3}"s,
    "[\x{ff}]"s,
    R"(\pX)"s,
    "(?i"s,
    "a{2}{3}"s});
  repeats = slice<std::string>::of(
    {"*"s, "+"s, "?"s, "{0,2}"s, "{2}"s, "{1,}"s, "{0}"s, "{1,3}"s, "*?"s, "+?"s, "??"s, "{2,}?"s});
  alphabet = slice<std::string>::of({"a"s,
    "b"s,
    "c"s,
    "A"s,
    "k"s,
    "K"s,
    "\u212a"s,
    "s"s,
    "S"s,
    "\u017f"s,
    "é"s,
    "É"s,
    "日"s,
    "ǅ"s,
    "ǆ"s,
    "σ"s,
    "ς"s,
    "Σ"s,
    "\n"s,
    " "s,
    "_"s,
    "1"s,
    "x"s,
    "-"s,
    "."s,
    "\x{ff}"s,
    "\x{c3}"s,
    "\x{e6}\x{97}"s,
    "ab"s,
    "aa"s,
    "bc"s,
    "\U0001e921"s,
    "\U0001e943"s,
    "!"s,
    "+"s});
  co_return;
}
