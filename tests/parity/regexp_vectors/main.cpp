#include <eo/embed.h>
#include <eo/fmt.h>
#include <eo/regexp.h>
#include <eo/regexp/syntax.h>
#include <eo/strconv.h>
#include <eo/strings.h>
#include <eo/unicode/utf8.h>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

struct digest;

// Go 1.26's regexp test vectors, driven as regexp/exec_test.go drives them: RE2's search and
// exhaustive logs (TestRE2Search, TestRE2Exhaustive) and Glenn Fowler's POSIX tests (TestFowler).
// The files in testdata are copied from Go's src/regexp/testdata; re2-exhaustive-sample.txt holds
// every stanza of re2-exhaustive.txt with all of its strings and every 128th regexp with its results.
// The program prints what the regexp package computes and whether it agrees with the files.

// An FNV-1a hash of everything a run computes.
struct digest {
  static constexpr std::string_view _eo_name = "main.digest";

  uint64_t h{};

  auto operator==(const digest&) const -> bool = default;

  static void add(ptr<digest> d, std::string s);

  using _eo_methods = eo::methods<eo::method<&digest::add, "add">>;
};

auto _eo_embed_re2Search() -> std::span<const eo::embed::file>;
auto _eo_embed_re2Exhaustive() -> std::span<const eo::embed::file>;
auto _eo_embed_basicDat() -> std::span<const eo::embed::file>;
auto _eo_embed_nullsubexprDat() -> std::span<const eo::embed::file>;
auto _eo_embed_repetitionDat() -> std::span<const eo::embed::file>;

std::string re2Search = embed::string_of(_eo_embed_re2Search());

std::string re2Exhaustive = embed::string_of(_eo_embed_re2Exhaustive());

std::string basicDat = embed::string_of(_eo_embed_basicDat());

std::string nullsubexprDat = embed::string_of(_eo_embed_nullsubexprDat());

std::string repetitionDat = embed::string_of(_eo_embed_repetitionDat());

ptr<regexp::Regexp> notab{};

auto parseFowlerResult(std::string s) -> std::tuple<bool, bool, bool, slice<int64_t>>;

// lines splits a file into lines as bufio.Scanner with ScanLines does: without the newline and a
// carriage return before it, and without an empty last line.
auto lines(std::string data) -> slice<std::string> {
  auto out = strings::Split(data, "\n"s);
  if (eo::len(out) > 0 && eo::at(out, eo::len(out) - 1) == ""s) {
    out = eo::subslice(out, 0, eo::len(out) - 1);
  }
  for (auto [i, line] : eo::range(out)) {
    if (eo::len(line) > 0 && eo::at(line, eo::len(line) - 1) == '\r') {
      eo::at(out, i) = eo::substr(line, 0, eo::len(line) - 1);
    }
  }
  return out;
}

void digest::add(ptr<digest> d, std::string s) {
  for (auto i = int64_t{0}; i < eo::len(s); i++) {
    d->h ^= uint64_t(eo::at(s, i));
    d->h *= uint64_t{1099511628211u};
  }
  d->h ^= 0xff;
  d->h *= uint64_t{1099511628211u};
}

// formatResult writes a match as the RE2 logs do: - for no match, and otherwise its pairs separated
// by spaces, with - for an unmatched pair.
auto formatResult(slice<int64_t> m) -> std::string {
  if (m == nullptr) {
    return "-"s;
  }
  strings::Builder b;
  for (auto i = int64_t{0}; i + 1 < eo::len(m); i += 2) {
    if (i > 0) {
      b.WriteByte(32);
    }
    if (eo::at(m, i) < 0) {
      b.WriteByte(45);
      continue;
    }
    b.WriteString(strconv::Itoa(eo::at(m, i)));
    b.WriteByte(45);
    b.WriteString(strconv::Itoa(eo::at(m, i + 1)));
  }
  return b.String();
}

auto isSingleBytes(std::string s) -> bool {
  for (auto [_eo_range_key, c] : eo::range(s)) {
    if (c >= utf8::RuneSelf) {
      return false;
    }
  }
  return true;
}

auto tryCompile(std::string s) -> std::tuple<ptr<regexp::Regexp>, error> {
  ptr<regexp::Regexp> re{};
  error err{};
  eo_defer_scope;
  try {
    // Protect against panic during Compile.
    eo_defer([&] {
      if (auto r = recover(); r != nullptr) {
        err = fmt::Errorf("panic: %v"s, r);
      }
    });
    std::tie(re, err) = regexp::Compile(s);
    eo_defer_run;
    return {re, err};
  } catch (...) {
    eo_defer_panic;
  }
  return {re, err};
}

