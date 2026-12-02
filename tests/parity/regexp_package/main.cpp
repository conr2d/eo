#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/regexp.h>
#include <eo/regexp/syntax.h>
#include <eo/strings.h>
#include <eo/sync.h>
#include <eo/unicode.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

struct FindTest;
struct stringError;
struct ReplaceTest;
struct ReplaceFuncTest;
struct MetaTest;
struct subexpIndex;
struct subexpCase;
struct splitTest;
struct parseTest;
struct stringTest;
struct simplifyTest;

// The tables of Go 1.26's regexp/find_test.go, all_test.go, and regexp/syntax's parse_test.go,
// simplify_test.go, and prog_test.go, printed through the exported API.

struct FindTest {
  static constexpr std::string_view _eo_name = "main.FindTest";

  std::string pat{};
  std::string text{};
  slice<slice<int64_t>> matches{};

  auto operator==(const FindTest&) const -> bool = default;
};

struct stringError {
  static constexpr std::string_view _eo_name = "main.stringError";

  std::string re{};
  std::string err{};

  auto operator==(const stringError&) const -> bool = default;
};

struct ReplaceTest {
  static constexpr std::string_view _eo_name = "main.ReplaceTest";

  std::string pattern{}, replacement{}, input{}, output{};

  auto operator==(const ReplaceTest&) const -> bool = default;
};

struct ReplaceFuncTest {
  static constexpr std::string_view _eo_name = "main.ReplaceFuncTest";

  std::string pattern{};
  fn<std::string(std::string)> replacement{};
  std::string input{}, output{};

  auto operator==(const ReplaceFuncTest&) const -> bool = default;
};

struct MetaTest {
  static constexpr std::string_view _eo_name = "main.MetaTest";

  std::string pattern{}, output{}, literal{};
  bool isLiteral{};

  auto operator==(const MetaTest&) const -> bool = default;
};

struct subexpIndex {
  static constexpr std::string_view _eo_name = "main.subexpIndex";

  std::string name{};
  int64_t index{};

  auto operator==(const subexpIndex&) const -> bool = default;
};

struct subexpCase {
  static constexpr std::string_view _eo_name = "main.subexpCase";

  std::string input{};
  int64_t num{};
  slice<std::string> names{};
  slice<subexpIndex> indices{};

  auto operator==(const subexpCase&) const -> bool = default;
};

struct splitTest {
  static constexpr std::string_view _eo_name = "main.splitTest";

  std::string s{};
  std::string r{};
  int64_t n{};
  slice<std::string> out{};

  auto operator==(const splitTest&) const -> bool = default;
};

// syntax: parse_test.go

struct parseTest {
  static constexpr std::string_view _eo_name = "main.parseTest";

  std::string Regexp{};
  std::string Dump{};

  auto operator==(const parseTest&) const -> bool = default;
};

struct stringTest {
  static constexpr std::string_view _eo_name = "main.stringTest";

  std::string re{};
  std::string out{};

  auto operator==(const stringTest&) const -> bool = default;
};

struct simplifyTest {
  static constexpr std::string_view _eo_name = "main.simplifyTest";

  std::string Regexp{};
  std::string Simple{};

  auto operator==(const simplifyTest&) const -> bool = default;
};

constexpr syntax::Flags testFlags = syntax::Flags{204};

void dumpRegexp(ptr<strings::Builder> b, ptr<syntax::Regexp> re);

slice<FindTest> findTests;

slice<std::string> goodRe;

slice<stringError> badRe;

slice<ReplaceTest> replaceTests;

slice<ReplaceTest> replaceLiteralTests;

slice<ReplaceFuncTest> replaceFuncTests;

slice<MetaTest> metaTests;

slice<MetaTest> literalPrefixTests;

slice<subexpIndex> emptySubexpIndices;

slice<subexpCase> subexpCases;

slice<splitTest> splitTests;

slice<parseTest> parseTests;

slice<parseTest> foldcaseTests;

slice<parseTest> literalTests;

slice<parseTest> matchnlTests;

slice<parseTest> nomatchnlTests;

slice<std::string> opNames;

slice<std::string> invalidRegexps;

slice<std::string> onlyPerl;

slice<std::string> onlyPOSIX;

slice<stringTest> stringTests;

slice<simplifyTest> simplifyTests;

slice<std::string> progTests;

// build constructs a [][]int by extracting n sequences from x.
auto build(int64_t n, slice<int64_t> x) -> slice<slice<int64_t>> {
  auto ret = eo::make_slice<slice<int64_t>>(n);
  auto runLength = eo::div(eo::len(x), n);
  auto j = int64_t{0};
  for (auto i : eo::range(eo::len(ret))) {
    eo::at(ret, i) = eo::make_slice<int64_t>(runLength);
    eo::copy(eo::at(ret, i), eo::subslice(x, j));
    j += runLength;
    if (j > eo::len(x)) {
      panic("invalid build entry"s);
    }
  }
  return ret;
}

auto showB(slice<uint8_t> b) -> std::string {
  if (b == nullptr) {
    return "nil"s;
  }
  return fmt::Sprintf("%q"s, b);
}

// showF shows a match, which is a three-index slice of the input, so Go defines its capacity.
auto showF(slice<uint8_t> b) -> std::string {
  if (b == nullptr) {
    return "nil"s;
  }
  return fmt::Sprintf("%q/%d"s, b, eo::cap(b) - eo::len(b));
}

auto showBB(slice<slice<uint8_t>> bs) -> std::string {
  if (bs == nullptr) {
    return "nil"s;
  }
  strings::Builder sb;
  sb.WriteString("["s);
  for (auto [_eo_range_key, b] : eo::range(bs)) {
    sb.WriteString(showF(b));
    sb.WriteString(" "s);
  }
  sb.WriteString("]"s);
  return sb.String();
}

auto showBBB(slice<slice<slice<uint8_t>>> bss) -> std::string {
  if (bss == nullptr) {
    return "nil"s;
  }
  strings::Builder sb;
  for (auto [_eo_range_key, bs] : eo::range(bss)) {
    sb.WriteString(showBB(bs));
  }
  return sb.String();
}

auto showS(slice<std::string> s) -> std::string {
  if (s == nullptr) {
    return "nil"s;
  }
  return fmt::Sprintf("%q"s, s);
}

auto showSS(slice<slice<std::string>> ss) -> std::string {
  if (ss == nullptr) {
    return "nil"s;
  }
  return fmt::Sprintf("%q"s, ss);
}

auto showI(slice<int64_t> a) -> std::string {
  if (a == nullptr) {
    return "nil"s;
  }
  return fmt::Sprint(a);
}

auto showII(slice<slice<int64_t>> a) -> std::string {
  if (a == nullptr) {
    return "nil"s;
  }
  return fmt::Sprint(a);
}

auto sameII(slice<slice<int64_t>> a, slice<slice<int64_t>> b) -> bool {
  if ((a == nullptr) != (b == nullptr) || eo::len(a) != eo::len(b)) {
    return false;
  }
  for (auto i : eo::range(eo::len(a))) {
    if (eo::len(eo::at(a, i)) != eo::len(eo::at(b, i))) {
      return false;
    }
    for (auto j : eo::range(eo::len(eo::at(a, i)))) {
      if (eo::at(eo::at(a, i), j) != eo::at(eo::at(b, i), j)) {
        return false;
      }
    }
  }
  return true;
}

void runFindTest(FindTest test) {
  auto re = regexp::MustCompile(test.pat);
  auto b = eo::bytes_from_string(test.text);
  fmt::Printf("%#q %#q String=%v\n"s, test.pat, test.text, regexp::Regexp::String(re) == test.pat);
  auto _eo_call_0 = regexp::Regexp::Find(re, b);
  auto _eo_call_1 = showF(_eo_call_0);
  auto _eo_call_2 = regexp::Regexp::FindString(re, test.text);
  auto _eo_call_3 = fmt::Sprintf("%q"s, _eo_call_2);
  fmt::Println(" Find"s, _eo_call_1, "FindString"s, _eo_call_3);
  auto _eo_call_4 = regexp::Regexp::FindIndex(re, b);
  auto _eo_call_5 = showI(_eo_call_4);
  auto _eo_call_6 = regexp::Regexp::FindStringIndex(re, test.text);
  auto _eo_call_7 = showI(_eo_call_6);
  auto _eo_call_8 = strings::NewReader(test.text);
  auto _eo_call_9 = regexp::Regexp::FindReaderIndex(re, _eo_call_8);
  auto _eo_call_10 = showI(_eo_call_9);
  fmt::Println(" FindIndex"s, _eo_call_5, _eo_call_7, _eo_call_10);
  auto _eo_call_11 = regexp::Regexp::FindAll(re, b, -1);
  auto _eo_call_12 = showBB(_eo_call_11);
  auto _eo_call_13 = regexp::Regexp::FindAllString(re, test.text, -1);
  auto _eo_call_14 = showS(_eo_call_13);
  fmt::Println(" FindAll"s, _eo_call_12, _eo_call_14);
  auto _eo_call_15 = regexp::Regexp::FindAllIndex(re, b, -1);
  auto _eo_call_16 = showII(_eo_call_15);
  auto _eo_call_17 = regexp::Regexp::FindAllStringIndex(re, test.text, -1);
  auto _eo_call_18 = showII(_eo_call_17);
  fmt::Println(" FindAllIndex"s, _eo_call_16, _eo_call_18);
  auto _eo_call_19 = regexp::Regexp::FindSubmatch(re, b);
  auto _eo_call_20 = showBB(_eo_call_19);
  auto _eo_call_21 = regexp::Regexp::FindStringSubmatch(re, test.text);
  auto _eo_call_22 = showS(_eo_call_21);
  fmt::Println(" FindSubmatch"s, _eo_call_20, _eo_call_22);
  auto _eo_call_23 = regexp::Regexp::FindSubmatchIndex(re, b);
  auto _eo_call_24 = showI(_eo_call_23);
  auto _eo_call_25 = regexp::Regexp::FindStringSubmatchIndex(re, test.text);
  auto _eo_call_26 = showI(_eo_call_25);
  auto _eo_call_27 = strings::NewReader(test.text);
  auto _eo_call_28 = regexp::Regexp::FindReaderSubmatchIndex(re, _eo_call_27);
  auto _eo_call_29 = showI(_eo_call_28);
  fmt::Println(" FindSubmatchIndex"s, _eo_call_24, _eo_call_26, _eo_call_29);
  auto _eo_call_30 = regexp::Regexp::FindAllSubmatch(re, b, -1);
  auto _eo_call_31 = showBBB(_eo_call_30);
  auto _eo_call_32 = regexp::Regexp::FindAllStringSubmatch(re, test.text, -1);
  auto _eo_call_33 = showSS(_eo_call_32);
  fmt::Println(" FindAllSubmatch"s, _eo_call_31, _eo_call_33);
  auto all = regexp::Regexp::FindAllStringSubmatchIndex(re, test.text, -1);
  auto _eo_call_34 = regexp::Regexp::FindAllSubmatchIndex(re, b, -1);
  auto _eo_call_35 = showII(_eo_call_34);
  auto _eo_call_36 = showII(all);
  auto _eo_call_37 = sameII(all, test.matches);
  fmt::Println(" FindAllSubmatchIndex"s, _eo_call_35, _eo_call_36, _eo_call_37);
  auto _eo_call_38 = regexp::Regexp::FindAll(re, b, 1);
  auto _eo_call_39 = showBB(_eo_call_38);
  auto _eo_call_40 = regexp::Regexp::FindAllString(re, test.text, 2);
  auto _eo_call_41 = showS(_eo_call_40);
  auto _eo_call_42 = regexp::Regexp::FindAllStringIndex(re, test.text, 0);
  auto _eo_call_43 = showII(_eo_call_42);
  fmt::Println(" FindAll 1"s, _eo_call_39, _eo_call_41, _eo_call_43);
  auto [m1, err] = regexp::MatchString(test.pat, test.text);
  auto [m2, err2] = regexp::Match(test.pat, b);
  auto [m3, err3] = regexp::MatchReader(test.pat, strings::NewReader(test.text));
  auto _eo_call_44 = regexp::Regexp::MatchString(re, test.text);
  auto _eo_call_45 = regexp::Regexp::Match(re, b);
  auto _eo_call_46 = strings::NewReader(test.text);
  auto _eo_call_47 = regexp::Regexp::MatchReader(re, _eo_call_46);
  auto _eo_call_48 = regexp::Regexp::Copy(re);
  auto _eo_call_49 = regexp::Regexp::MatchString(_eo_call_48, test.text);
  fmt::Println(" Match"s, _eo_call_44, _eo_call_45, _eo_call_47, _eo_call_49, m1, err, m2, err2, m3, err3);
}

