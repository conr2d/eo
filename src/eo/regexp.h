// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#pragma once

#include <eo/core.h>
#include <eo/errors.h>
#include <eo/io.h>
#include <eo/regexp/syntax.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

// Go's regexp, ported from Go 1.26's regexp.go, exec.go, backtrack.go, and onepass.go, with Go's three
// matching engines: the one-pass matcher, the bounded backtracker, and the NFA, chosen as Go chooses
// them. The definitions are in src/eo/regexp/regexp.cpp.

namespace eo::regexp {

namespace detail {

  // A onePassInst is a single instruction in a one-pass regular expression program. It is the same as
  // syntax.Inst except for the new 'Next' field.
  struct onePassInst {
    syntax::Inst Inst{};
    slice<uint32_t> Next{};
  };

  // A onePassProg is a compiled one-pass regular expression program. It is the same as syntax.Prog
  // except for the use of onePassInst.
  struct onePassProg {
    slice<onePassInst> Inst{};
    int64_t Start{}; // index of start instruction
    int64_t NumCap{}; // number of InstCapture insts in re
  };

} // namespace detail

// Regexp is the representation of a compiled regular expression. A Regexp is safe for concurrent use
// by multiple goroutines, except for configuration methods, such as Longest.
struct Regexp {
  static constexpr std::string_view _eo_name = "regexp.Regexp";

  std::string expr{}; // as passed to Compile
  ptr<syntax::Prog> prog{}; // compiled program
  ptr<detail::onePassProg> onepass{}; // onepass program or nil
  int64_t numSubexp{};
  int64_t maxBitStateLen{};
  slice<std::string> subexpNames{};
  std::string prefix{}; // required prefix in unanchored matches
  slice<uint8_t> prefixBytes{}; // prefix, as a []byte
  int32_t prefixRune{}; // first rune in prefix
  uint32_t prefixEnd{}; // pc for last rune in prefix
  int64_t mpool{}; // pool for machines
  int64_t matchcap{}; // size of recorded match lengths
  bool prefixComplete{}; // prefix is the entire regexp
  syntax::EmptyOp cond{}; // empty-width conditions required at start of match
  int64_t minInputLen{}; // minimum length of the input in bytes

  // This field can be modified by the Longest method, but it is otherwise read-only.
  bool longest{}; // whether regexp prefers leftmost-longest match

  auto operator==(const Regexp&) const -> bool = default;

