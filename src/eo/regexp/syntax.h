// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#pragma once

#include <eo/core.h>
#include <eo/errors.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

// Go's regexp/syntax, ported from Go 1.26's regexp/syntax: the parser, the syntax tree with its String,
// Simplify, Equal, MaxCap, and CapNames, and the compiler to a Prog. The definitions are in
// src/eo/regexp/syntax.cpp.

namespace eo::syntax {

struct Regexp;
struct Prog;
struct Inst;

// An ErrorCode describes a failure to parse a regular expression.
struct ErrorCode : eo::defined<ErrorCode, std::string> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "syntax.ErrorCode";

  static auto String(ErrorCode e) -> std::string;

  using _eo_methods = eo::methods<eo::method<&ErrorCode::String, "String">>;
};

// An Error describes a failure to parse a regular expression and gives the offending expression. Go's
// type is syntax.Error, which has a method of its own name, so the C++ type is Error_.
struct Error_ {
  static constexpr std::string_view _eo_name = "syntax.Error";

  ErrorCode Code{};
  std::string Expr{};

  auto operator==(const Error_&) const -> bool = default;

  static auto Error(ptr<Error_> e) -> std::string;

  using _eo_methods = eo::methods<eo::method<&Error_::Error, "Error">>;
};

// Unexpected error
inline const ErrorCode ErrInternalError = ErrorCode{std::string{"regexp/syntax: internal error"}};

// Parse errors
inline const ErrorCode ErrInvalidCharClass = ErrorCode{std::string{"invalid character class"}};
inline const ErrorCode ErrInvalidCharRange = ErrorCode{std::string{"invalid character class range"}};
inline const ErrorCode ErrInvalidEscape = ErrorCode{std::string{"invalid escape sequence"}};
inline const ErrorCode ErrInvalidNamedCapture = ErrorCode{std::string{"invalid named capture"}};
inline const ErrorCode ErrInvalidPerlOp = ErrorCode{std::string{"invalid or unsupported Perl syntax"}};
inline const ErrorCode ErrInvalidRepeatOp = ErrorCode{std::string{"invalid nested repetition operator"}};
inline const ErrorCode ErrInvalidRepeatSize = ErrorCode{std::string{"invalid repeat count"}};
inline const ErrorCode ErrInvalidUTF8 = ErrorCode{std::string{"invalid UTF-8"}};
inline const ErrorCode ErrMissingBracket = ErrorCode{std::string{"missing closing ]"}};
inline const ErrorCode ErrMissingParen = ErrorCode{std::string{"missing closing )"}};
inline const ErrorCode ErrMissingRepeatArgument = ErrorCode{std::string{"missing argument to repetition operator"}};
inline const ErrorCode ErrTrailingBackslash = ErrorCode{std::string{"trailing backslash at end of expression"}};
inline const ErrorCode ErrUnexpectedParen = ErrorCode{std::string{"unexpected )"}};
inline const ErrorCode ErrNestingDepth = ErrorCode{std::string{"expression nests too deeply"}};
inline const ErrorCode ErrLarge = ErrorCode{std::string{"expression too large"}};

// Flags control the behavior of the parser and record information about regexp context.
struct Flags : eo::defined<Flags, uint16_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "syntax.Flags";
};

inline constexpr Flags FoldCase = Flags{1}; // case-insensitive match
inline constexpr Flags Literal = Flags{2}; // treat pattern as literal string
inline constexpr Flags ClassNL = Flags{4}; // allow character classes like [^a-z] and [[:space:]] to match newline
inline constexpr Flags DotNL = Flags{8}; // allow . to match newline
inline constexpr Flags OneLine = Flags{16}; // treat ^ and $ as only matching at beginning and end of text
inline constexpr Flags NonGreedy = Flags{32}; // make repetition operators default to non-greedy
inline constexpr Flags PerlX = Flags{64}; // allow Perl extensions
inline constexpr Flags UnicodeGroups = Flags{128}; // allow \p{Han}, \P{Han} for Unicode group and negation
inline constexpr Flags WasDollar = Flags{256}; // regexp OpEndText was $, not \z
inline constexpr Flags Simple = Flags{512}; // regexp contains no counted repetition
inline constexpr Flags MatchNL = Flags{12};
inline constexpr Flags Perl = Flags{212}; // as close to Perl as possible
inline constexpr Flags POSIX = Flags{0}; // POSIX syntax

// An Op is a single regular expression operator.
struct Op : eo::defined<Op, uint8_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "syntax.Op";

  static auto String(Op i) -> std::string;

  using _eo_methods = eo::methods<eo::method<&Op::String, "String">>;
};