void compileTests() {
  for (auto [_eo_range_key, expr] : eo::range(goodRe)) {
    auto [re, err] = regexp::Compile(expr);
    fmt::Println("good"s, fmt::Sprintf("%#q"s, expr), re, err);
  }
  for (auto [_eo_range_key, tc] : eo::range(badRe)) {
    auto [re, err] = regexp::Compile(tc.re);
    auto msg = err.Error();
    if (eo::len(msg) > 120) {
      msg = eo::substr(msg, 0, 120);
    }
    auto _eo_call_0 = err.Error();
    auto _eo_call_1 = strings::Contains(_eo_call_0, tc.err);
    auto _eo_call_2 = err.Error();
    fmt::Println("bad"s, eo::len(tc.re), re == nullptr, _eo_call_1, eo::len(_eo_call_2), msg);
    auto serr = New<ptr<syntax::Error_>>();
    if (errors::As(err, serr)) {
      fmt::Println("  syntax.Error"s, (*serr)->Code, eo::len((*serr)->Expr), (*serr)->Code == syntax::ErrLarge);
    }
    auto [re2, err2] = regexp::CompilePOSIX(tc.re);
    fmt::Println("  posix"s, re2 == nullptr, err2 != nullptr);
  }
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

void mustCompileTests() {
  for (auto [_eo_range_key, expr] : eo::range(slice<std::string>::of(
         {R"(a+b)"s, R"(()"s, "x\x{01}`"s, "\x{ff}"s, R"(a**)"s, R"([[:foo:]])"s, R"(\8)"s, "`(?P<n>"s}))) {
    fmt::Println(mustCompile(expr, false));
    fmt::Println(mustCompile(expr, true));
  }
}

auto wrap(std::string s) -> std::string {
  return "x"s + s + "y"s;
}

auto wrapBytes(slice<uint8_t> s) -> slice<uint8_t> {
  return eo::bytes_from_string(wrap(eo::string_from_bytes(s)));
}

void replaceTestsRun() {
  for (auto [_eo_range_key, tc] : eo::range(replaceTests)) {
    auto re = regexp::MustCompile(tc.pattern);
    auto actual = regexp::Regexp::ReplaceAllString(re, tc.input, tc.replacement);
    auto bytesActual =
      regexp::Regexp::ReplaceAll(re, eo::bytes_from_string(tc.input), eo::bytes_from_string(tc.replacement));
    auto literal = regexp::Regexp::ReplaceAllLiteralString(re, tc.input, tc.replacement);
    auto bytesLiteral =
      regexp::Regexp::ReplaceAllLiteral(re, eo::bytes_from_string(tc.input), eo::bytes_from_string(tc.replacement));
    auto _eo_call_0 = showB(bytesActual);
    auto _eo_call_1 = showB(bytesLiteral);
    fmt::Printf("replace %q %q %q: %q %v %s %q %s\n"s,
      tc.pattern,
      tc.replacement,
      tc.input,
      actual,
      actual == tc.output,
      _eo_call_0,
      literal,
      _eo_call_1);
  }
  for (auto [_eo_range_key, tc] : eo::range(replaceLiteralTests)) {
    auto re = regexp::MustCompile(tc.pattern);
    auto actual = regexp::Regexp::ReplaceAllLiteralString(re, tc.input, tc.replacement);
    auto bytesActual =
      regexp::Regexp::ReplaceAllLiteral(re, eo::bytes_from_string(tc.input), eo::bytes_from_string(tc.replacement));
    fmt::Printf("literal %q %q %q: %q %v %s\n"s,
      tc.pattern,
      tc.replacement,
      tc.input,
      actual,
      actual == tc.output,
      showB(bytesActual));
  }
  for (auto [_eo_range_key, tc] : eo::range(replaceFuncTests)) {
    auto re = regexp::MustCompile(tc.pattern);
    auto actual = regexp::Regexp::ReplaceAllStringFunc(re, tc.input, tc.replacement);
    auto bytesActual = regexp::Regexp::ReplaceAllFunc(re, eo::bytes_from_string(tc.input), wrapBytes);
    fmt::Printf("func %q %q: %q %v %s\n"s, tc.pattern, tc.input, actual, actual == tc.output, showB(bytesActual));
  }
  // ReplaceAll of nil and empty inputs, and a replacement function that changes its argument.
  auto re = regexp::MustCompile(R"(a*)"s);
  auto _eo_call_2 = regexp::Regexp::ReplaceAll(re, nullptr, nullptr);
  auto _eo_call_3 = showB(_eo_call_2);
  auto _eo_call_4 = regexp::Regexp::ReplaceAll(re, slice<uint8_t>::of({}), nullptr);
  auto _eo_call_5 = showB(_eo_call_4);
  auto _eo_call_6 = regexp::MustCompile(R"(b)"s);
  auto _eo_call_7 = regexp::Regexp::ReplaceAll(_eo_call_6, nullptr, eo::bytes_from_string("x"s));
  auto _eo_call_8 = showB(_eo_call_7);
  auto _eo_call_9 = regexp::MustCompile(R"(b)"s);
  auto _eo_call_10 = regexp::Regexp::ReplaceAllLiteral(_eo_call_9, slice<uint8_t>::of({}), nullptr);
  auto _eo_call_11 = showB(_eo_call_10);
  fmt::Println(_eo_call_3, _eo_call_5, _eo_call_8, _eo_call_11);
  auto src = eo::bytes_from_string("xaxaax"s);
  auto out = regexp::Regexp::ReplaceAllFunc(re, src, [=](slice<uint8_t> m) mutable -> slice<uint8_t> {
    if (eo::len(m) > 0) {
      eo::at(m, 0) = 65;
    }
    return eo::append(m, {33});
  });
  auto _eo_call_12 = showB(out);
  auto _eo_call_13 = showB(src);
  fmt::Println(_eo_call_12, _eo_call_13);
}

void metaTestsRun() {
  for (auto [_eo_range_key, tc] : eo::range(metaTests)) {
    auto quoted = regexp::QuoteMeta(tc.pattern);
    auto replaced = ""s;
    if (tc.pattern != ""s) {
      auto re = regexp::MustCompile(quoted);
      replaced = regexp::Regexp::ReplaceAllString(re, "abc"s + tc.pattern + "def"s, "xyz"s);
    }
    fmt::Printf("meta %#q %#q %v %q\n"s, tc.pattern, quoted, quoted == tc.output, replaced);
  }
  for (auto [_eo_range_key, tc] : eo::range(eo::append_slice(metaTests, literalPrefixTests))) {
    auto re = regexp::MustCompile(tc.pattern);
    auto [str, complete] = regexp::Regexp::LiteralPrefix(re);
    auto posix = regexp::MustCompilePOSIX(regexp::QuoteMeta(tc.pattern));
    auto [pstr, pcomplete] = regexp::Regexp::LiteralPrefix(posix);
    fmt::Printf("prefix %#q %q %v %v %q %v\n"s,
      tc.pattern,
      str,
      complete,
      str == tc.literal && complete == tc.isLiteral,
      pstr,
      pcomplete);
  }
}

void subexpRun() {
  for (auto [_eo_range_key, c] : eo::range(subexpCases)) {
    auto re = regexp::MustCompile(c.input);
    auto _eo_call_0 = regexp::Regexp::NumSubexp(re);
    auto _eo_call_1 = regexp::Regexp::NumSubexp(re);
    auto _eo_call_2 = regexp::Regexp::SubexpNames(re);
    fmt::Printf("subexp %#q %d %v %q"s, c.input, _eo_call_0, _eo_call_1 == c.num, _eo_call_2);
    for (auto [_eo_range_key, subexp] : eo::range(c.indices)) {
      auto index = regexp::Regexp::SubexpIndex(re, subexp.name);
      fmt::Printf(" %q=%d/%v"s, subexp.name, index, index == subexp.index);
    }
    fmt::Println();
  }
}

void splitRun() {
  for (auto [i, test] : eo::range(splitTests)) {
    auto re = regexp::MustCompile(test.r);
    auto split = regexp::Regexp::Split(re, test.s, test.n);
    auto same = eo::len(split) == eo::len(test.out) && (split == nullptr) == (test.out == nullptr);
    for (auto k = int64_t{0}; same && k < eo::len(split); k++) {
      same = eo::at(split, k) == eo::at(test.out, k);
    }
    fmt::Printf("split %d %q %q %d: %s %v\n"s, i, test.s, test.r, test.n, showS(split), same);
  }
}

// Expand and ExpandString, from example_test.go.
void expandRun() {
  auto content = eo::bytes_from_string(R"(
	# comment line
	option1: value1
	option2: value2

	# another comment line
	option3: value3
)"s);
  auto pattern = regexp::MustCompile(R"((?m)(?P<key>\w+):\s+(?P<value>\w+)$)"s);
  auto tmpl = eo::bytes_from_string("$key=$value\n"s);
  slice<uint8_t> result;
  for (auto [_eo_range_key, submatches] : eo::range(regexp::Regexp::FindAllSubmatchIndex(pattern, content, -1))) {
    result = regexp::Regexp::Expand(pattern, result, tmpl, content, submatches);
  }
  fmt::Print(eo::string_from_bytes(result));
  slice<uint8_t> sresult;
  auto scontent = eo::string_from_bytes(content);
  for (auto [_eo_range_key, submatches] :
    eo::range(regexp::Regexp::FindAllStringSubmatchIndex(pattern, scontent, -1))) {
    sresult = regexp::Regexp::ExpandString(pattern, sresult, "${key}=${value};$1$$$9${"s, scontent, submatches);
  }
  fmt::Println(eo::string_from_bytes(sresult));
  auto _eo_call_0 = regexp::Regexp::ExpandString(pattern, nullptr, ""s, ""s, nullptr);
  auto _eo_call_1 = showB(_eo_call_0);
  auto _eo_call_2 = regexp::Regexp::ExpandString(pattern, slice<uint8_t>::of({}), "x$0"s, ""s, nullptr);
  auto _eo_call_3 = showB(_eo_call_2);
  fmt::Println(_eo_call_1, _eo_call_3);
}

void miscRun() {
  // fmt prints a *Regexp by its String method.
  auto re = regexp::MustCompile(R"(a(b|c)*d)"s);
  fmt::Println(re);
  fmt::Printf("%v %s %q %T\n"s, re, re, re, re);

  // TestLongest
  re = regexp::MustCompile(R"(a(|b))"s);
  fmt::Println(regexp::Regexp::FindString(re, "ab"s));
  regexp::Regexp::Longest(re);
  fmt::Println(regexp::Regexp::FindString(re, "ab"s));

  // Copy keeps the setting of Longest apart.
  auto re2 = regexp::MustCompile(R"(a+?)"s);
  auto re3 = regexp::Regexp::Copy(re2);
  regexp::Regexp::Longest(re3);
  auto _eo_call_0 = regexp::Regexp::FindString(re2, "aaa"s);
  auto _eo_call_1 = regexp::Regexp::FindString(re3, "aaa"s);
  auto _eo_call_2 = regexp::Regexp::String(re2);
  auto _eo_call_3 = regexp::Regexp::String(re3);
  fmt::Println(_eo_call_0, _eo_call_1, _eo_call_2 == _eo_call_3);

  // TestParseAndCompile
  for (auto [_eo_range_key, flags] : eo::range(slice<syntax::Flags>::of({syntax::Flags{212}, syntax::Flags{196}}))) {
    auto [parsed, err] = syntax::Parse("a$"s, flags);
    fmt::Println(parsed, err);
    ptr<regexp::Regexp> re{};
    std::tie(re, err) = regexp::Compile(syntax::Regexp::String(parsed));
    fmt::Println(re, err, regexp::Regexp::MatchString(re, "a\nb"s));
  }

  // TestSwitchBacktrack: the NFA and then the backtracker on one machine.
  re = regexp::MustCompile(R"(a|b)"s);
  auto longText = eo::make_slice<uint8_t>(262145);
  auto _eo_call_4 = regexp::Regexp::Match(re, longText);
  auto _eo_call_5 = regexp::Regexp::Match(re, eo::subslice(longText, 0, 1));
  fmt::Println(_eo_call_4, _eo_call_5);
  eo::at(longText, eo::len(longText) - 1) = 98;
  auto _eo_call_6 = regexp::Regexp::FindIndex(re, longText);
  auto _eo_call_7 = regexp::Regexp::FindIndex(re, eo::subslice(longText, 0, 1));
  fmt::Println(_eo_call_6, _eo_call_7);

  // TestProgramTooLongForBacktrack
  auto longRegex = regexp::MustCompile(
    R"((one|two|three|four|five|six|seven|eight|nine|ten|eleven|twelve|thirteen|fourteen|fifteen|sixteen|seventeen|eighteen|nineteen|twenty|twentyone|twentytwo|twentythree|twentyfour|twentyfive|twentysix|twentyseven|twentyeight|twentynine|thirty|thirtyone|thirtytwo|thirtythree|thirtyfour|thirtyfive|thirtysix|thirtyseven|thirtyeight|thirtynine|forty|fortyone|fortytwo|fortythree|fortyfour|fortyfive|fortysix|fortyseven|fortyeight|fortynine|fifty|fiftyone|fiftytwo|fiftythree|fiftyfour|fiftyfive|fiftysix|fiftyseven|fiftyeight|fiftynine|sixty|sixtyone|sixtytwo|sixtythree|sixtyfour|sixtyfive|sixtysix|sixtyseven|sixtyeight|sixtynine|seventy|seventyone|seventytwo|seventythree|seventyfour|seventyfive|seventysix|seventyseven|seventyeight|seventynine|eighty|eightyone|eightytwo|eightythree|eightyfour|eightyfive|eightysix|eightyseven|eightyeight|eightynine|ninety|ninetyone|ninetytwo|ninetythree|ninetyfour|ninetyfive|ninetysix|ninetyseven|ninetyeight|ninetynine|onehundred))"s);
  auto _eo_call_8 = regexp::Regexp::MatchString(longRegex, "two"s);
  auto _eo_call_9 = regexp::Regexp::MatchString(longRegex, "xxx"s);
  auto _eo_call_10 = regexp::Regexp::FindStringSubmatchIndex(longRegex, "a ninetynine"s);
  fmt::Println(_eo_call_8, _eo_call_9, _eo_call_10);

  // TestUnmarshalText
  auto unmarshaled = New<regexp::Regexp>();
  for (auto [_eo_range_key, expr] : eo::range(goodRe)) {
    auto re = regexp::MustCompile(expr);
    auto [marshaled, err] = regexp::Regexp::MarshalText(re);
    auto err2 = regexp::Regexp::UnmarshalText(unmarshaled, marshaled);
    auto buf = eo::make_slice<uint8_t>(4, 32);
    auto [marshalAppend, err3] = regexp::Regexp::AppendText(re, buf);
    auto _eo_call_11 = regexp::Regexp::String(unmarshaled);
    fmt::Printf("marshal %q %v %v %q %v %q\n"s,
      marshaled,
      err,
      err2,
      _eo_call_11,
      err3,
      eo::subslice(marshalAppend, 4));
  }
  auto err = regexp::Regexp::UnmarshalText(unmarshaled, eo::bytes_from_string(R"(\)"s));
  fmt::Println(err, unmarshaled);

  // Onepass, backtracking, and the NFA on anchored and unanchored patterns.
  for (auto [_eo_range_key, expr] : eo::range(slice<std::string>::of({R"(^abc)"s,
         R"(^(?:a|b)c$)"s,
         R"(^x(\d+)y$)"s,
         R"(^.bc(d|e)*$)"s,
         R"(.bc(d|e)*$)"s,
         R"((?i)^ǅ+$)"s,
         R"(^(?:(a)|b)*$)"s}))) {
    auto re = regexp::MustCompile(expr);
    for (auto [_eo_range_key, s] :
      eo::range(slice<std::string>::of({"abc"s, "bc"s, "x123y"s, "abcddeed"s, "zbcdde"s, "ǄǅǆDž"s, "abab"s}))) {
      auto _eo_call_12 = regexp::Regexp::FindStringSubmatchIndex(re, s);
      auto _eo_call_13 = strings::NewReader(s);
      auto _eo_call_14 = regexp::Regexp::FindReaderSubmatchIndex(re, _eo_call_13);
      fmt::Print(_eo_call_12, _eo_call_14, " "s);
    }
    fmt::Println();
  }
}

// Concurrent use of one Regexp, whose machines come from shared pools.
auto concurrentRun() -> func<> {
  auto re = regexp::MustCompile(R"((\w+)@(\w+)\.com)"s);
  auto results = eo::make_slice<int64_t>(8);
  auto wg = New<sync::WaitGroup>();
  for (auto g = int64_t{0}; g < 8; g++) {
    wg->Add(1);
    go([=]() mutable -> func<> {
      eo_defer_scope;
      try {
        auto _eo_defer_receiver_0 = wg;
        eo_defer([=] { _eo_defer_receiver_0->Done(); });
        auto n = int64_t{0};
        for (auto i = int64_t{0}; i < 300; i++) {
          auto s = fmt::Sprintf("x%d@y%d.com and z@w.org %d"s, i, g, i * g);
          auto _eo_call_0 = regexp::Regexp::FindAllStringSubmatchIndex(re, s, -1);
          auto _eo_call_1 = regexp::Regexp::FindStringSubmatch(re, s);
          n += eo::len(_eo_call_0) + eo::len(_eo_call_1);
        }
        eo::at(results, g) = n;
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
      co_return;
    });
  }
  co_await wg->Wait();
  fmt::Println("concurrent"s, results);
}

// dump prints a string representation of the regexp showing the structure explicitly.
auto dump(ptr<syntax::Regexp> re) -> std::string {
  strings::Builder b;
  dumpRegexp(ref(b), re);
  return b.String();
}

// dumpRegexp writes an encoding of the syntax tree for the regexp re to b.
void dumpRegexp(ptr<strings::Builder> b, ptr<syntax::Regexp> re) {
  if (int64_t(re->Op) >= eo::len(opNames) || eo::at(opNames, uint8_t(re->Op)) == ""s) {
    b->WriteString(fmt::Sprintf("op%d"s, re->Op));
  } else {
    if (auto _eo_switch = re->Op; _eo_switch == syntax::OpStar || _eo_switch == syntax::OpPlus ||
        _eo_switch == syntax::OpQuest || _eo_switch == syntax::OpRepeat) {
      if ((re->Flags & syntax::NonGreedy) != syntax::Flags{0}) {
        b->WriteByte(110);
      }
      b->WriteString(eo::at(opNames, uint8_t(re->Op)));
    } else if (_eo_switch == syntax::OpLiteral) {
      if (eo::len(re->Rune) > 1) {
        b->WriteString("str"s);
      } else {
        b->WriteString("lit"s);
      }
      if ((re->Flags & syntax::FoldCase) != syntax::Flags{0}) {
        for (auto [_eo_range_key, r] : eo::range(re->Rune)) {
          if (unicode::SimpleFold(r) != r) {
            b->WriteString("fold"s);
            break;
          }
        }
      }
    } else {
      b->WriteString(eo::at(opNames, uint8_t(re->Op)));
    }
  }
  b->WriteByte(123);
  if (auto _eo_switch = re->Op; _eo_switch == syntax::OpEndText) {
    if ((re->Flags & syntax::WasDollar) == syntax::Flags{0}) {
      b->WriteString(R"(\z)"s);
    }
  } else if (_eo_switch == syntax::OpLiteral) {
    for (auto [_eo_range_key, r] : eo::range(re->Rune)) {
      b->WriteRune(r);
    }
  } else if (_eo_switch == syntax::OpConcat || _eo_switch == syntax::OpAlternate) {
    for (auto [_eo_range_key, sub] : eo::range(re->Sub)) {
      dumpRegexp(b, sub);
    }
  } else if (_eo_switch == syntax::OpStar || _eo_switch == syntax::OpPlus || _eo_switch == syntax::OpQuest) {
    dumpRegexp(b, eo::at(re->Sub, 0));
  } else if (_eo_switch == syntax::OpRepeat) {
    b->WriteString(fmt::Sprintf("%d,%d "s, re->Min, re->Max));
    dumpRegexp(b, eo::at(re->Sub, 0));
  } else if (_eo_switch == syntax::OpCapture) {
    if (re->Name != ""s) {
      b->WriteString(re->Name);
      b->WriteByte(58);
    }
    dumpRegexp(b, eo::at(re->Sub, 0));
  } else if (_eo_switch == syntax::OpCharClass) {
    auto sep = ""s;
    for (auto i = int64_t{0}; i < eo::len(re->Rune); i += 2) {
      b->WriteString(sep);
      sep = " "s;
      auto lo = eo::at(re->Rune, i);
      auto hi = eo::at(re->Rune, i + 1);
      if (lo == hi) {
        b->WriteString(fmt::Sprintf("%#x"s, lo));
      } else {
        b->WriteString(fmt::Sprintf("%#x-%#x"s, lo, hi));
      }
    }
  }
  b->WriteByte(125);
}

auto mkCharClass(fn<bool(int32_t)> f) -> std::string {
  auto re = New<syntax::Regexp>(syntax::Regexp{.Op = syntax::OpCharClass});
  auto lo = int32_t{-1};
  for (auto i = int32_t{0}; i <= unicode::MaxRune; i++) {
    if (f(i)) {
      if (lo < 0) {
        lo = i;
      }
    } else {
      if (lo >= 0) {
        re->Rune = eo::append(re->Rune, {lo, i - 1});
        lo = -1;
      }
    }
  }
  if (lo >= 0) {
    re->Rune = eo::append(re->Rune, {lo, unicode::MaxRune});
  }
  return dump(re);
}

auto isUpperFold(int32_t r) -> bool {
  if (unicode::IsUpper(r)) {
    return true;
  }
  auto c = unicode::SimpleFold(r);
  while (c != r) {
    if (unicode::IsUpper(c)) {
      return true;
    }
    c = unicode::SimpleFold(c);
  }
  return false;
}

void testParseDump(std::string name, slice<parseTest> tests, syntax::Flags flags) {
  for (auto [_eo_range_key, tt] : eo::range(tests)) {
    auto [re, err] = syntax::Parse(tt.Regexp, flags);
    if (err != nullptr) {
      fmt::Printf("%s %#q: %v\n"s, name, tt.Regexp, err);
      continue;
    }
    auto d = dump(re);
    if (eo::len(tt.Regexp) > 100) {
      auto _eo_call_0 = syntax::Regexp::MaxCap(re);
      auto _eo_call_1 = syntax::Regexp::CapNames(re);
      fmt::Printf("%s len %d: %d %v %d %d\n"s,
        name,
        eo::len(tt.Regexp),
        eo::len(d),
        d == tt.Dump || tt.Dump == ""s,
        _eo_call_0,
        eo::len(_eo_call_1));
      continue;
    }
    auto s = syntax::Regexp::String(re);
    ptr<syntax::Regexp> nre{};
    std::tie(nre, err) = syntax::Parse(s, flags);
    auto same = err == nullptr && dump(nre) == d && syntax::Regexp::String(nre) == s && syntax::Regexp::Equal(nre, re);
    fmt::Printf("%s %#q: %s %v %#q %v %v\n"s,
      name,
      tt.Regexp,
      d,
      d == tt.Dump || tt.Dump == ""s,
      s,
      same,
      syntax::Regexp::String(syntax::Regexp::Simplify(re)));
  }
}

auto showErr(error err) -> std::string {
  if (err == nullptr) {
    return "<nil>"s;
  }
  auto serr = New<ptr<syntax::Error_>>();
  if (!errors::As(err, serr)) {
    return "not a *syntax.Error"s;
  }
  auto expr = (*serr)->Expr;
  if (eo::len(expr) > 40) {
    expr = fmt::Sprintf("%s...(%d)"s, eo::substr(expr, 0, 40), eo::len(expr));
  }
  return fmt::Sprintf("%q %q"s, syntax::ErrorCode::String((*serr)->Code), expr);
}

void parseInvalidRun() {
  for (auto [_eo_range_key, regexp] : eo::range(invalidRegexps)) {
    auto err = std::get<1>(syntax::Parse(regexp, syntax::Perl));
    auto err2 = std::get<1>(syntax::Parse(regexp, syntax::POSIX));
    auto _eo_call_0 = showErr(err);
    auto _eo_call_1 = showErr(err2);
    fmt::Println("invalid"s, _eo_call_0, _eo_call_1);
  }
  for (auto [_eo_range_key, regexp] : eo::range(onlyPerl)) {
    auto err = std::get<1>(syntax::Parse(regexp, syntax::Perl));
    auto err2 = std::get<1>(syntax::Parse(regexp, syntax::POSIX));
    auto _eo_call_2 = showErr(err);
    auto _eo_call_3 = showErr(err2);
    fmt::Println("onlyPerl"s, _eo_call_2, _eo_call_3);
  }
  for (auto [_eo_range_key, regexp] : eo::range(onlyPOSIX)) {
    auto err = std::get<1>(syntax::Parse(regexp, syntax::Perl));
    auto err2 = std::get<1>(syntax::Parse(regexp, syntax::POSIX));
    auto _eo_call_4 = showErr(err);
    auto _eo_call_5 = showErr(err2);
    fmt::Println("onlyPOSIX"s, _eo_call_4, _eo_call_5);
  }
}

void syntaxRun() {
  testParseDump("parse"s, parseTests, testFlags);
  testParseDump("foldcase"s, foldcaseTests, syntax::FoldCase);
  testParseDump("literal"s, literalTests, syntax::Literal);
  testParseDump("matchnl"s, matchnlTests, syntax::MatchNL);
  testParseDump("nomatchnl"s, nomatchnlTests, syntax::Flags{0});
  parseInvalidRun();
  for (auto [_eo_range_key, tt] : eo::range(stringTests)) {
    auto [re, err] = syntax::Parse(tt.re, syntax::Perl);
    auto out = syntax::Regexp::String(re);
    fmt::Printf("string %#q %#q %v %v\n"s, tt.re, out, out == tt.out, err);
  }
  // String escapes a - at either end of a range, and folding reaches the last code point that folds.
  for (auto [_eo_range_key, expr] : eo::range(slice<std::string>::of({R"([!--])"s,
         R"([--/])"s,
         R"([+--])"s,
         R"([-])"s,
         R"([^-])"s,
         R"([^!--])"s,
         R"([^--/])"s,
         R"([a-])"s,
         R"((?i)[\x{1e943}])"s,
         R"((?i)\x{1e921})"s}))) {
    auto [re, err] = syntax::Parse(expr, syntax::Perl);
    auto _eo_call_0 = syntax::Regexp::String(re);
    auto _eo_call_1 = dump(re);
    fmt::Printf("class %#q %#q %v %s\n"s, expr, _eo_call_0, err, _eo_call_1);
  }
  for (auto [_eo_range_key, tt] : eo::range(simplifyTests)) {
    auto [re, err] = syntax::Parse(tt.Regexp, syntax::Flags{204});
    auto s = syntax::Regexp::String(syntax::Regexp::Simplify(re));
    fmt::Printf("simplify %#q %#q %v %v\n"s, tt.Regexp, s, s == tt.Simple, err);
  }
  for (auto [_eo_range_key, expr] : eo::range(progTests)) {
    auto re = std::get<0>(syntax::Parse(expr, syntax::Perl));
    auto [p, err] = syntax::Compile(syntax::Regexp::Simplify(re));
    auto [prefix, complete] = syntax::Prog::Prefix(p);
    auto _eo_call_2 = syntax::Prog::StartCond(p);
    auto _eo_call_3 = syntax::Prog::String(p);
    fmt::Printf("prog %#q %v %q %v %d %d\n%s"s, expr, err, prefix, complete, _eo_call_2, p->NumCap, _eo_call_3);
    for (auto i : eo::range(eo::len(p->Inst))) {
      auto inst = ptr(p->Inst, &eo::at(p->Inst, i));
      if (inst->Op == syntax::InstRune || inst->Op == syntax::InstRune1) {
        auto _eo_call_4 = syntax::Inst::String(inst);
        auto _eo_call_5 = syntax::Inst::MatchRune(inst, 97);
        auto _eo_call_6 = syntax::Inst::MatchRunePos(inst, 107);
        auto _eo_call_7 = syntax::Inst::MatchRunePos(inst, 8490);
        auto _eo_call_8 = syntax::Inst::MatchRune(inst, 26085);
        fmt::Print(" "s, _eo_call_4, ":"s, _eo_call_5, _eo_call_6, _eo_call_7, _eo_call_8);
      }
      if (inst->Op == syntax::InstEmptyWidth) {
        auto _eo_call_9 = syntax::Inst::MatchEmptyWidth(inst, -1, 120);
        auto _eo_call_10 = syntax::Inst::MatchEmptyWidth(inst, 120, 32);
        auto _eo_call_11 = syntax::Inst::MatchEmptyWidth(inst, 120, 121);
        auto _eo_call_12 = syntax::Inst::MatchEmptyWidth(inst, 10, -1);
        fmt::Print(" "s, inst, ":"s, _eo_call_9, _eo_call_10, _eo_call_11, _eo_call_12);
      }
    }
    fmt::Println();
  }
  for (auto op = syntax::Op{0}; op <= syntax::Op{20}; op++) {
    fmt::Print(op, " "s);
  }
  fmt::Println(syntax::Op{128}, syntax::Op{200});
  for (auto op = syntax::InstOp{0}; op <= syntax::InstOp{11}; op++) {
    fmt::Printf("%v|%s|%d "s, op, syntax::InstOp::String(op), op);
  }
  fmt::Println();
  auto runes = slice<int32_t>::of({-1, 97, 90, 48, 95, 32, 10, 233, 26085});
  for (auto [_eo_range_key, r1] : eo::range(runes)) {
    for (auto [_eo_range_key, r2] : eo::range(runes)) {
      fmt::Print(syntax::EmptyOpContext(r1, r2), " "s);
    }
    fmt::Println(syntax::IsWordChar(r1));
  }
  auto re = std::get<0>(syntax::Parse(R"((a)(?P<x>b(c))|(?P<y>d))"s, syntax::Perl));
  auto re2 = std::get<0>(syntax::Parse(R"((a)(?P<x>b(c))|(?P<y>d))"s, syntax::Perl));
  auto re3 = std::get<0>(syntax::Parse(R"((a)(?P<x>b(c))|(?P<z>d))"s, syntax::Perl));
  auto _eo_call_13 = syntax::Regexp::CapNames(re);
  auto _eo_call_14 = syntax::Regexp::MaxCap(re);
  auto _eo_call_15 = syntax::Regexp::Equal(re, re2);
  auto _eo_call_16 = syntax::Regexp::Equal(re, re3);
  auto _eo_call_17 = syntax::Regexp::Equal(re, nullptr);
  fmt::Printf("%q %d %v %v %v\n"s, _eo_call_13, _eo_call_14, _eo_call_15, _eo_call_16, _eo_call_17);
  fmt::Println(re,
    re->Op,
    re->Flags,
    eo::len(re->Sub),
    eo::at(re->Sub, 0)->Op,
    eo::at(eo::at(re->Sub, 0)->Sub, 1)->Name,
    eo::at(eo::at(re->Sub, 0)->Sub, 1)->Cap);
  auto err = std::get<1>(syntax::Parse(R"(a{2,1})"s, syntax::Perl));
  fmt::Println(err);
  fmt::Println(syntax::ErrMissingBracket,
    syntax::ErrorCode::String(syntax::ErrLarge),
    syntax::Perl,
    syntax::POSIX,
    syntax::MatchNL);
}

func<> eo_main() {
  for (auto [_eo_range_key, test] : eo::range(findTests)) {
    runFindTest(test);
  }
  compileTests();
  mustCompileTests();
  replaceTestsRun();
  metaTestsRun();
  subexpRun();
  splitRun();
  expandRun();
  miscRun();
  co_await concurrentRun();
  syntaxRun();
  co_return;
}

func<> eo_init() {
  auto _eo_call_0 = build(1, slice<int64_t>::of({0, 0}));
  auto _eo_call_1 = build(1, slice<int64_t>::of({0, 7}));
  auto _eo_call_2 = build(1, slice<int64_t>::of({1, 4}));
  auto _eo_call_3 = build(1, slice<int64_t>::of({0, 6}));
  auto _eo_call_4 = build(1, slice<int64_t>::of({0, 1}));
  auto _eo_call_5 = build(1, slice<int64_t>::of({1, 2}));
  auto _eo_call_6 = build(1, slice<int64_t>::of({0, 1}));
  auto _eo_call_7 = build(1, slice<int64_t>::of({0, 6}));
  auto _eo_call_8 = build(1, slice<int64_t>::of({0, 0}));
  auto _eo_call_9 = build(1, slice<int64_t>::of({5, 5}));
  auto _eo_call_10 = build(1, slice<int64_t>::of({0, 4}));
  auto _eo_call_11 = build(1, slice<int64_t>::of({1, 4}));
  auto _eo_call_12 = build(3, slice<int64_t>::of({0, 0, 1, 4, 5, 5}));
  auto _eo_call_13 = build(1, slice<int64_t>::of({0, 4}));
  auto _eo_call_14 = build(1, slice<int64_t>::of({2, 6}));
  auto _eo_call_15 = build(2, slice<int64_t>::of({0, 4, 6, 7}));
  auto _eo_call_16 = build(1, slice<int64_t>::of({0, 4}));
  auto _eo_call_17 = build(1, slice<int64_t>::of({0, 18}));
  auto _eo_call_18 = build(1, slice<int64_t>::of({0, 9}));
  auto _eo_call_19 = build(1, slice<int64_t>::of({0, 18}));
  auto _eo_call_20 = build(1, slice<int64_t>::of({0, 0, 0, 0}));
  auto _eo_call_21 = build(1, slice<int64_t>::of({0, 1, 0, 1}));
  auto _eo_call_22 = build(1, slice<int64_t>::of({0, 4, 0, 3, 3, 4}));
  auto _eo_call_23 = build(1, slice<int64_t>::of({0, 0, 0, 0}));
  auto _eo_call_24 = build(1, slice<int64_t>::of({0, 4, 0, 4}));
  auto _eo_call_25 = build(1, slice<int64_t>::of({0, 4, 0, 2, 2, 4}));
  auto _eo_call_26 = build(1, slice<int64_t>::of({0, 4, 0, 4, 0, 3, 3, 4}));
  auto _eo_call_27 = build(1, slice<int64_t>::of({0, 4, 0, 4, 2, 3, 3, 4}));
  auto _eo_call_28 = build(1, slice<int64_t>::of({0, 4, 0, 4, 0, 3, 2, 3, 3, 4}));
  auto _eo_call_29 = build(1, slice<int64_t>::of({0, 6}));
  auto _eo_call_30 = build(1, slice<int64_t>::of({0, 6}));
  auto _eo_call_31 = build(1, slice<int64_t>::of({0, 4, 2, 2, -1, -1}));
  auto _eo_call_32 = build(1, slice<int64_t>::of({0, 2, 0, 2}));
  auto _eo_call_33 = build(1, slice<int64_t>::of({0, 1}));
  auto _eo_call_34 = build(1, slice<int64_t>::of({4, 5}));
  auto _eo_call_35 = build(3, slice<int64_t>::of({0, 1, 1, 2, 2, 3}));
  auto _eo_call_36 = build(3, slice<int64_t>::of({0, 1, 0, 1, 1, 2, 1, 2, 2, 3, 2, 3}));
  auto _eo_call_37 = build(2, slice<int64_t>::of({0, 2, 1, 2, 2, 4, 3, 4}));
  auto _eo_call_38 = build(3, slice<int64_t>::of({0, 3, 3, 4, 4, 6}));
  auto _eo_call_39 = build(3, slice<int64_t>::of({0, 3, 1, 3, 3, 4, 4, 4, 4, 6, 5, 6}));
  auto _eo_call_40 = build(1, slice<int64_t>::of({1, 3}));
  auto _eo_call_41 = build(1, slice<int64_t>::of({5, 9}));
  auto _eo_call_42 = build(1, slice<int64_t>::of({5, 9, 7, 8}));
  auto _eo_call_43 = build(1, slice<int64_t>::of({1, 3}));
  auto _eo_call_44 = build(1, slice<int64_t>::of({3, 5}));
  auto _eo_call_45 = build(1, slice<int64_t>::of({1, 1, -1, -1}));
  auto _eo_call_46 = build(1, slice<int64_t>::of({0, 2}));
  auto _eo_call_47 = build(1, slice<int64_t>::of({0, 1}));
  auto _eo_call_48 = build(1, slice<int64_t>::of({0, 0, -1, -1}));
  auto _eo_call_49 = build(1, slice<int64_t>::of({0, 1}));
  auto _eo_call_50 = build(2, slice<int64_t>::of({0, 0, 1, 1}));
  auto _eo_call_51 = build(2, slice<int64_t>::of({0, 0, 2, 2}));
  auto _eo_call_52 = build(4, slice<int64_t>::of({0, 0, 1, 1, 2, 2, 3, 3}));
  auto _eo_call_53 = build(4, slice<int64_t>::of({0, 0, 2, 2, 3, 3, 5, 5}));
  auto _eo_call_54 = build(1, slice<int64_t>::of({1, 1}));
  auto _eo_call_55 = build(2, slice<int64_t>::of({1, 1, 4, 4}));
  auto _eo_call_56 = build(3, slice<int64_t>::of({0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2}));
  auto _eo_call_57 = build(1, slice<int64_t>::of({0, 2}));
  auto _eo_call_58 = build(1, slice<int64_t>::of({0, 2}));
  auto _eo_call_59 = build(1, slice<int64_t>::of({0, 31}));
  auto _eo_call_60 = build(1, slice<int64_t>::of({0, 31}));
  auto _eo_call_61 = build(1, slice<int64_t>::of({0, 1}));
  auto _eo_call_62 = build(1, slice<int64_t>::of({0, 1}));
  auto _eo_call_63 = build(1, slice<int64_t>::of({0, 1}));
  auto _eo_call_64 = build(1, slice<int64_t>::of({5, 6}));
  auto _eo_call_65 = build(1, slice<int64_t>::of({0, 11}));
  auto _eo_call_66 = build(1, slice<int64_t>::of({0, 1}));
  auto _eo_call_67 = build(1, slice<int64_t>::of({0, 1}));
  auto _eo_call_68 = build(1, slice<int64_t>::of({0, 1}));
  auto _eo_call_69 = build(36,
    slice<int64_t>::of({0,
      1,
      1,
      2,
      2,
      3,
      3,
      4,
      4,
      5,
      5,
      6,
      6,
      7,
      7,
      8,
      8,
      9,
      9,
      10,
      10,
      11,
      11,
      12,
      12,
      13,
      13,
      14,
      14,
      15,
      15,
      16,
      16,
      17,
      17,
      18,
      18,
      19,
      19,
      20,
      20,
      21,
      21,
      22,
      22,
      23,
      23,
      24,
      24,
      25,
      25,
      26,
      26,
      27,
      27,
      28,
      28,
      29,
      29,
      30,
      30,
      31,
      31,
      32,
      32,
      33,
      33,
      34,
      34,
      35,
      35,
      36}));
  findTests = slice<FindTest>::of({FindTest{R"()"s, R"()"s, _eo_call_0},
    FindTest{R"(^abcdefg)"s, "abcdefg"s, _eo_call_1},
    FindTest{R"(a+)"s, "baaab"s, _eo_call_2},
    FindTest{"abcd.."s, "abcdef"s, _eo_call_3},
    FindTest{R"(a)"s, "a"s, _eo_call_4},
    FindTest{R"(x)"s, "y"s, nullptr},
    FindTest{R"(b)"s, "abc"s, _eo_call_5},
    FindTest{R"(.)"s, "a"s, _eo_call_6},
    FindTest{R"(.*)"s, "abcdef"s, _eo_call_7},
    FindTest{R"(^)"s, "abcde"s, _eo_call_8},
    FindTest{R"($)"s, "abcde"s, _eo_call_9},
    FindTest{R"(^abcd$)"s, "abcd"s, _eo_call_10},
    FindTest{R"(^bcd')"s, "abcdef"s, nullptr},
    FindTest{R"(^abcd$)"s, "abcde"s, nullptr},
    FindTest{R"(a+)"s, "baaab"s, _eo_call_11},
    FindTest{R"(a*)"s, "baaab"s, _eo_call_12},
    FindTest{R"([a-z]+)"s, "abcd"s, _eo_call_13},
    FindTest{R"([^a-z]+)"s, "ab1234cd"s, _eo_call_14},
    FindTest{R"([a\-\]z]+)"s, "az]-bcz"s, _eo_call_15},
    FindTest{R"([^\n]+)"s, "abcd\n"s, _eo_call_16},
    FindTest{R"([日本語]+)"s, "日本語日本語"s, _eo_call_17},
    FindTest{R"(日本語+)"s, "日本語"s, _eo_call_18},
    FindTest{R"(日本語+)"s, "日本語語語語"s, _eo_call_19},
    FindTest{R"(())"s, ""s, _eo_call_20},
    FindTest{R"((a))"s, "a"s, _eo_call_21},
    FindTest{R"((.)(.))"s, "日a"s, _eo_call_22},
    FindTest{R"((.*))"s, ""s, _eo_call_23},
    FindTest{R"((.*))"s, "abcd"s, _eo_call_24},
    FindTest{R"((..)(..))"s, "abcd"s, _eo_call_25},
    FindTest{R"((([^xyz]*)(d)))"s, "abcd"s, _eo_call_26},
    FindTest{R"(((a|b|c)*(d)))"s, "abcd"s, _eo_call_27},
    FindTest{R"((((a|b|c)*)(d)))"s, "abcd"s, _eo_call_28},
    FindTest{R"(\a\f\n\r\t\v)"s, "\a\f\n\r\t\v"s, _eo_call_29},
    FindTest{R"([\a\f\n\r\t\v]+)"s, "\a\f\n\r\t\v"s, _eo_call_30},
    FindTest{R"(a*(|(b))c*)"s, "aacc"s, _eo_call_31},
    FindTest{R"((.*).*)"s, "ab"s, _eo_call_32},
    FindTest{R"([.])"s, "."s, _eo_call_33},
    FindTest{R"(/$)"s, "/abc/"s, _eo_call_34},
    FindTest{R"(/$)"s, "/abc"s, nullptr},
    FindTest{R"(.)"s, "abc"s, _eo_call_35},
    FindTest{R"((.))"s, "abc"s, _eo_call_36},
    FindTest{R"(.(.))"s, "abcd"s, _eo_call_37},
    FindTest{R"(ab*)"s, "abbaab"s, _eo_call_38},
    FindTest{R"(a(b*))"s, "abbaab"s, _eo_call_39},
    FindTest{R"(ab$)"s, "cab"s, _eo_call_40},
    FindTest{R"(axxb$)"s, "axxcb"s, nullptr},
    FindTest{R"(data)"s, "daXY data"s, _eo_call_41},
    FindTest{R"(da(.)a$)"s, "daXY data"s, _eo_call_42},
    FindTest{R"(zx+)"s, "zzx"s, _eo_call_43},
    FindTest{R"(ab$)"s, "abcab"s, _eo_call_44},
    FindTest{R"((aa)*$)"s, "a"s, _eo_call_45},
    FindTest{R"((?:.|(?:.a)))"s, ""s, nullptr},
    FindTest{R"((?:A(?:A|a)))"s, "Aa"s, _eo_call_46},
    FindTest{R"((?:A|(?:A|a)))"s, "a"s, _eo_call_47},
    FindTest{R"((a){0})"s, ""s, _eo_call_48},
    FindTest{R"((?-s)(?:(?:^).))"s, "\n"s, nullptr},
    FindTest{R"((?s)(?:(?:^).))"s, "\n"s, _eo_call_49},
    FindTest{R"((?:(?:^).))"s, "\n"s, nullptr},
    FindTest{R"(\b)"s, "x"s, _eo_call_50},
    FindTest{R"(\b)"s, "xx"s, _eo_call_51},
    FindTest{R"(\b)"s, "x y"s, _eo_call_52},
    FindTest{R"(\b)"s, "xx yy"s, _eo_call_53},
    FindTest{R"(\B)"s, "x"s, nullptr},
    FindTest{R"(\B)"s, "xx"s, _eo_call_54},
    FindTest{R"(\B)"s, "x y"s, nullptr},
    FindTest{R"(\B)"s, "xx yy"s, _eo_call_55},
    FindTest{R"((|a)*)"s, "aa"s, _eo_call_56},
    FindTest{R"(0A|0[aA])"s, "0a"s, _eo_call_57},
    FindTest{R"(0[aA]|0A)"s, "0a"s, _eo_call_58},
    FindTest{R"([^\S\s])"s, "abcd"s, nullptr},
    FindTest{R"([^\S[:space:]])"s, "abcd"s, nullptr},
    FindTest{R"([^\D\d])"s, "abcd"s, nullptr},
    FindTest{R"([^\D[:digit:]])"s, "abcd"s, nullptr},
    FindTest{R"((?i)\W)"s, "x"s, nullptr},
    FindTest{R"((?i)\W)"s, "k"s, nullptr},
    FindTest{R"((?i)\W)"s, "s"s, nullptr},
    FindTest{R"(\!\"\#\$\%\&\'\(\)\*\+\,\-\.\/\:\;\<\=\>\?\@\[\\\]\^\_\{\|\}\~)"s,
      R"(!"#$%&'()*+,-./:;<=>?@[\]^_{|}~)"s,
      _eo_call_59},
    FindTest{R"([\!\"\#\$\%\&\'\(\)\*\+\,\-\.\/\:\;\<\=\>\?\@\[\\\]\^\_\{\|\}\~]+)"s,
      R"(!"#$%&'()*+,-./:;<=>?@[\]^_{|}~)"s,
      _eo_call_60},
    FindTest{"\\`"s, "`"s, _eo_call_61},
    FindTest{"[\\`]+"s, "`"s, _eo_call_62},
    FindTest{"�"s, "\x{ff}"s, _eo_call_63},
    FindTest{"�"s, "hello\x{ff}world"s, _eo_call_64},
    FindTest{R"(.*)"s, "hello\x{ff}world"s, _eo_call_65},
    FindTest{R"(\x{fffd})"s, "\x{c2}\x{00}"s, _eo_call_66},
    FindTest{"[�]"s, "\x{ff}"s, _eo_call_67},
    FindTest{R"([\x{fffd}])"s, "\x{c2}\x{00}"s, _eo_call_68},
    FindTest{"."s, "qwertyuiopasdfghjklzxcvbnm1234567890"s, _eo_call_69}});
  goodRe = slice<std::string>::of({R"()"s,
    R"(.)"s,
    R"(^.$)"s,
    R"(a)"s,
    R"(a*)"s,
    R"(a+)"s,
    R"(a?)"s,
    R"(a|b)"s,
    R"(a*|b*)"s,
    R"((a*|b)(c*|d))"s,
    R"([a-z])"s,
    R"([a-abc-c\-\]\[])"s,
    R"([a-z]+)"s,
    R"([abc])"s,
    R"([^1234])"s,
    R"([^\n])"s,
    R"(\!\\)"s});
  auto _eo_call_70 = strings::Repeat(R"(\pL)"s, 27000);
  badRe = slice<stringError>::of({stringError{R"(*)"s, "missing argument to repetition operator: `*`"s},
    stringError{R"(+)"s, "missing argument to repetition operator: `+`"s},
    stringError{R"(?)"s, "missing argument to repetition operator: `?`"s},
    stringError{R"((abc)"s, "missing closing ): `(abc`"s},
    stringError{R"(abc))"s, "unexpected ): `abc)`"s},
    stringError{R"(x[a-z)"s, "missing closing ]: `[a-z`"s},
    stringError{R"([z-a])"s, "invalid character class range: `z-a`"s},
    stringError{R"(abc\)"s, "trailing backslash at end of expression"s},
    stringError{R"(a**)"s, "invalid nested repetition operator: `**`"s},
    stringError{R"(a*+)"s, "invalid nested repetition operator: `*+`"s},
    stringError{R"(\x)"s, "invalid escape sequence: `\\x`"s},
    stringError{_eo_call_70, "expression too large"s}});
  replaceTests = slice<ReplaceTest>::of({ReplaceTest{""s, ""s, ""s, ""s},
    ReplaceTest{""s, "x"s, ""s, "x"s},
    ReplaceTest{""s, ""s, "abc"s, "abc"s},
    ReplaceTest{""s, "x"s, "abc"s, "xaxbxcx"s},
    ReplaceTest{"b"s, ""s, ""s, ""s},
    ReplaceTest{"b"s, "x"s, ""s, ""s},
    ReplaceTest{"b"s, ""s, "abc"s, "ac"s},
    ReplaceTest{"b"s, "x"s, "abc"s, "axc"s},
    ReplaceTest{"y"s, ""s, ""s, ""s},
    ReplaceTest{"y"s, "x"s, ""s, ""s},
    ReplaceTest{"y"s, ""s, "abc"s, "abc"s},
    ReplaceTest{"y"s, "x"s, "abc"s, "abc"s},
    ReplaceTest{"[a-c]*"s, "x"s, "日"s, "x日x"s},
    ReplaceTest{"[^日]"s, "x"s, "abc日def"s, "xxx日xxx"s},
    ReplaceTest{"^[a-c]*"s, "x"s, "abcdabc"s, "xdabc"s},
    ReplaceTest{"[a-c]*$"s, "x"s, "abcdabc"s, "abcdx"s},
    ReplaceTest{"^[a-c]*$"s, "x"s, "abcdabc"s, "abcdabc"s},
    ReplaceTest{"^[a-c]*"s, "x"s, "abc"s, "x"s},
    ReplaceTest{"[a-c]*$"s, "x"s, "abc"s, "x"s},
    ReplaceTest{"^[a-c]*$"s, "x"s, "abc"s, "x"s},
    ReplaceTest{"^[a-c]*"s, "x"s, "dabce"s, "xdabce"s},
    ReplaceTest{"[a-c]*$"s, "x"s, "dabce"s, "dabcex"s},
    ReplaceTest{"^[a-c]*$"s, "x"s, "dabce"s, "dabce"s},
    ReplaceTest{"^[a-c]*"s, "x"s, ""s, "x"s},
    ReplaceTest{"[a-c]*$"s, "x"s, ""s, "x"s},
    ReplaceTest{"^[a-c]*$"s, "x"s, ""s, "x"s},
    ReplaceTest{"^[a-c]+"s, "x"s, "abcdabc"s, "xdabc"s},
    ReplaceTest{"[a-c]+$"s, "x"s, "abcdabc"s, "abcdx"s},
    ReplaceTest{"^[a-c]+$"s, "x"s, "abcdabc"s, "abcdabc"s},
    ReplaceTest{"^[a-c]+"s, "x"s, "abc"s, "x"s},
    ReplaceTest{"[a-c]+$"s, "x"s, "abc"s, "x"s},
    ReplaceTest{"^[a-c]+$"s, "x"s, "abc"s, "x"s},
    ReplaceTest{"^[a-c]+"s, "x"s, "dabce"s, "dabce"s},
    ReplaceTest{"[a-c]+$"s, "x"s, "dabce"s, "dabce"s},
    ReplaceTest{"^[a-c]+$"s, "x"s, "dabce"s, "dabce"s},
    ReplaceTest{"^[a-c]+"s, "x"s, ""s, ""s},
    ReplaceTest{"[a-c]+$"s, "x"s, ""s, ""s},
    ReplaceTest{"^[a-c]+$"s, "x"s, ""s, ""s},
    ReplaceTest{"abc"s, "def"s, "abcdefg"s, "defdefg"s},
    ReplaceTest{"bc"s, "BC"s, "abcbcdcdedef"s, "aBCBCdcdedef"s},
    ReplaceTest{"abc"s, ""s, "abcdabc"s, "d"s},
    ReplaceTest{"x"s, "xXx"s, "xxxXxxx"s, "xXxxXxxXxXxXxxXxxXx"s},
    ReplaceTest{"abc"s, "d"s, ""s, ""s},
    ReplaceTest{"abc"s, "d"s, "abc"s, "d"s},
    ReplaceTest{".+"s, "x"s, "abc"s, "x"s},
    ReplaceTest{"[a-c]*"s, "x"s, "def"s, "xdxexfx"s},
    ReplaceTest{"[a-c]+"s, "x"s, "abcbcdcdedef"s, "xdxdedef"s},
    ReplaceTest{"[a-c]*"s, "x"s, "abcbcdcdedef"s, "xdxdxexdxexfx"s},
    ReplaceTest{"a+"s, "($0)"s, "banana"s, "b(a)n(a)n(a)"s},
    ReplaceTest{"a+"s, "(${0})"s, "banana"s, "b(a)n(a)n(a)"s},
    ReplaceTest{"a+"s, "(${0})$0"s, "banana"s, "b(a)an(a)an(a)a"s},
    ReplaceTest{"a+"s, "(${0})$0"s, "banana"s, "b(a)an(a)an(a)a"s},
    ReplaceTest{"hello, (.+)"s, "goodbye, ${1}"s, "hello, world"s, "goodbye, world"s},
    ReplaceTest{"hello, (.+)"s, "goodbye, $1x"s, "hello, world"s, "goodbye, "s},
    ReplaceTest{"hello, (.+)"s, "goodbye, ${1}x"s, "hello, world"s, "goodbye, worldx"s},
    ReplaceTest{"hello, (.+)"s, "<$0><$1><$2><$3>"s, "hello, world"s, "<hello, world><world><><>"s},
    ReplaceTest{"hello, (?P<noun>.+)"s, "goodbye, $noun!"s, "hello, world"s, "goodbye, world!"s},
    ReplaceTest{"hello, (?P<noun>.+)"s, "goodbye, ${noun}"s, "hello, world"s, "goodbye, world"s},
    ReplaceTest{"(?P<x>hi)|(?P<x>bye)"s, "$x$x$x"s, "hi"s, "hihihi"s},
    ReplaceTest{"(?P<x>hi)|(?P<x>bye)"s, "$x$x$x"s, "bye"s, "byebyebye"s},
    ReplaceTest{"(?P<x>hi)|(?P<x>bye)"s, "$xyz"s, "hi"s, ""s},
    ReplaceTest{"(?P<x>hi)|(?P<x>bye)"s, "${x}yz"s, "hi"s, "hiyz"s},
    ReplaceTest{"(?P<x>hi)|(?P<x>bye)"s, "hello $$x"s, "hi"s, "hello $x"s},
    ReplaceTest{"a+"s, "${oops"s, "aaa"s, "${oops"s},
    ReplaceTest{"a+"s, "$$"s, "aaa"s, "$"s},
    ReplaceTest{"a+"s, "$"s, "aaa"s, "$"s},
    ReplaceTest{"(x)?"s, "$1"s, "123"s, "123"s},
    ReplaceTest{"abc"s, "$1"s, "123"s, "123"s},
    ReplaceTest{"(a)(b){0}(c)"s, ".$1|$3."s, "xacxacx"s, "x.a|c.x.a|c.x"s},
    ReplaceTest{"(a)(((b))){0}c"s, ".$1."s, "xacxacx"s, "x.a.x.a.x"s},
    ReplaceTest{"((a(b){0}){3}){5}(h)"s, "y caramb$2"s, "say aaaaaaaaaaaaaaaah"s, "say ay caramba"s},
    ReplaceTest{"((a(b){0}){3}){5}h"s, "y caramb$2"s, "say aaaaaaaaaaaaaaaah"s, "say ay caramba"s}});
  replaceLiteralTests = slice<ReplaceTest>::of({ReplaceTest{"a+"s, "($0)"s, "banana"s, "b($0)n($0)n($0)"s},
    ReplaceTest{"a+"s, "(${0})"s, "banana"s, "b(${0})n(${0})n(${0})"s},
    ReplaceTest{"a+"s, "(${0})$0"s, "banana"s, "b(${0})$0n(${0})$0n(${0})$0"s},
    ReplaceTest{"a+"s, "(${0})$0"s, "banana"s, "b(${0})$0n(${0})$0n(${0})$0"s},
    ReplaceTest{"hello, (.+)"s, "goodbye, ${1}"s, "hello, world"s, "goodbye, ${1}"s},
    ReplaceTest{"hello, (?P<noun>.+)"s, "goodbye, $noun!"s, "hello, world"s, "goodbye, $noun!"s},
    ReplaceTest{"hello, (?P<noun>.+)"s, "goodbye, ${noun}"s, "hello, world"s, "goodbye, ${noun}"s},
    ReplaceTest{"(?P<x>hi)|(?P<x>bye)"s, "$x$x$x"s, "hi"s, "$x$x$x"s},
    ReplaceTest{"(?P<x>hi)|(?P<x>bye)"s, "$x$x$x"s, "bye"s, "$x$x$x"s},
    ReplaceTest{"(?P<x>hi)|(?P<x>bye)"s, "$xyz"s, "hi"s, "$xyz"s},
    ReplaceTest{"(?P<x>hi)|(?P<x>bye)"s, "${x}yz"s, "hi"s, "${x}yz"s},
    ReplaceTest{"(?P<x>hi)|(?P<x>bye)"s, "hello $$x"s, "hi"s, "hello $$x"s},
    ReplaceTest{"a+"s, "${oops"s, "aaa"s, "${oops"s},
    ReplaceTest{"a+"s, "$$"s, "aaa"s, "$$"s},
    ReplaceTest{"a+"s, "$"s, "aaa"s, "$"s}});
  replaceFuncTests = slice<ReplaceFuncTest>::of({ReplaceFuncTest{"[a-c]"s, wrap, "defabcdef"s, "defxayxbyxcydef"s},
    ReplaceFuncTest{"[a-c]+"s, wrap, "defabcdef"s, "defxabcydef"s},
    ReplaceFuncTest{"[a-c]*"s, wrap, "defabcdef"s, "xydxyexyfxabcydxyexyfxy"s}});
  metaTests = slice<MetaTest>::of({MetaTest{R"()"s, R"()"s, R"()"s, true},
    MetaTest{R"(foo)"s, R"(foo)"s, R"(foo)"s, true},
    MetaTest{R"(日本語+)"s, R"(日本語\+)"s, R"(日本語)"s, false},
    MetaTest{R"(foo\.\$)"s, R"(foo\\\.\\\$)"s, R"(foo.$)"s, true},
    MetaTest{R"(foo.\$)"s, R"(foo\.\\\$)"s, R"(foo)"s, false},
    MetaTest{R"(!@#$%^&*()_+-=[{]}\|,<.>/?~)"s, R"(!@#\$%\^&\*\(\)_\+-=\[\{\]\}\\\|,<\.>/\?~)"s, R"(!@#)"s, false}});
  literalPrefixTests = slice<MetaTest>::of({MetaTest{R"(^0^0$)"s, R"()"s, R"(0)"s, false},
    MetaTest{R"(^0^)"s, R"()"s, R"()"s, false},
    MetaTest{R"(^0$)"s, R"()"s, R"(0)"s, true},
    MetaTest{R"($0^)"s, R"()"s, R"()"s, false},
    MetaTest{R"($0$)"s, R"()"s, R"()"s, false},
    MetaTest{R"(^^0$$)"s, R"()"s, R"()"s, false},
    MetaTest{R"(^$^$)"s, R"()"s, R"()"s, false},
    MetaTest{R"($$0^^)"s, R"()"s, R"()"s, false},
    MetaTest{R"(a\x{fffd}b)"s, R"()"s, R"(a)"s, false},
    MetaTest{R"(\x{fffd}b)"s, R"()"s, R"()"s, false},
    MetaTest{"�"s, R"()"s, R"()"s, false}});
  emptySubexpIndices = slice<subexpIndex>::of({subexpIndex{""s, -1}, subexpIndex{"missing"s, -1}});
  subexpCases = slice<subexpCase>::of({subexpCase{R"()"s, 0, nullptr, emptySubexpIndices},
    subexpCase{R"(.*)"s, 0, nullptr, emptySubexpIndices},
    subexpCase{R"(abba)"s, 0, nullptr, emptySubexpIndices},
    subexpCase{R"(ab(b)a)"s, 1, slice<std::string>::of({""s, ""s}), emptySubexpIndices},
    subexpCase{R"(ab(.*)a)"s, 1, slice<std::string>::of({""s, ""s}), emptySubexpIndices},
    subexpCase{R"((.*)ab(.*)a)"s, 2, slice<std::string>::of({""s, ""s, ""s}), emptySubexpIndices},
    subexpCase{R"((.*)(ab)(.*)a)"s, 3, slice<std::string>::of({""s, ""s, ""s, ""s}), emptySubexpIndices},
    subexpCase{R"((.*)((a)b)(.*)a)"s, 4, slice<std::string>::of({""s, ""s, ""s, ""s, ""s}), emptySubexpIndices},
    subexpCase{R"((.*)(\(ab)(.*)a)"s, 3, slice<std::string>::of({""s, ""s, ""s, ""s}), emptySubexpIndices},
    subexpCase{R"((.*)(\(a\)b)(.*)a)"s, 3, slice<std::string>::of({""s, ""s, ""s, ""s}), emptySubexpIndices},
    subexpCase{R"((?P<foo>.*)(?P<bar>(a)b)(?P<foo>.*)a)"s,
      4,
      slice<std::string>::of({""s, "foo"s, "bar"s, ""s, "foo"s}),
      slice<subexpIndex>::of(
        {subexpIndex{""s, -1}, subexpIndex{"missing"s, -1}, subexpIndex{"foo"s, 1}, subexpIndex{"bar"s, 2}})}});
  splitTests =
    slice<splitTest>::of({splitTest{"foo:and:bar"s, ":"s, -1, slice<std::string>::of({"foo"s, "and"s, "bar"s})},
      splitTest{"foo:and:bar"s, ":"s, 1, slice<std::string>::of({"foo:and:bar"s})},
      splitTest{"foo:and:bar"s, ":"s, 2, slice<std::string>::of({"foo"s, "and:bar"s})},
      splitTest{"foo:and:bar"s, "foo"s, -1, slice<std::string>::of({""s, ":and:bar"s})},
      splitTest{"foo:and:bar"s, "bar"s, -1, slice<std::string>::of({"foo:and:"s, ""s})},
      splitTest{"foo:and:bar"s, "baz"s, -1, slice<std::string>::of({"foo:and:bar"s})},
      splitTest{"baabaab"s, "a"s, -1, slice<std::string>::of({"b"s, ""s, "b"s, ""s, "b"s})},
      splitTest{"baabaab"s, "a*"s, -1, slice<std::string>::of({"b"s, "b"s, "b"s})},
      splitTest{"baabaab"s, "ba*"s, -1, slice<std::string>::of({""s, ""s, ""s, ""s})},
      splitTest{"foobar"s, "f*b*"s, -1, slice<std::string>::of({""s, "o"s, "o"s, "a"s, "r"s})},
      splitTest{"foobar"s, "f+.*b+"s, -1, slice<std::string>::of({""s, "ar"s})},
      splitTest{"foobooboar"s, "o{2}"s, -1, slice<std::string>::of({"f"s, "b"s, "boar"s})},
      splitTest{"a,b,c,d,e,f"s, ","s, 3, slice<std::string>::of({"a"s, "b"s, "c,d,e,f"s})},
      splitTest{"a,b,c,d,e,f"s, ","s, 0, nullptr},
      splitTest{","s, ","s, -1, slice<std::string>::of({""s, ""s})},
      splitTest{",,,"s, ","s, -1, slice<std::string>::of({""s, ""s, ""s, ""s})},
      splitTest{""s, ","s, -1, slice<std::string>::of({""s})},
      splitTest{""s, ".*"s, -1, slice<std::string>::of({""s})},
      splitTest{""s, ".+"s, -1, slice<std::string>::of({""s})},
      splitTest{""s, ""s, -1, slice<std::string>::of({})},
      splitTest{"foobar"s, ""s, -1, slice<std::string>::of({"f"s, "o"s, "o"s, "b"s, "a"s, "r"s})},
      splitTest{"abaabaccadaaae"s, "a*"s, 5, slice<std::string>::of({""s, "b"s, "b"s, "c"s, "cadaaae"s})},
      splitTest{":x:y:z:"s, ":"s, -1, slice<std::string>::of({""s, "x"s, "y"s, "z"s, ""s})}});
  foldcaseTests = slice<parseTest>::of({parseTest{R"(AbCdE)"s, R"(strfold{ABCDE})"s},
    parseTest{R"([Aa])"s, R"(litfold{A})"s},
    parseTest{R"(a)"s, R"(litfold{A})"s},
    parseTest{R"(A[F-g])"s, R"(cat{litfold{A}cc{0x41-0x7a 0x17f 0x212a}})"s},
    parseTest{R"([[:upper:]])"s, R"(cc{0x41-0x5a 0x61-0x7a 0x17f 0x212a})"s},
    parseTest{R"([[:lower:]])"s, R"(cc{0x41-0x5a 0x61-0x7a 0x17f 0x212a})"s}});
  literalTests = slice<parseTest>::of({parseTest{"(|)^$.[*+?]{5,10},\\"s, "str{(|)^$.[*+?]{5,10},\\}"s}});
  matchnlTests = slice<parseTest>::of({parseTest{R"(.)"s, R"(dot{})"s},
    parseTest{"\n"s, "lit{\n}"s},
    parseTest{R"([^a])"s, R"(cc{0x0-0x60 0x62-0x10ffff})"s},
    parseTest{R"([a\n])"s, R"(cc{0xa 0x61})"s}});
  nomatchnlTests = slice<parseTest>::of({parseTest{R"(.)"s, R"(dnl{})"s},
    parseTest{"\n"s, "lit{\n}"s},
    parseTest{R"([^a])"s, R"(cc{0x0-0x9 0xb-0x60 0x62-0x10ffff})"s},
    parseTest{R"([a\n])"s, R"(cc{0xa 0x61})"s}});
  opNames = slice<std::string>::keyed(20,
    {{1, "no"s},
      {2, "emp"s},
      {3, "lit"s},
      {4, "cc"s},
      {5, "dnl"s},
      {6, "dot"s},
      {7, "bol"s},
      {8, "eol"s},
      {9, "bot"s},
      {10, "eot"s},
      {11, "wb"s},
      {12, "nwb"s},
      {13, "cap"s},
      {14, "star"s},
      {15, "plus"s},
      {16, "que"s},
      {17, "rep"s},
      {18, "cat"s},
      {19, "alt"s}});
  auto _eo_call_71 = mkCharClass(unicode::IsUpper);
  auto _eo_call_72 = mkCharClass(unicode::IsUpper);
  auto _eo_call_73 = mkCharClass(unicode::IsUpper);
  auto _eo_call_74 = mkCharClass(unicode::IsUpper);
  auto _eo_call_75 = mkCharClass(unicode::IsUpper);
  auto _eo_call_76 = mkCharClass(isUpperFold);
  auto _eo_call_77 = strings::Repeat("("s, 999);
  auto _eo_call_78 = strings::Repeat(")"s, 999);
  auto _eo_call_79 = strings::Repeat("(?:"s, 999);
  auto _eo_call_80 = strings::Repeat(")*"s, 999);
  auto _eo_call_81 = strings::Repeat("|"s, 12345);
  parseTests = slice<parseTest>::of({parseTest{R"(a)"s, R"(lit{a})"s},
    parseTest{R"(a.)"s, R"(cat{lit{a}dot{}})"s},
    parseTest{R"(a.b)"s, R"(cat{lit{a}dot{}lit{b}})"s},
    parseTest{R"(ab)"s, R"(str{ab})"s},
    parseTest{R"(a.b.c)"s, R"(cat{lit{a}dot{}lit{b}dot{}lit{c}})"s},
    parseTest{R"(abc)"s, R"(str{abc})"s},
    parseTest{R"(a|^)"s, R"(alt{lit{a}bol{}})"s},
    parseTest{R"(a|b)"s, R"(cc{0x61-0x62})"s},
    parseTest{R"((a))"s, R"(cap{lit{a}})"s},
    parseTest{R"((a)|b)"s, R"(alt{cap{lit{a}}lit{b}})"s},
    parseTest{R"(a*)"s, R"(star{lit{a}})"s},
    parseTest{R"(a+)"s, R"(plus{lit{a}})"s},
    parseTest{R"(a?)"s, R"(que{lit{a}})"s},
    parseTest{R"(a{2})"s, R"(rep{2,2 lit{a}})"s},
    parseTest{R"(a{2,3})"s, R"(rep{2,3 lit{a}})"s},
    parseTest{R"(a{2,})"s, R"(rep{2,-1 lit{a}})"s},
    parseTest{R"(a*?)"s, R"(nstar{lit{a}})"s},
    parseTest{R"(a+?)"s, R"(nplus{lit{a}})"s},
    parseTest{R"(a??)"s, R"(nque{lit{a}})"s},
    parseTest{R"(a{2}?)"s, R"(nrep{2,2 lit{a}})"s},
    parseTest{R"(a{2,3}?)"s, R"(nrep{2,3 lit{a}})"s},
    parseTest{R"(a{2,}?)"s, R"(nrep{2,-1 lit{a}})"s},
    parseTest{R"(x{1001)"s, R"(str{x{1001})"s},
    parseTest{R"(x{9876543210)"s, R"(str{x{9876543210})"s},
    parseTest{R"(x{9876543210,)"s, R"(str{x{9876543210,})"s},
    parseTest{R"(x{2,1)"s, R"(str{x{2,1})"s},
    parseTest{R"(x{1,9876543210)"s, R"(str{x{1,9876543210})"s},
    parseTest{R"()"s, R"(emp{})"s},
    parseTest{R"(|)"s, R"(emp{})"s},
    parseTest{R"(|x|)"s, R"(alt{emp{}lit{x}emp{}})"s},
    parseTest{R"(.)"s, R"(dot{})"s},
    parseTest{R"(^)"s, R"(bol{})"s},
    parseTest{R"($)"s, R"(eol{})"s},
    parseTest{R"(\|)"s, R"(lit{|})"s},
    parseTest{R"(\()"s, R"(lit{(})"s},
    parseTest{R"(\))"s, R"(lit{)})"s},
    parseTest{R"(\*)"s, R"(lit{*})"s},
    parseTest{R"(\+)"s, R"(lit{+})"s},
    parseTest{R"(\?)"s, R"(lit{?})"s},
    parseTest{R"({)"s, R"(lit{{})"s},
    parseTest{R"(})"s, R"(lit{}})"s},
    parseTest{R"(\.)"s, R"(lit{.})"s},
    parseTest{R"(\^)"s, R"(lit{^})"s},
    parseTest{R"(\$)"s, R"(lit{$})"s},
    parseTest{R"(\\)"s, R"(lit{\})"s},
    parseTest{R"([ace])"s, R"(cc{0x61 0x63 0x65})"s},
    parseTest{R"([abc])"s, R"(cc{0x61-0x63})"s},
    parseTest{R"([a-z])"s, R"(cc{0x61-0x7a})"s},
    parseTest{R"([a])"s, R"(lit{a})"s},
    parseTest{R"(\-)"s, R"(lit{-})"s},
    parseTest{R"(-)"s, R"(lit{-})"s},
    parseTest{R"(\_)"s, R"(lit{_})"s},
    parseTest{R"(abc)"s, R"(str{abc})"s},
    parseTest{R"(abc|def)"s, R"(alt{str{abc}str{def}})"s},
    parseTest{R"(abc|def|ghi)"s, R"(alt{str{abc}str{def}str{ghi}})"s},
    parseTest{R"([[:lower:]])"s, R"(cc{0x61-0x7a})"s},
    parseTest{R"([a-z])"s, R"(cc{0x61-0x7a})"s},
    parseTest{R"([^[:lower:]])"s, R"(cc{0x0-0x60 0x7b-0x10ffff})"s},
    parseTest{R"([[:^lower:]])"s, R"(cc{0x0-0x60 0x7b-0x10ffff})"s},
    parseTest{R"((?i)[[:lower:]])"s, R"(cc{0x41-0x5a 0x61-0x7a 0x17f 0x212a})"s},
    parseTest{R"((?i)[a-z])"s, R"(cc{0x41-0x5a 0x61-0x7a 0x17f 0x212a})"s},
    parseTest{R"((?i)[^[:lower:]])"s, R"(cc{0x0-0x40 0x5b-0x60 0x7b-0x17e 0x180-0x2129 0x212b-0x10ffff})"s},
    parseTest{R"((?i)[[:^lower:]])"s, R"(cc{0x0-0x40 0x5b-0x60 0x7b-0x17e 0x180-0x2129 0x212b-0x10ffff})"s},
    parseTest{R"(\d)"s, R"(cc{0x30-0x39})"s},
    parseTest{R"(\D)"s, R"(cc{0x0-0x2f 0x3a-0x10ffff})"s},
    parseTest{R"(\s)"s, R"(cc{0x9-0xa 0xc-0xd 0x20})"s},
    parseTest{R"(\S)"s, R"(cc{0x0-0x8 0xb 0xe-0x1f 0x21-0x10ffff})"s},
    parseTest{R"(\w)"s, R"(cc{0x30-0x39 0x41-0x5a 0x5f 0x61-0x7a})"s},
    parseTest{R"(\W)"s, R"(cc{0x0-0x2f 0x3a-0x40 0x5b-0x5e 0x60 0x7b-0x10ffff})"s},
    parseTest{R"((?i)\w)"s, R"(cc{0x30-0x39 0x41-0x5a 0x5f 0x61-0x7a 0x17f 0x212a})"s},
    parseTest{R"((?i)\W)"s, R"(cc{0x0-0x2f 0x3a-0x40 0x5b-0x5e 0x60 0x7b-0x17e 0x180-0x2129 0x212b-0x10ffff})"s},
    parseTest{R"([^\\])"s, R"(cc{0x0-0x5b 0x5d-0x10ffff})"s},
    parseTest{R"(\p{Braille})"s, R"(cc{0x2800-0x28ff})"s},
    parseTest{R"(\P{Braille})"s, R"(cc{0x0-0x27ff 0x2900-0x10ffff})"s},
    parseTest{R"(\p{^Braille})"s, R"(cc{0x0-0x27ff 0x2900-0x10ffff})"s},
    parseTest{R"(\P{^Braille})"s, R"(cc{0x2800-0x28ff})"s},
    parseTest{R"(\pZ)"s, R"(cc{0x20 0xa0 0x1680 0x2000-0x200a 0x2028-0x2029 0x202f 0x205f 0x3000})"s},
    parseTest{R"([\p{Braille}])"s, R"(cc{0x2800-0x28ff})"s},
    parseTest{R"([\P{Braille}])"s, R"(cc{0x0-0x27ff 0x2900-0x10ffff})"s},
    parseTest{R"([\p{^Braille}])"s, R"(cc{0x0-0x27ff 0x2900-0x10ffff})"s},
    parseTest{R"([\P{^Braille}])"s, R"(cc{0x2800-0x28ff})"s},
    parseTest{R"([\pZ])"s, R"(cc{0x20 0xa0 0x1680 0x2000-0x200a 0x2028-0x2029 0x202f 0x205f 0x3000})"s},
    parseTest{R"(\p{Lu})"s, _eo_call_71},
    parseTest{R"(\p{Uppercase_Letter})"s, _eo_call_72},
    parseTest{R"(\p{upper case-let ter})"s, _eo_call_73},
    parseTest{R"(\p{__upper case-let ter})"s, _eo_call_74},
    parseTest{R"([\p{Lu}])"s, _eo_call_75},
    parseTest{R"((?i)[\p{Lu}])"s, _eo_call_76},
    parseTest{R"(\p{Any})"s, R"(dot{})"s},
    parseTest{R"(\p{^Any})"s, R"(cc{})"s},
    parseTest{R"((?i)\p{ascii})"s, R"(cc{0x0-0x7f 0x17f 0x212a})"s},
    parseTest{R"(\p{Assigned})"s, R"()"s},
    parseTest{R"(\p{^Assigned})"s, R"()"s},
    parseTest{R"([\012-\234]\141)"s, R"(cat{cc{0xa-0x9c}lit{a}})"s},
    parseTest{R"([\x{41}-\x7a]\x61)"s, R"(cat{cc{0x41-0x7a}lit{a}})"s},
    parseTest{R"(a{,2})"s, R"(str{a{,2}})"s},
    parseTest{R"(\.\^\$\\)"s, R"(str{.^$\})"s},
    parseTest{R"([a-zABC])"s, R"(cc{0x41-0x43 0x61-0x7a})"s},
    parseTest{R"([^a])"s, R"(cc{0x0-0x60 0x62-0x10ffff})"s},
    parseTest{R"([α-ε☺])"s, R"(cc{0x3b1-0x3b5 0x263a})"s},
    parseTest{R"(a*{)"s, R"(cat{star{lit{a}}lit{{}})"s},
    parseTest{R"((?:ab)*)"s, R"(star{str{ab}})"s},
    parseTest{R"((ab)*)"s, R"(star{cap{str{ab}}})"s},
    parseTest{R"(ab|cd)"s, R"(alt{str{ab}str{cd}})"s},
    parseTest{R"(a(b|c)d)"s, R"(cat{lit{a}cap{cc{0x62-0x63}}lit{d}})"s},
    parseTest{R"((?:a))"s, R"(lit{a})"s},
    parseTest{R"((?:ab)(?:cd))"s, R"(str{abcd})"s},
    parseTest{R"((?:a+b+)(?:c+d+))"s, R"(cat{plus{lit{a}}plus{lit{b}}plus{lit{c}}plus{lit{d}}})"s},
    parseTest{R"((?:a+|b+)|(?:c+|d+))"s, R"(alt{plus{lit{a}}plus{lit{b}}plus{lit{c}}plus{lit{d}}})"s},
    parseTest{R"((?:a|b)|(?:c|d))"s, R"(cc{0x61-0x64})"s},
    parseTest{R"(a|.)"s, R"(dot{})"s},
    parseTest{R"(.|a)"s, R"(dot{})"s},
    parseTest{R"((?:[abc]|A|Z|hello|world))"s, R"(alt{cc{0x41 0x5a 0x61-0x63}str{hello}str{world}})"s},
    parseTest{R"((?:[abc]|A|Z))"s, R"(cc{0x41 0x5a 0x61-0x63})"s},
    parseTest{R"(\Q+|*?{[\E)"s, R"(str{+|*?{[})"s},
    parseTest{R"(\Q+\E+)"s, R"(plus{lit{+}})"s},
    parseTest{R"(\Qab\E+)"s, R"(cat{lit{a}plus{lit{b}}})"s},
    parseTest{R"(\Q\\E)"s, R"(lit{\})"s},
    parseTest{R"(\Q\\\E)"s, R"(str{\\})"s},
    parseTest{R"((?m)^)"s, R"(bol{})"s},
    parseTest{R"((?m)$)"s, R"(eol{})"s},
    parseTest{R"((?-m)^)"s, R"(bot{})"s},
    parseTest{R"((?-m)$)"s, R"(eot{})"s},
    parseTest{R"((?m)\A)"s, R"(bot{})"s},
    parseTest{R"((?m)\z)"s, R"(eot{\z})"s},
    parseTest{R"((?-m)\A)"s, R"(bot{})"s},
    parseTest{R"((?-m)\z)"s, R"(eot{\z})"s},
    parseTest{R"((?P<name>a))"s, R"(cap{name:lit{a}})"s},
    parseTest{R"((?<name>a))"s, R"(cap{name:lit{a}})"s},
    parseTest{R"([Aa])"s, R"(litfold{A})"s},
    parseTest{R"([\x{100}\x{101}])"s, R"(litfold{Ā})"s},
    parseTest{R"([Δδ])"s, R"(litfold{Δ})"s},
    parseTest{R"(abcde)"s, R"(str{abcde})"s},
    parseTest{R"([Aa][Bb]cd)"s, R"(cat{strfold{AB}str{cd}})"s},
    parseTest{R"(abc|abd|aef|bcx|bcy)"s,
      R"(alt{cat{lit{a}alt{cat{lit{b}cc{0x63-0x64}}str{ef}}}cat{str{bc}cc{0x78-0x79}}})"s},
    parseTest{R"(ax+y|ax+z|ay+w)"s,
      R"(cat{lit{a}alt{cat{plus{lit{x}}lit{y}}cat{plus{lit{x}}lit{z}}cat{plus{lit{y}}lit{w}}}})"s},
    parseTest{R"((?:.))"s, R"(dot{})"s},
    parseTest{R"((?:x|(?:xa)))"s, R"(cat{lit{x}alt{emp{}lit{a}}})"s},
    parseTest{R"((?:.|(?:.a)))"s, R"(cat{dot{}alt{emp{}lit{a}}})"s},
    parseTest{R"((?:A(?:A|a)))"s, R"(cat{lit{A}litfold{A}})"s},
    parseTest{R"((?:A|a))"s, R"(litfold{A})"s},
    parseTest{R"(A|(?:A|a))"s, R"(litfold{A})"s},
    parseTest{R"((?s).)"s, R"(dot{})"s},
    parseTest{R"((?-s).)"s, R"(dnl{})"s},
    parseTest{R"((?:(?:^).))"s, R"(cat{bol{}dot{}})"s},
    parseTest{R"((?-s)(?:(?:^).))"s, R"(cat{bol{}dnl{}})"s},
    parseTest{R"([\s\S]a)"s, R"(cat{cc{0x0-0x10ffff}lit{a}})"s},
    parseTest{R"(abc|abd)"s, R"(cat{str{ab}cc{0x63-0x64}})"s},
    parseTest{R"(a(?:b)c|abd)"s, R"(cat{str{ab}cc{0x63-0x64}})"s},
    parseTest{R"(abc|abd|aef|bcx|bcy)"s,
      "alt{cat{lit{a}alt{cat{lit{b}cc{0x63-0x64}}str{ef}}}cat{str{bc}cc{0x78-0x79}}}"s},
    parseTest{R"(abc|x|abd)"s, R"(alt{str{abc}lit{x}str{abd}})"s},
    parseTest{R"((?i)abc|ABD)"s, R"(cat{strfold{AB}cc{0x43-0x44 0x63-0x64}})"s},
    parseTest{R"([ab]c|[ab]d)"s, R"(cat{cc{0x61-0x62}cc{0x63-0x64}})"s},
    parseTest{R"(.c|.d)"s, R"(cat{dot{}cc{0x63-0x64}})"s},
    parseTest{R"(x{2}|x{2}[0-9])"s, R"(cat{rep{2,2 lit{x}}alt{emp{}cc{0x30-0x39}}})"s},
    parseTest{R"(x{2}y|x{2}[0-9]y)"s, R"(cat{rep{2,2 lit{x}}alt{lit{y}cat{cc{0x30-0x39}lit{y}}}})"s},
    parseTest{R"(a.*?c|a.*?b)"s, R"(cat{lit{a}alt{cat{nstar{dot{}}lit{c}}cat{nstar{dot{}}lit{b}}}})"s},
    parseTest{R"(((((((((((x{2}){2}){2}){2}){2}){2}){2}){2}){2})))"s, R"()"s},
    parseTest{R"(((((((((((x{1}){2}){2}){2}){2}){2}){2}){2}){2}){2}))"s, R"()"s},
    parseTest{_eo_call_77 + _eo_call_78, R"()"s},
    parseTest{_eo_call_79 + _eo_call_80, R"()"s},
    parseTest{"("s + _eo_call_81 + ")"s, R"()"s}});
  auto _eo_call_82 = strings::Repeat("("s, 1000);
  auto _eo_call_83 = strings::Repeat(")"s, 1000);
  auto _eo_call_84 = strings::Repeat("(?:"s, 1000);
  auto _eo_call_85 = strings::Repeat(")*"s, 1000);
  auto _eo_call_86 = strings::Repeat("(xx?)"s, 1000);
  auto _eo_call_87 = strings::Repeat("(xx?){1000}"s, 1000);
  auto _eo_call_88 = strings::Repeat(R"(\pL)"s, 27000);
  invalidRegexps = slice<std::string>::of({R"(()"s,
    R"())"s,
    R"((a)"s,
    R"(a))"s,
    R"((a)))"s,
    R"((a|b|)"s,
    R"(a|b|))"s,
    R"((a|b|)))"s,
    R"((a|b)"s,
    R"(a|b))"s,
    R"((a|b)))"s,
    R"([a-z)"s,
    R"(([a-z))"s,
    R"([a-z))"s,
    R"(([a-z])))"s,
    R"(x{1001})"s,
    R"(x{9876543210})"s,
    R"(x{2,1})"s,
    R"(x{1,9876543210})"s,
    R"(x{0,1001})"s,
    R"(x{1000,1001})"s,
    "\x{ff}"s,
    "[\x{ff}]"s,
    "[\\\x{ff}]"s,
    "\\\x{ff}"s,
    R"((?P<name>a)"s,
    R"((?P<name>)"s,
    R"((?P<name)"s,
    R"((?P<x y>a))"s,
    R"((?P<>a))"s,
    R"((?<name>a)"s,
    R"((?<name>)"s,
    R"((?<name)"s,
    R"((?<x y>a))"s,
    R"((?<>a))"s,
    R"([a-Z])"s,
    R"((?i)[a-Z])"s,
    R"(\Q\E*)"s,
    R"(a{100000})"s,
    R"(a{100000,})"s,
    "((((((((((x{2}){2}){2}){2}){2}){2}){2}){2}){2}){2})"s,
    _eo_call_82 + _eo_call_83,
    _eo_call_84 + _eo_call_85,
    "("s + _eo_call_86 + "){1000}"s,
    _eo_call_87,
    _eo_call_88});
  onlyPerl = slice<std::string>::of({R"([a-b-c])"s,
    R"(\Qabc\E)"s,
    R"(\Q*+?{[\E)"s,
    R"(\Q\\E)"s,
    R"(\Q\\\E)"s,
    R"(\Q\\\\E)"s,
    R"(\Q\\\\\E)"s,
    R"((?:a))"s,
    R"((?P<name>a))"s});
  onlyPOSIX = slice<std::string>::of({"a++"s, "a**"s, "a?*"s, "a+*"s, "a{1}*"s, ".{1}{2}.{3}"s});
  stringTests = slice<stringTest>::of({stringTest{R"(x(?i:ab*c|d?e)1)"s, R"(x(?i:AB*C|D?E)1)"s},
    stringTest{R"(x(?i:ab*cd?e)1)"s, R"(x(?i:AB*CD?E)1)"s},
    stringTest{R"(0(?i:ab*c|d?e)1)"s, R"((?i:0(?:AB*C|D?E)1))"s},
    stringTest{R"(0(?i:ab*cd?e)1)"s, R"((?i:0AB*CD?E1))"s},
    stringTest{R"(x(?i:ab*c|d?e))"s, R"(x(?i:AB*C|D?E))"s},
    stringTest{R"(x(?i:ab*cd?e))"s, R"(x(?i:AB*CD?E))"s},
    stringTest{R"(0(?i:ab*c|d?e))"s, R"((?i:0(?:AB*C|D?E)))"s},
    stringTest{R"(0(?i:ab*cd?e))"s, R"((?i:0AB*CD?E))"s},
    stringTest{R"((?i:ab*c|d?e)1)"s, R"((?i:(?:AB*C|D?E)1))"s},
    stringTest{R"((?i:ab*cd?e)1)"s, R"((?i:AB*CD?E1))"s},
    stringTest{R"((?i:ab)[123](?i:cd))"s, R"((?i:AB[1-3]CD))"s},
    stringTest{R"((?i:ab*c|d?e))"s, R"((?i:AB*C|D?E))"s},
    stringTest{R"([Aa][Bb])"s, R"((?i:AB))"s},
    stringTest{R"([Aa][Bb]*[Cc])"s, R"((?i:AB*C))"s},
    stringTest{R"(A(?:[Bb][Cc]|[Dd])[Zz])"s, R"(A(?i:(?:BC|D)Z))"s},
    stringTest{R"([Aa](?:[Bb][Cc]|[Dd])Z)"s, R"((?i:A(?:BC|D))Z)"s}});
  simplifyTests = slice<simplifyTest>::of({simplifyTest{R"(a)"s, R"(a)"s},
    simplifyTest{R"(ab)"s, R"(ab)"s},
    simplifyTest{R"(a|b)"s, R"([ab])"s},
    simplifyTest{R"(ab|cd)"s, R"(ab|cd)"s},
    simplifyTest{R"((ab)*)"s, R"((ab)*)"s},
    simplifyTest{R"((ab)+)"s, R"((ab)+)"s},
    simplifyTest{R"((ab)?)"s, R"((ab)?)"s},
    simplifyTest{R"(.)"s, R"((?s:.))"s},
    simplifyTest{R"(^)"s, R"((?m:^))"s},
    simplifyTest{R"($)"s, R"((?m:$))"s},
    simplifyTest{R"([ac])"s, R"([ac])"s},
    simplifyTest{R"([^ac])"s, R"([^ac])"s},
    simplifyTest{R"([[:alnum:]])"s, R"([0-9A-Za-z])"s},
    simplifyTest{R"([[:alpha:]])"s, R"([A-Za-z])"s},
    simplifyTest{R"([[:blank:]])"s, R"([\t ])"s},
    simplifyTest{R"([[:cntrl:]])"s, R"([\x00-\x1f\x7f])"s},
    simplifyTest{R"([[:digit:]])"s, R"([0-9])"s},
    simplifyTest{R"([[:graph:]])"s, R"([!-~])"s},
    simplifyTest{R"([[:lower:]])"s, R"([a-z])"s},
    simplifyTest{R"([[:print:]])"s, R"([ -~])"s},
    simplifyTest{R"([[:punct:]])"s, "[!-/:-@\\[-`\\{-~]"s},
    simplifyTest{R"([[:space:]])"s, R"([\t-\r ])"s},
    simplifyTest{R"([[:upper:]])"s, R"([A-Z])"s},
    simplifyTest{R"([[:xdigit:]])"s, R"([0-9A-Fa-f])"s},
    simplifyTest{R"(\d)"s, R"([0-9])"s},
    simplifyTest{R"(\s)"s, R"([\t\n\f\r ])"s},
    simplifyTest{R"(\w)"s, R"([0-9A-Z_a-z])"s},
    simplifyTest{R"(\D)"s, R"([^0-9])"s},
    simplifyTest{R"(\S)"s, R"([^\t\n\f\r ])"s},
    simplifyTest{R"(\W)"s, R"([^0-9A-Z_a-z])"s},
    simplifyTest{R"([\d])"s, R"([0-9])"s},
    simplifyTest{R"([\s])"s, R"([\t\n\f\r ])"s},
    simplifyTest{R"([\w])"s, R"([0-9A-Z_a-z])"s},
    simplifyTest{R"([\D])"s, R"([^0-9])"s},
    simplifyTest{R"([\S])"s, R"([^\t\n\f\r ])"s},
    simplifyTest{R"([\W])"s, R"([^0-9A-Z_a-z])"s},
    simplifyTest{R"(a{1})"s, R"(a)"s},
    simplifyTest{R"(a{2})"s, R"(aa)"s},
    simplifyTest{R"(a{5})"s, R"(aaaaa)"s},
    simplifyTest{R"(a{0,1})"s, R"(a?)"s},
    simplifyTest{R"((a){0,2})"s, R"((?:(a)(a)?)?)"s},
    simplifyTest{R"((a){0,4})"s, R"((?:(a)(?:(a)(?:(a)(a)?)?)?)?)"s},
    simplifyTest{R"((a){2,6})"s, R"((a)(a)(?:(a)(?:(a)(?:(a)(a)?)?)?)?)"s},
    simplifyTest{R"(a{0,2})"s, R"((?:aa?)?)"s},
    simplifyTest{R"(a{0,4})"s, R"((?:a(?:a(?:aa?)?)?)?)"s},
    simplifyTest{R"(a{2,6})"s, R"(aa(?:a(?:a(?:aa?)?)?)?)"s},
    simplifyTest{R"(a{0,})"s, R"(a*)"s},
    simplifyTest{R"(a{1,})"s, R"(a+)"s},
    simplifyTest{R"(a{2,})"s, R"(aa+)"s},
    simplifyTest{R"(a{5,})"s, R"(aaaaa+)"s},
    simplifyTest{R"((?:a{1,}){1,})"s, R"(a+)"s},
    simplifyTest{R"((a{1,}b{1,}))"s, R"((a+b+))"s},
    simplifyTest{R"(a{1,}|b{1,})"s, R"(a+|b+)"s},
    simplifyTest{R"((?:a{1,})*)"s, R"((?:a+)*)"s},
    simplifyTest{R"((?:a{1,})+)"s, R"(a+)"s},
    simplifyTest{R"((?:a{1,})?)"s, R"((?:a+)?)"s},
    simplifyTest{R"()"s, R"((?:))"s},
    simplifyTest{R"(a{0})"s, R"((?:))"s},
    simplifyTest{R"([ab])"s, R"([ab])"s},
    simplifyTest{R"([abc])"s, R"([a-c])"s},
    simplifyTest{R"([a-za-za-z])"s, R"([a-z])"s},
    simplifyTest{R"([A-Za-zA-Za-z])"s, R"([A-Za-z])"s},
    simplifyTest{R"([ABCDEFGH])"s, R"([A-H])"s},
    simplifyTest{R"([AB-CD-EF-GH])"s, R"([A-H])"s},
    simplifyTest{R"([W-ZP-XE-R])"s, R"([E-Z])"s},
    simplifyTest{R"([a-ee-gg-m])"s, R"([a-m])"s},
    simplifyTest{R"([a-ea-ha-m])"s, R"([a-m])"s},
    simplifyTest{R"([a-ma-ha-e])"s, R"([a-m])"s},
    simplifyTest{R"([a-zA-Z0-9 -~])"s, R"([ -~])"s},
    simplifyTest{R"([^[:cntrl:][:^cntrl:]])"s, R"([^\x00-\x{10FFFF}])"s},
    simplifyTest{R"([[:cntrl:][:^cntrl:]])"s, R"((?s:.))"s},
    simplifyTest{R"((?i)A)"s, R"((?i:A))"s},
    simplifyTest{R"((?i)a)"s, R"((?i:A))"s},
    simplifyTest{R"((?i)[A])"s, R"((?i:A))"s},
    simplifyTest{R"((?i)[a])"s, R"((?i:A))"s},
    simplifyTest{R"((?i)K)"s, R"((?i:K))"s},
    simplifyTest{R"((?i)k)"s, R"((?i:K))"s},
    simplifyTest{R"((?i)\x{212a})"s, "(?i:K)"s},
    simplifyTest{R"((?i)[K])"s, "[KkK]"s},
    simplifyTest{R"((?i)[k])"s, "[KkK]"s},
    simplifyTest{R"((?i)[\x{212a}])"s, "[KkK]"s},
    simplifyTest{R"((?i)[a-z])"s, "[A-Za-zſK]"s},
    simplifyTest{R"((?i)[\x00-\x{FFFD}])"s, "[\\x00-�]"s},
    simplifyTest{R"((?i)[\x00-\x{10FFFF}])"s, R"((?s:.))"s},
    simplifyTest{R"((a|b|c|))"s, R"(([a-c]|(?:)))"s},
    simplifyTest{R"((a|b|))"s, R"(([ab]|(?:)))"s},
    simplifyTest{R"((|))"s, R"(())"s},
    simplifyTest{R"(a())"s, R"(a())"s},
    simplifyTest{R"((()|()))"s, R"((()|()))"s},
    simplifyTest{R"((a|))"s, R"((a|(?:)))"s},
    simplifyTest{R"(ab()cd())"s, R"(ab()cd())"s},
    simplifyTest{R"(())"s, R"(())"s},
    simplifyTest{R"(()*)"s, R"(()*)"s},
    simplifyTest{R"(()+)"s, R"(()+)"s},
    simplifyTest{R"(()?)"s, R"(()?)"s},
    simplifyTest{R"((){0})"s, R"((?:))"s},
    simplifyTest{R"((){1})"s, R"(())"s},
    simplifyTest{R"((){1,})"s, R"(()+)"s},
    simplifyTest{R"((){0,2})"s, R"((?:()()?)?)"s}});
  progTests = slice<std::string>::of({"a"s,
    "[A-M][n-z]"s,
    ""s,
    "a?"s,
    "a??"s,
    "a+"s,
    "a+?"s,
    "a*"s,
    "a*?"s,
    "a+b+"s,
    "(a+)(b+)"s,
    "a+|b+"s,
    "A[Aa]"s,
    "(?:(?:^).)"s,
    "(?:|a)+"s,
    "(?:|a)*"s,
    R"((?i)k\x{212a}ſ)"s,
    R"(\bx\B$)"s,
    "[^a]日+"s,
    R"((?s).)"s});
  co_return;
}