auto longest(ptr<regexp::Regexp> re) -> ptr<regexp::Regexp> {
  auto l = regexp::Regexp::Copy(re);
  regexp::Regexp::Longest(l);
  return l;
}

// printStanza prints the counts and the digest so far after each stanza of a run that is not
// verbose.
void printStanza(
  std::string file, int64_t stanza, int64_t ncase, int64_t nfail, int64_t nskip, uint64_t h, bool verbose) {
  if (!verbose && stanza > 0) {
    fmt::Printf("%s stanza %d: cases %d fail %d skip %d digest %016x\n"s, file, stanza, ncase, nfail, nskip, h);
  }
}

// testRE2 runs the four searches of exec_test.go's run and match tables: full, partial, full
// longest, and partial longest. A verbose run prints each result line, and the other prints a digest
// per stanza.
void testRE2(std::string file, std::string data, bool verbose) {
  slice<std::string> str;
  slice<std::string> input;
  bool inStrings{};
  ptr<regexp::Regexp> re;
  ptr<regexp::Regexp> refull;
  ptr<regexp::Regexp> relong;
  ptr<regexp::Regexp> refullong;
  int64_t nfail{};
  int64_t ncase{};
  int64_t nskip{};
  int64_t stanza{};
  digest d{};
  for (auto [i, line] : eo::range(lines(data))) {
    auto lineno = i + 1;
    if (line == ""s) {
      fmt::Printf("%s:%d: unexpected blank line\n"s, file, lineno);
      return;
    } else if (eo::at(line, 0) == '#') {
      continue;
    } else if ('A' <= eo::at(line, 0) && eo::at(line, 0) <= 'Z') {
      // Test name.
      if (verbose) {
        fmt::Println(line);
      }
      continue;
    } else if (line == "strings"s) {
      printStanza(file, stanza, ncase, nfail, nskip, d.h, verbose);
      stanza++;
      str = eo::subslice(str, 0, 0);
      inStrings = true;
    } else if (line == "regexps"s) {
      inStrings = false;
    } else if (eo::at(line, 0) == '"') {
      auto [q, err] = strconv::Unquote(line);
      if (err != nullptr) {
        fmt::Printf("%s:%d: unquote %s: %v\n"s, file, lineno, line, err);
        return;
      }
      if (inStrings) {
        str = eo::append(str, {q});
        continue;
      }
      // Is a regexp.
      if (eo::len(input) != 0) {
        fmt::Printf("%s:%d: out of sync: have %d strings left before %#q\n"s, file, lineno, eo::len(input), q);
        return;
      }
      std::tie(re, err) = tryCompile(q);
      if (err != nullptr) {
        digest::add(ref(d), err.Error());
        if (err.Error() == "error parsing regexp: invalid escape sequence: `\\C`"s) {
          // We don't and likely never will support \C; keep going.
          continue;
        }
        fmt::Printf("%s:%d: compile %#q: %v\n"s, file, lineno, q, err);
        nfail++;
        continue;
      }
      auto full = R"(\A(?:)"s + q + R"()\z)"s;
      std::tie(refull, err) = tryCompile(full);
      if (err != nullptr) {
        fmt::Printf("%s:%d: compile full %#q: %v\n"s, file, lineno, full, err);
        return;
      }
      relong = longest(re);
      refullong = longest(refull);
      input = str;
    } else if (eo::at(line, 0) == '-' || ('0' <= eo::at(line, 0) && eo::at(line, 0) <= '9')) {
      // A sequence of match results.
      ncase++;
      if (re == nullptr) {
        // Failed to compile: skip results.
        continue;
      }
      if (eo::len(input) == 0) {
        fmt::Printf("%s:%d: out of sync: no input remaining\n"s, file, lineno);
        return;
      }
      std::string text{};
      std::tie(text, input) = std::tuple<std::string, slice<std::string>>{eo::at(input, 0), eo::subslice(input, 1)};
      if (!isSingleBytes(text) && strings::Contains(regexp::Regexp::String(re), R"(\B)"s)) {
        // RE2's \B considers every byte position, so it sees 'not word boundary' in the middle of
        // UTF-8 sequences. This package only considers the positions between runes, so it
        // disagrees. Skip those cases.
        nskip++;
        continue;
      }
      auto _eo_call_0 = regexp::Regexp::FindStringSubmatchIndex(refull, text);
      auto _eo_call_1 = formatResult(_eo_call_0);
      auto _eo_call_2 = regexp::Regexp::FindStringSubmatchIndex(re, text);
      auto _eo_call_3 = formatResult(_eo_call_2);
      auto _eo_call_4 = regexp::Regexp::FindStringSubmatchIndex(refullong, text);
      auto _eo_call_5 = formatResult(_eo_call_4);
      auto _eo_call_6 = regexp::Regexp::FindStringSubmatchIndex(relong, text);
      auto _eo_call_7 = formatResult(_eo_call_6);
      auto have = _eo_call_1 + ";"s + _eo_call_3 + ";"s + _eo_call_5 + ";"s + _eo_call_7;
      // A RuneReader always runs the NFA, where a string may run the one-pass matcher or the
      // backtracker.
      auto _eo_call_8 = strings::NewReader(text);
      auto _eo_call_9 = regexp::Regexp::FindReaderSubmatchIndex(refull, _eo_call_8);
      auto _eo_call_10 = formatResult(_eo_call_9);
      auto _eo_call_11 = strings::NewReader(text);
      auto _eo_call_12 = regexp::Regexp::FindReaderSubmatchIndex(re, _eo_call_11);
      auto _eo_call_13 = formatResult(_eo_call_12);
      auto _eo_call_14 = strings::NewReader(text);
      auto _eo_call_15 = regexp::Regexp::FindReaderSubmatchIndex(refullong, _eo_call_14);
      auto _eo_call_16 = formatResult(_eo_call_15);
      auto _eo_call_17 = strings::NewReader(text);
      auto _eo_call_18 = regexp::Regexp::FindReaderSubmatchIndex(relong, _eo_call_17);
      auto _eo_call_19 = formatResult(_eo_call_18);
      auto rhave = _eo_call_10 + ";"s + _eo_call_13 + ";"s + _eo_call_16 + ";"s + _eo_call_19;
      auto want = strings::Split(line, ";"s);
      auto _eo_call_20 = regexp::Regexp::MatchString(refull, text);
      auto _eo_call_21 = regexp::Regexp::MatchString(re, text);
      auto _eo_call_22 = regexp::Regexp::MatchString(refullong, text);
      auto _eo_call_23 = regexp::Regexp::MatchString(relong, text);
      auto matches = slice<bool>::of({_eo_call_20, _eo_call_21, _eo_call_22, _eo_call_23});
      auto ok = have == line && rhave == line;
      for (auto [k, m] : eo::range(matches)) {
        if (m != (eo::at(want, k) != "-"s)) {
          ok = false;
        }
      }
      digest::add(ref(d), have);
      digest::add(ref(d), rhave);
      digest::add(ref(d), fmt::Sprint(matches));
      if (!ok) {
        nfail++;
        fmt::Printf("%s:%d: %#q %#q: have %s %s %v, want %s\n"s, file, lineno, re, text, have, rhave, matches, line);
      } else if (verbose) {
        fmt::Printf("%d %#q %#q %s\n"s, lineno, re, text, have);
      }
    } else {
      fmt::Printf("%s:%d: out of sync: %s\n"s, file, lineno, line);
      return;
    }
  }
  if (eo::len(input) != 0) {
    fmt::Printf("%s: out of sync: have %d strings left at EOF\n"s, file, eo::len(input));
  }
  printStanza(file, stanza, ncase, nfail, nskip, d.h, verbose);
  fmt::Printf("%s: %d cases tested, %d failed, %d skipped, digest %016x\n"s, file, ncase, nfail, nskip, d.h);
}