inline constexpr Op OpNoMatch = Op{1}; // matches no strings
inline constexpr Op OpEmptyMatch = Op{2}; // matches empty string
inline constexpr Op OpLiteral = Op{3}; // matches Runes sequence
inline constexpr Op OpCharClass = Op{4}; // matches Runes interpreted as range pair list
inline constexpr Op OpAnyCharNotNL = Op{5}; // matches any character except newline
inline constexpr Op OpAnyChar = Op{6}; // matches any character
inline constexpr Op OpBeginLine = Op{7}; // matches empty string at beginning of line
inline constexpr Op OpEndLine = Op{8}; // matches empty string at end of line
inline constexpr Op OpBeginText = Op{9}; // matches empty string at beginning of text
inline constexpr Op OpEndText = Op{10}; // matches empty string at end of text
inline constexpr Op OpWordBoundary = Op{11}; // matches word boundary `\b`
inline constexpr Op OpNoWordBoundary = Op{12}; // matches word non-boundary `\B`
inline constexpr Op OpCapture = Op{13}; // capturing subexpression with index Cap, optional name Name
inline constexpr Op OpStar = Op{14}; // matches Sub[0] zero or more times
inline constexpr Op OpPlus = Op{15}; // matches Sub[0] one or more times
inline constexpr Op OpQuest = Op{16}; // matches Sub[0] zero or one times
inline constexpr Op OpRepeat = Op{17}; // matches Sub[0] at least Min times, at most Max (Max == -1 is no limit)
inline constexpr Op OpConcat = Op{18}; // matches concatenation of Subs
inline constexpr Op OpAlternate = Op{19}; // matches alternation of Subs

// A Regexp is a node in a regular expression syntax tree. Sub0 and Rune0 are Go's storage for a short
// Sub and Rune; Eo gives a short Sub or Rune a backing array of the same capacity of its own instead,
// because a slice of a field of the node would keep the node alive forever, so Sub0 and Rune0 stay
// zero.
struct Regexp {
  static constexpr std::string_view _eo_name = "syntax.Regexp";

  syntax::Op Op{}; // operator
  syntax::Flags Flags{};
  slice<ptr<Regexp>> Sub{}; // subexpressions, if any
  std::array<ptr<Regexp>, 1> Sub0{}; // storage for short Sub
  slice<int32_t> Rune{}; // matched runes, for OpLiteral, OpCharClass
  std::array<int32_t, 2> Rune0{}; // storage for short Rune
  int64_t Min{}, Max{}; // min, max for OpRepeat
  int64_t Cap{}; // capturing index, for OpCapture
  std::string Name{}; // capturing name, for OpCapture

  auto operator==(const Regexp&) const -> bool = default;

  static auto Equal(ptr<Regexp> x, ptr<Regexp> y) -> bool;
  static auto String(ptr<Regexp> re) -> std::string;
  static auto MaxCap(ptr<Regexp> re) -> int64_t;
  static auto CapNames(ptr<Regexp> re) -> slice<std::string>;
  static auto Simplify(ptr<Regexp> re) -> ptr<Regexp>;

  using _eo_methods = eo::methods<eo::method<&Regexp::Equal, "Equal">,
    eo::method<&Regexp::String, "String">,
    eo::method<&Regexp::MaxCap, "MaxCap">,
    eo::method<&Regexp::CapNames, "CapNames">,
    eo::method<&Regexp::Simplify, "Simplify">>;
};

// Parse parses a regular expression string s, controlled by the specified Flags, and returns a
// regular expression parse tree.
auto Parse(std::string s, Flags flags) -> std::tuple<ptr<Regexp>, error>;

// An InstOp is an instruction opcode.
struct InstOp : eo::defined<InstOp, uint8_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "syntax.InstOp";

  static auto String(InstOp i) -> std::string;

  using _eo_methods = eo::methods<eo::method<&InstOp::String, "String">>;
};

inline constexpr InstOp InstAlt = InstOp{0};
inline constexpr InstOp InstAltMatch = InstOp{1};
inline constexpr InstOp InstCapture = InstOp{2};
inline constexpr InstOp InstEmptyWidth = InstOp{3};
inline constexpr InstOp InstMatch = InstOp{4};
inline constexpr InstOp InstFail = InstOp{5};
inline constexpr InstOp InstNop = InstOp{6};
inline constexpr InstOp InstRune = InstOp{7};
inline constexpr InstOp InstRune1 = InstOp{8};
inline constexpr InstOp InstRuneAny = InstOp{9};
inline constexpr InstOp InstRuneAnyNotNL = InstOp{10};