  static auto String(ptr<Regexp> re) -> std::string;
  static auto Copy(ptr<Regexp> re) -> ptr<Regexp>;
  static void Longest(ptr<Regexp> re);
  static auto NumSubexp(ptr<Regexp> re) -> int64_t;
  static auto SubexpNames(ptr<Regexp> re) -> slice<std::string>;
  static auto SubexpIndex(ptr<Regexp> re, std::string name) -> int64_t;
  static auto LiteralPrefix(ptr<Regexp> re) -> std::tuple<std::string, bool>;
  static auto MatchReader(ptr<Regexp> re, io::RuneReader r) -> bool;
  static auto MatchString(ptr<Regexp> re, std::string s) -> bool;
  static auto Match(ptr<Regexp> re, slice<uint8_t> b) -> bool;
  static auto ReplaceAllString(ptr<Regexp> re, std::string src, std::string repl) -> std::string;
  static auto ReplaceAllLiteralString(ptr<Regexp> re, std::string src, std::string repl) -> std::string;
  static auto ReplaceAllStringFunc(ptr<Regexp> re, std::string src, fn<std::string(std::string)> repl) -> std::string;
  static auto ReplaceAll(ptr<Regexp> re, slice<uint8_t> src, slice<uint8_t> repl) -> slice<uint8_t>;
  static auto ReplaceAllLiteral(ptr<Regexp> re, slice<uint8_t> src, slice<uint8_t> repl) -> slice<uint8_t>;
  static auto ReplaceAllFunc(
    ptr<Regexp> re, slice<uint8_t> src, fn<slice<uint8_t>(slice<uint8_t>)> repl) -> slice<uint8_t>;
  static auto Find(ptr<Regexp> re, slice<uint8_t> b) -> slice<uint8_t>;
  static auto FindIndex(ptr<Regexp> re, slice<uint8_t> b) -> slice<int64_t>;
  static auto FindString(ptr<Regexp> re, std::string s) -> std::string;
  static auto FindStringIndex(ptr<Regexp> re, std::string s) -> slice<int64_t>;
  static auto FindReaderIndex(ptr<Regexp> re, io::RuneReader r) -> slice<int64_t>;
  static auto FindSubmatch(ptr<Regexp> re, slice<uint8_t> b) -> slice<slice<uint8_t>>;
  static auto Expand(ptr<Regexp> re, slice<uint8_t> dst, slice<uint8_t> tmpl, slice<uint8_t> src, slice<int64_t> match)
    -> slice<uint8_t>;
  static auto ExpandString(
    ptr<Regexp> re, slice<uint8_t> dst, std::string tmpl, std::string src, slice<int64_t> match) -> slice<uint8_t>;
  static auto FindSubmatchIndex(ptr<Regexp> re, slice<uint8_t> b) -> slice<int64_t>;
  static auto FindStringSubmatch(ptr<Regexp> re, std::string s) -> slice<std::string>;
  static auto FindStringSubmatchIndex(ptr<Regexp> re, std::string s) -> slice<int64_t>;
  static auto FindReaderSubmatchIndex(ptr<Regexp> re, io::RuneReader r) -> slice<int64_t>;
  static auto FindAll(ptr<Regexp> re, slice<uint8_t> b, int64_t n) -> slice<slice<uint8_t>>;
  static auto FindAllIndex(ptr<Regexp> re, slice<uint8_t> b, int64_t n) -> slice<slice<int64_t>>;
  static auto FindAllString(ptr<Regexp> re, std::string s, int64_t n) -> slice<std::string>;
  static auto FindAllStringIndex(ptr<Regexp> re, std::string s, int64_t n) -> slice<slice<int64_t>>;
  static auto FindAllSubmatch(ptr<Regexp> re, slice<uint8_t> b, int64_t n) -> slice<slice<slice<uint8_t>>>;
  static auto FindAllSubmatchIndex(ptr<Regexp> re, slice<uint8_t> b, int64_t n) -> slice<slice<int64_t>>;
  static auto FindAllStringSubmatch(ptr<Regexp> re, std::string s, int64_t n) -> slice<slice<std::string>>;
  static auto FindAllStringSubmatchIndex(ptr<Regexp> re, std::string s, int64_t n) -> slice<slice<int64_t>>;
  static auto Split(ptr<Regexp> re, std::string s, int64_t n) -> slice<std::string>;
  static auto AppendText(ptr<Regexp> re, slice<uint8_t> b) -> std::tuple<slice<uint8_t>, error>;
  static auto MarshalText(ptr<Regexp> re) -> std::tuple<slice<uint8_t>, error>;
  static auto UnmarshalText(ptr<Regexp> re, slice<uint8_t> text) -> error;