// compileFowler compiles pattern with the flags syn, as exec_test.go's call of the unexported
// compile(pattern, syn, true) does: the regexp/syntax tree, printed in Perl syntax, compiled with
// leftmost-longest matching.
auto compileFowler(std::string pattern, syntax::Flags syn) -> std::tuple<ptr<regexp::Regexp>, error> {
  auto [parsed, err] = syntax::Parse(pattern, syn);
  if (err != nullptr) {
    return {nullptr, err};
  }
  ptr<regexp::Regexp> re{};
  std::tie(re, err) = regexp::Compile(syntax::Regexp::String(parsed));
  if (err != nullptr) {
    return {nullptr, err};
  }
  regexp::Regexp::Longest(re);
  return {re, nullptr};
}

void testFowler(std::string file, std::string data) {
  auto lastRegexp = ""s;
  auto npass = int64_t{0};
  auto nfail = int64_t{0};
  for (auto [i, line] : eo::range(lines(data))) {
    auto lineno = i + 1;
    // A line may be blank, a comment beginning with #, or a test specification of five fields
    // separated by one or more tabs. NULL denotes the empty string and NIL denotes the 0 pointer.
    if (line == ""s || eo::at(line, 0) == '#') {
      continue;
    }
    auto field = regexp::Regexp::FindAllString(notab, line, -1);
    auto skip = false;
    for (auto [j, f] : eo::range(field)) {
      if (f == "NULL"s) {
        eo::at(field, j) = ""s;
      }
      if (f == "NIL"s) {
        skip = true;
        break;
      }
    }
    if (skip || eo::len(field) == 0) {
      fmt::Printf("%s:%d: skip: %s\n"s, file, lineno, line);
      continue;
    }

    // Field 1: the regex(3) flags to apply, one character per REG_feature flag.
    auto flag = eo::at(field, 0);
    if (auto _eo_switch = eo::at(flag, 0); _eo_switch == '?' || _eo_switch == '&' || _eo_switch == '|' ||
        _eo_switch == ';' || _eo_switch == '{' || _eo_switch == '}') {
      // Ignore all the control operators. Just run everything.
      flag = eo::substr(flag, 1);
      if (flag == ""s) {
        continue;
      }
    } else if (_eo_switch == ':') {
      bool ok{};
      if (std::tie(std::ignore, flag, ok) = strings::Cut(eo::substr(flag, 1), ":"s); !ok) {
        fmt::Printf("%s:%d: skip: %s\n"s, file, lineno, line);
        continue;
      }
    } else if (_eo_switch == 'C' || _eo_switch == 'N' || _eo_switch == 'T' || _eo_switch == '0' || _eo_switch == '1' ||
      _eo_switch == '2' || _eo_switch == '3' || _eo_switch == '4' || _eo_switch == '5' || _eo_switch == '6' ||
      _eo_switch == '7' || _eo_switch == '8' || _eo_switch == '9') {
      fmt::Printf("%s:%d: skip: %s\n"s, file, lineno, line);
      continue;
    }

    // Can check field count now that we've handled the myriad comment formats.
    if (eo::len(field) < 4) {
      fmt::Printf("%s:%d: too few fields: %s\n"s, file, lineno, line);
      continue;
    }

    // Expand C escapes (a.k.a. Go escapes).
    if (strings::Contains(flag, "$"s)) {
      auto f = R"(")"s + eo::at(field, 1) + R"(")"s;
      auto [u1, err] = strconv::Unquote(f);
      if (err != nullptr) {
        fmt::Printf("%s:%d: cannot unquote %s\n"s, file, lineno, f);
      }
      eo::at(field, 1) = u1;
      f = R"(")"s + eo::at(field, 2) + R"(")"s;
      auto [u2, err2] = strconv::Unquote(f);
      if (err2 != nullptr) {
        fmt::Printf("%s:%d: cannot unquote %s\n"s, file, lineno, f);
      }
      eo::at(field, 2) = u2;
    }

    // Field 2: the regular expression pattern; SAME uses the pattern from the previous
    // specification.
    if (eo::at(field, 1) == "SAME"s) {
      eo::at(field, 1) = lastRegexp;
    }
    lastRegexp = eo::at(field, 1);

    // Field 3: the string to match.
    auto text = eo::at(field, 2);

    // Field 4: the test outcome...
    auto [ok, shouldCompile, shouldMatch, pos] = parseFowlerResult(eo::at(field, 3));
    if (!ok) {
      fmt::Printf("%s:%d: cannot parse result %#q\n"s, file, lineno, eo::at(field, 3));
      continue;
    }

    // Run test once for each specified capital letter mode that we support.
    for (auto [_eo_range_key, c] : eo::range(flag)) {
      auto pattern = eo::at(field, 1);
      auto syn = syntax::Flags{4};
      if (c != 'E' && c != 'L') {
        continue;
      }
      if (c == 'L') {
        // literal
        pattern = regexp::QuoteMeta(pattern);
      }
      for (auto [_eo_range_key, c2] : eo::range(flag)) {
        if (c2 == 'i') {
          syn |= syntax::FoldCase;
        }
      }

      auto [re, err] = compileFowler(pattern, syn);
      // CompilePOSIX is the exported form of the mode without ClassNL and FoldCase.
      auto [posix, perr] = regexp::CompilePOSIX(pattern);
      if (err != nullptr) {
        fmt::Printf("%s:%d: %c %#q: %v %v %v\n"s, file, lineno, c, pattern, err, shouldCompile, perr != nullptr);
        if (shouldCompile) {
          nfail++;
        } else {
          npass++;
        }
        continue;
      }
      if (!shouldCompile) {
        fmt::Printf("%s:%d: %c %#q should not compile\n"s, file, lineno, c, pattern);
        nfail++;
        continue;
      }
      auto match = regexp::Regexp::MatchString(re, text);
      auto have = regexp::Regexp::FindStringSubmatchIndex(re, text);
      auto rhave = regexp::Regexp::FindReaderSubmatchIndex(re, strings::NewReader(text));
      slice<int64_t> phave;
      if (perr == nullptr) {
        phave = regexp::Regexp::FindStringSubmatchIndex(posix, text);
      }
      fmt::Printf("%s:%d: %c %#q %#q: %v %v %v %v"s, file, lineno, c, pattern, text, match, have, rhave, phave);
      auto _eo_call_0 = match != shouldMatch || (eo::len(have) > 0) != match;
      if (!_eo_call_0) {
        auto _eo_call_1 = fmt::Sprint(rhave);
        auto _eo_call_2 = fmt::Sprint(have);
        _eo_call_0 = _eo_call_1 != _eo_call_2;
      }
      if (_eo_call_0) {
        fmt::Printf(" FAIL match, want %v\n"s, shouldMatch);
        nfail++;
        continue;
      }
      if (eo::len(have) > eo::len(pos)) {
        have = eo::subslice(have, 0, eo::len(pos));
      }
      auto same = eo::len(have) == eo::len(pos);
      for (auto k = int64_t{0}; same && k < eo::len(have); k++) {
        same = eo::at(have, k) == eo::at(pos, k);
      }
      if (!same) {
        fmt::Printf(" FAIL want %v\n"s, pos);
        nfail++;
        continue;
      }
      fmt::Println(" ok"s);
      npass++;
    }
  }
  fmt::Printf("%s: %d passed, %d failed\n"s, file, npass, nfail);
}