// An EmptyOp specifies a kind or mixture of zero-width assertions.
struct EmptyOp : eo::defined<EmptyOp, uint8_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "syntax.EmptyOp";
};

inline constexpr EmptyOp EmptyBeginLine = EmptyOp{1};
inline constexpr EmptyOp EmptyEndLine = EmptyOp{2};
inline constexpr EmptyOp EmptyBeginText = EmptyOp{4};
inline constexpr EmptyOp EmptyEndText = EmptyOp{8};
inline constexpr EmptyOp EmptyWordBoundary = EmptyOp{16};
inline constexpr EmptyOp EmptyNoWordBoundary = EmptyOp{32};

// IsWordChar reports whether r is considered a "word character" during the evaluation of the \b and
// \B zero-width assertions. These assertions are ASCII-only: the word characters are [A-Za-z0-9_].
inline auto IsWordChar(int32_t r) -> bool {
  return ('a' <= r && r <= 'z') || ('A' <= r && r <= 'Z') || ('0' <= r && r <= '9') || r == '_';
}

// EmptyOpContext returns the zero-width assertions satisfied at the position between the runes r1
// and r2. Passing r1 == -1 indicates that the position is at the beginning of the text. Passing
// r2 == -1 indicates that the position is at the end of the text.
inline auto EmptyOpContext(int32_t r1, int32_t r2) -> EmptyOp {
  auto op = EmptyNoWordBoundary;
  uint8_t boundary = 0;
  if (IsWordChar(r1)) {
    boundary = 1;
  } else if (r1 == '\n') {
    op = op | EmptyBeginLine;
  } else if (r1 < 0) {
    op = op | EmptyBeginText | EmptyBeginLine;
  }
  if (IsWordChar(r2)) {
    boundary ^= 1;
  } else if (r2 == '\n') {
    op = op | EmptyEndLine;
  } else if (r2 < 0) {
    op = op | EmptyEndText | EmptyEndLine;
  }
  if (boundary != 0) { // IsWordChar(r1) != IsWordChar(r2)
    op = op ^ (EmptyWordBoundary | EmptyNoWordBoundary);
  }
  return op;
}

// An Inst is a single instruction in a regular expression program.
struct Inst {
  static constexpr std::string_view _eo_name = "syntax.Inst";

  InstOp Op{};
  uint32_t Out{}; // all but InstMatch, InstFail
  uint32_t Arg{}; // InstAlt, InstAltMatch, InstCapture, InstEmptyWidth
  slice<int32_t> Rune{};

  auto operator==(const Inst&) const -> bool = default;

  static auto MatchRune(ptr<Inst> i, int32_t r) -> bool;
  static auto MatchRunePos(ptr<Inst> i, int32_t r) -> int64_t;
  static auto MatchEmptyWidth(ptr<Inst> i, int32_t before, int32_t after) -> bool;
  static auto String(ptr<Inst> i) -> std::string;

  using _eo_methods = eo::methods<eo::method<&Inst::MatchRune, "MatchRune">,
    eo::method<&Inst::MatchRunePos, "MatchRunePos">,
    eo::method<&Inst::MatchEmptyWidth, "MatchEmptyWidth">,
    eo::method<&Inst::String, "String">>;
};

// A Prog is a compiled regular expression program.
struct Prog {
  static constexpr std::string_view _eo_name = "syntax.Prog";

  slice<syntax::Inst> Inst{};
  int64_t Start{}; // index of start instruction
  int64_t NumCap{}; // number of InstCapture insts in re

  auto operator==(const Prog&) const -> bool = default;

  static auto String(ptr<Prog> p) -> std::string;
  static auto Prefix(ptr<Prog> p) -> std::tuple<std::string, bool>;
  static auto StartCond(ptr<Prog> p) -> EmptyOp;

  using _eo_methods = eo::methods<eo::method<&Prog::String, "String">,
    eo::method<&Prog::Prefix, "Prefix">,
    eo::method<&Prog::StartCond, "StartCond">>;
};

// Compile compiles the regexp into a program to be executed. The regexp should have been simplified
// already (returned from re.Simplify).
auto Compile(ptr<Regexp> re) -> std::tuple<ptr<Prog>, error>;

namespace detail {

  // Inst.MatchRunePos on an instruction that the caller holds, without a pointer to it.
  auto match_rune_pos(const Inst& i, int32_t r) -> int64_t;

} // namespace detail

} // namespace eo::syntax