  using _eo_methods = eo::methods<eo::method<&Regexp::String, "String">,
    eo::method<&Regexp::Copy, "Copy">,
    eo::method<&Regexp::Longest, "Longest">,
    eo::method<&Regexp::NumSubexp, "NumSubexp">,
    eo::method<&Regexp::SubexpNames, "SubexpNames">,
    eo::method<&Regexp::SubexpIndex, "SubexpIndex">,
    eo::method<&Regexp::LiteralPrefix, "LiteralPrefix">,
    eo::method<&Regexp::MatchReader, "MatchReader">,
    eo::method<&Regexp::MatchString, "MatchString">,
    eo::method<&Regexp::Match, "Match">,
    eo::method<&Regexp::ReplaceAllString, "ReplaceAllString">,
    eo::method<&Regexp::ReplaceAllLiteralString, "ReplaceAllLiteralString">,
    eo::method<&Regexp::ReplaceAllStringFunc, "ReplaceAllStringFunc">,
    eo::method<&Regexp::ReplaceAll, "ReplaceAll">,
    eo::method<&Regexp::ReplaceAllLiteral, "ReplaceAllLiteral">,
    eo::method<&Regexp::ReplaceAllFunc, "ReplaceAllFunc">,
    eo::method<&Regexp::Find, "Find">,
    eo::method<&Regexp::FindIndex, "FindIndex">,
    eo::method<&Regexp::FindString, "FindString">,
    eo::method<&Regexp::FindStringIndex, "FindStringIndex">,
    eo::method<&Regexp::FindReaderIndex, "FindReaderIndex">,
    eo::method<&Regexp::FindSubmatch, "FindSubmatch">,
    eo::method<&Regexp::Expand, "Expand">,
    eo::method<&Regexp::ExpandString, "ExpandString">,
    eo::method<&Regexp::FindSubmatchIndex, "FindSubmatchIndex">,
    eo::method<&Regexp::FindStringSubmatch, "FindStringSubmatch">,
    eo::method<&Regexp::FindStringSubmatchIndex, "FindStringSubmatchIndex">,
    eo::method<&Regexp::FindReaderSubmatchIndex, "FindReaderSubmatchIndex">,
    eo::method<&Regexp::FindAll, "FindAll">,
    eo::method<&Regexp::FindAllIndex, "FindAllIndex">,
    eo::method<&Regexp::FindAllString, "FindAllString">,
    eo::method<&Regexp::FindAllStringIndex, "FindAllStringIndex">,
    eo::method<&Regexp::FindAllSubmatch, "FindAllSubmatch">,
    eo::method<&Regexp::FindAllSubmatchIndex, "FindAllSubmatchIndex">,
    eo::method<&Regexp::FindAllStringSubmatch, "FindAllStringSubmatch">,
    eo::method<&Regexp::FindAllStringSubmatchIndex, "FindAllStringSubmatchIndex">,
    eo::method<&Regexp::Split, "Split">,
    eo::method<&Regexp::AppendText, "AppendText">,
    eo::method<&Regexp::MarshalText, "MarshalText">,
    eo::method<&Regexp::UnmarshalText, "UnmarshalText">>;
};

// Compile parses a regular expression and returns, if successful, a Regexp object that can be used to
// match against text, with leftmost-first semantics.
auto Compile(std::string expr) -> std::tuple<ptr<Regexp>, error>;

// CompilePOSIX is like Compile but restricts the regular expression to POSIX ERE (egrep) syntax and
// changes the match semantics to leftmost-longest.
auto CompilePOSIX(std::string expr) -> std::tuple<ptr<Regexp>, error>;

// MustCompile is like Compile but panics if the expression cannot be parsed.
auto MustCompile(std::string str) -> ptr<Regexp>;

// MustCompilePOSIX is like CompilePOSIX but panics if the expression cannot be parsed.
auto MustCompilePOSIX(std::string str) -> ptr<Regexp>;

// MatchReader reports whether the text returned by the io.RuneReader contains any match of the
// regular expression pattern.
auto MatchReader(std::string pattern, io::RuneReader r) -> std::tuple<bool, error>;

// MatchString reports whether the string s contains any match of the regular expression pattern.
auto MatchString(std::string pattern, std::string s) -> std::tuple<bool, error>;

// Match reports whether the byte slice b contains any match of the regular expression pattern.
auto Match(std::string pattern, slice<uint8_t> b) -> std::tuple<bool, error>;

// QuoteMeta returns a string that escapes all regular expression metacharacters inside the argument
// text; the returned string is a regular expression matching the literal text.
auto QuoteMeta(std::string s) -> std::string;

} // namespace eo::regexp