auto parseFowlerResult(std::string s) -> std::tuple<bool, bool, bool, slice<int64_t>> {
  bool ok{};
  bool compiled{};
  bool matched{};
  slice<int64_t> pos{};
  // Field 4: the test outcome. This is either one of the posix error codes (with REG_ omitted) or
  // the match array, a list of (m,n) entries with m and n being first and last+1 positions in the
  // field 3 string, or NULL if REG_NOSUB is in effect and success is expected.
  if (s == ""s) {
    // Match with no position information.
    ok = true;
    compiled = true;
    matched = true;
    return {ok, compiled, matched, pos};
  } else if (s == "NOMATCH"s) {
    // Match failure.
    ok = true;
    compiled = true;
    matched = false;
    return {ok, compiled, matched, pos};
  } else if ('A' <= eo::at(s, 0) && eo::at(s, 0) <= 'Z') {
    // All the other error codes are compile errors.
    ok = true;
    compiled = false;
    return {ok, compiled, matched, pos};
  }
  compiled = true;

  slice<int64_t> x;
  while (s != ""s) {
    uint8_t end = 41;
    if (eo::len(x) % 2 == 0) {
      if (eo::at(s, 0) != '(') {
        ok = false;
        return {ok, compiled, matched, pos};
      }
      s = eo::substr(s, 1);
      end = 44;
    }
    auto i = int64_t{0};
    while (i < eo::len(s) && eo::at(s, i) != end) {
      i++;
    }
    if (i == 0 || i == eo::len(s)) {
      ok = false;
      return {ok, compiled, matched, pos};
    }
    auto v = int64_t{-1};
    error err{};
    if (eo::substr(s, 0, i) != "?"s) {
      std::tie(v, err) = strconv::Atoi(eo::substr(s, 0, i));
      if (err != nullptr) {
        ok = false;
        return {ok, compiled, matched, pos};
      }
    }
    x = eo::append(x, {v});
    s = eo::substr(s, i + 1);
  }
  if (eo::len(x) % 2 != 0) {
    ok = false;
    return {ok, compiled, matched, pos};
  }
  ok = true;
  matched = true;
  pos = x;
  return {ok, compiled, matched, pos};
}

func<> eo_main() {
  testRE2("re2-search.txt"s, re2Search, true);
  testRE2("re2-exhaustive-sample.txt"s, re2Exhaustive, false);
  testFowler("basic.dat"s, basicDat);
  testFowler("nullsubexpr.dat"s, nullsubexprDat);
  testFowler("repetition.dat"s, repetitionDat);
  co_return;
}

func<> eo_init() {
  notab = regexp::MustCompilePOSIX(R"([^\t]+)"s);
  co_return;
}
