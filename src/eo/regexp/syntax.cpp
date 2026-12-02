// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
// Go's regexp/syntax, ported from Go 1.26's parse.go, perl_groups.go, regexp.go, simplify.go,
// compile.go, prog.go, and op_string.go. Copyright 2011 The Go Authors; the Go source is under a
// BSD-style license.

#include <eo/regexp/syntax.h>

#include <eo/strconv.h>
#include <eo/unicode.h>
#include <eo/unicode/range_tables.h>
#include <eo/utf8.h>

#include <algorithm>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace eo::syntax {

namespace {

  using runes = slice<int32_t>;

  // A character class while it is built: Go appends to a []rune that no other slice shares until the
  // class is stored in a node, so a vector, which is copied into the node's Rune at the end, behaves
  // the same.
  using rbuf = std::vector<int32_t>;

  constexpr int32_t max_rune = 0x10ffff;
  constexpr int32_t rune_error = 0xfffd;
  constexpr int32_t rune_self = 0x80;

  inline auto has(Flags f, Flags bit) -> bool {
    return (f & bit) != Flags{0};
  }

  inline auto simple_fold(int32_t r) -> int32_t {
    return eo::unicode::SimpleFold(r);
  }

  auto make_error(const ErrorCode& code, std::string_view expr) -> error {
    return New<Error_>(Error_{code, std::string{expr}});
  }

  // A slice with a new backing array of capacity n and length len, which stands for Go's slice of the
  // Sub0 or Rune0 array of a node (see Regexp in syntax.h).
  template<typename T>
  auto local_storage(int64_t len, int64_t n) -> slice<T> {
    return eo::make_slice<T>(len, n);
  }

  // Go's utf8.DecodeRuneInString.
  inline auto decode(std::string_view s) -> std::pair<int32_t, int64_t> {
    if (s.empty()) {
      return {rune_error, 0};
    }
    auto [r, n] = eo::detail::decode_rune(s, 0);
    return {static_cast<int32_t>(r), static_cast<int64_t>(n)};
  }

  // Pseudo-ops for parsing stack.
  constexpr Op opPseudo = Op{128}; // where pseudo-ops start
  constexpr Op opLeftParen = Op{128};
  constexpr Op opVerticalBar = Op{129};

  // maxHeight is the maximum height of a regexp parse tree.
  constexpr int64_t maxHeight = 1000;

  // maxSize is the maximum size of a compiled regexp in Insts.
  constexpr int64_t instSize = 5 * 8; // byte, 2 uint32, slice is 5 64-bit words
  constexpr int64_t maxSize = (int64_t{128} << 20) / instSize;

  // maxRunes is the maximum number of runes allowed in a regexp tree counting the runes in all the
  // nodes.
  constexpr int64_t runeSize = 4; // rune is int32
  constexpr int64_t maxRunes = (int64_t{128} << 20) / runeSize;

  // minimum and maximum runes involved in folding.
  constexpr int32_t minFold = 0x0041;
  constexpr int32_t maxFold = 0x1e943;

  // Go's panic(ErrLarge) and panic(ErrNestingDepth), which parse recovers.
  struct limit_error {
    ErrorCode code;
  };

  // A map keyed by *Regexp, which keeps its keys alive as Go's map does, so that an address is never
  // reused for another node while it is a key.
  template<typename V>
  struct regexp_map {
    std::unordered_map<Regexp*, std::pair<ptr<Regexp>, V>> m;

    auto find(const ptr<Regexp>& re) const -> const V* {
      auto it = m.find(re.get());
      return it == m.end() ? nullptr : &it->second.second;
    }

    void set(const ptr<Regexp>& re, V v) {
      m[re.get()] = {re, v};
    }

    void erase(const ptr<Regexp>& re) {
      m.erase(re.get());
    }
  };

  struct parser {
    Flags flags{}; // parse mode flags
    slice<ptr<Regexp>> stack{}; // stack of parsed expressions
    ptr<Regexp> free{};
    int64_t numCap{}; // number of capturing groups seen
    std::string_view wholeRegexp{};
    rbuf tmpClass{}; // temporary char class work space
    int64_t numRegexp{}; // number of regexps allocated
    int64_t numRunes{}; // number of runes in char classes
    int64_t repeats{}; // product of all repetitions seen
    std::optional<regexp_map<int64_t>> height{}; // regexp height, for height limit check
    std::optional<regexp_map<int64_t>> size{}; // regexp compiled size, for size limit check

    auto newRegexp(Op op) -> ptr<Regexp>;
    void reuse(ptr<Regexp> re);
    void checkLimits(const ptr<Regexp>& re);
    void checkSize(const ptr<Regexp>& re);
    auto calcSize(const ptr<Regexp>& re, bool force) -> int64_t;
    void checkHeight(const ptr<Regexp>& re);
    auto calcHeight(const ptr<Regexp>& re, bool force) -> int64_t;
    auto push(ptr<Regexp> re) -> ptr<Regexp>;
    auto maybeConcat(int32_t r, Flags flags) -> bool;
    void literal(int32_t r);
    auto op(Op op) -> ptr<Regexp>;
    auto repeat(
      Op op, int64_t min, int64_t max, std::string_view before, std::string_view after, std::string_view lastRepeat)
      -> std::pair<std::string_view, error>;
    auto concat() -> ptr<Regexp>;
    auto alternate() -> ptr<Regexp>;
    auto collapse(slice<ptr<Regexp>> subs, Op op) -> ptr<Regexp>;
    auto factor(slice<ptr<Regexp>> sub) -> slice<ptr<Regexp>>;
    auto leadingString(ptr<Regexp> re) -> std::pair<runes, Flags>;
    auto removeLeadingString(ptr<Regexp> re, int64_t n) -> ptr<Regexp>;
    auto leadingRegexp(ptr<Regexp> re) -> ptr<Regexp>;
    auto removeLeadingRegexp(ptr<Regexp> re, bool reuse) -> ptr<Regexp>;
    auto parseRepeat(std::string_view s, int64_t& min, int64_t& max, std::string_view& rest) -> bool;
    auto parsePerlFlags(std::string_view s, std::string_view& rest) -> error;
    auto parseInt(std::string_view s, int64_t& n, std::string_view& rest) -> bool;
    void parseVerticalBar();
    auto swapVerticalBar() -> bool;
    auto parseRightParen() -> error;
    auto parseEscape(std::string_view s, int32_t& r, std::string_view& rest) -> error;
    auto parseClassChar(std::string_view s, std::string_view wholeClass, int32_t& r, std::string_view& rest) -> error;
    auto parsePerlClassEscape(std::string_view s, rbuf& r, std::string_view& rest) -> bool;
    auto parseNamedClass(std::string_view s, rbuf& r, std::string_view& rest, error& err) -> bool;
    void appendGroup(rbuf& r, int sign, std::span<const int32_t> cls);
    auto parseUnicodeClass(std::string_view s, rbuf& r, std::string_view& rest, error& err) -> bool;
    auto parseClass(std::string_view s, std::string_view& rest) -> error;
  };

  auto cleanClass(runes& rp) -> runes;
  void cleanClass(rbuf& r);
  void appendLiteral(rbuf& r, int32_t x, Flags flags);
  void appendRange(rbuf& r, int32_t lo, int32_t hi);
  void appendFoldedRange(rbuf& r, int32_t lo, int32_t hi);
  void appendClass(rbuf& r, std::span<const int32_t> x);
  void appendFoldedClass(rbuf& r, std::span<const int32_t> x);
  void appendNegatedClass(rbuf& r, std::span<const int32_t> x);
  void negateClass(rbuf& r);
  auto checkUTF8(std::string_view s) -> error;
  auto nextRune(std::string_view s, int32_t& c, std::string_view& t) -> error;
  auto isalnum(int32_t c) -> bool;
  auto unhex(int32_t c) -> int32_t;
  auto inCharClass(int32_t r, const runes& cls) -> bool;

  auto span_of(const runes& r) -> std::span<const int32_t> {
    return {r.data(), static_cast<std::size_t>(r.size())};
  }

  // The []rune that holds a class that has been built.
  auto to_runes(const rbuf& r) -> runes {
    auto out = eo::make_slice<int32_t>(static_cast<int64_t>(r.size()));
    std::copy(r.begin(), r.end(), out.data());
    return out;
  }

  auto parser::newRegexp(Op op) -> ptr<Regexp> {
    auto re = free;
    if (re != nullptr) {
      free = re->Sub0[0];
      *re = Regexp{};
    } else {
      re = New<Regexp>();
      numRegexp++;
    }
    re->Op = op;
    return re;
  }

  void parser::reuse(ptr<Regexp> re) {
    if (height) {
      height->erase(re);
    }
    re->Sub0[0] = free;
    free = re;
  }

  void parser::checkLimits(const ptr<Regexp>& re) {
    if (numRunes > maxRunes) {
      throw limit_error{ErrLarge};
    }
    checkSize(re);
    checkHeight(re);
  }

  void parser::checkSize(const ptr<Regexp>& re) {
    if (!size) {
      // We haven't started tracking size yet. Do a relatively cheap check to see if we need to start.
      // Maintain the product of all the repeats we've seen and don't track if the total number of
      // regexp nodes we've seen times the repeat product is in budget.
      if (repeats == 0) {
        repeats = 1;
      }
      if (re->Op == OpRepeat) {
        auto n = re->Max;
        if (n == -1) {
          n = re->Min;
        }
        if (n <= 0) {
          n = 1;
        }
        if (n > maxSize / repeats) {
          repeats = maxSize;
        } else {
          repeats *= n;
        }
      }
      if (numRegexp < maxSize / repeats) {
        return;
      }

      // We need to start tracking size. Make the map and belatedly populate it with info about
      // everything we've constructed so far.
      size.emplace();
      for (auto& s : stack) {
        checkSize(s);
      }
    }

    if (calcSize(re, true) > maxSize) {
      throw limit_error{ErrLarge};
    }
  }

  auto parser::calcSize(const ptr<Regexp>& re, bool force) -> int64_t {
    if (!force) {
      if (auto* s = size->find(re); s != nullptr) {
        return *s;
      }
    }

    int64_t sz = 0;
    if (re->Op == OpLiteral) {
      sz = eo::len(re->Rune);
    } else if (re->Op == OpCapture || re->Op == OpStar) {
      // star can be 1+ or 2+; assume 2 pessimistically
      sz = 2 + calcSize(eo::at(re->Sub, 0), false);
    } else if (re->Op == OpPlus || re->Op == OpQuest) {
      sz = 1 + calcSize(eo::at(re->Sub, 0), false);
    } else if (re->Op == OpConcat) {
      for (auto& sub : re->Sub) {
        sz += calcSize(sub, false);
      }
    } else if (re->Op == OpAlternate) {
      for (auto& sub : re->Sub) {
        sz += calcSize(sub, false);
      }
      if (eo::len(re->Sub) > 1) {
        sz += eo::len(re->Sub) - 1;
      }
    } else if (re->Op == OpRepeat) {
      auto sub = calcSize(eo::at(re->Sub, 0), false);
      if (re->Max == -1) {
        if (re->Min == 0) {
          sz = 2 + sub; // x*
        } else {
          sz = 1 + re->Min * sub; // xxx+
        }
      } else {
        // x{2,5} = xx(x(x(x)?)?)?
        sz = re->Max * sub + (re->Max - re->Min);
      }
    }

    sz = std::max<int64_t>(1, sz);
    size->set(re, sz);
    return sz;
  }

  void parser::checkHeight(const ptr<Regexp>& re) {
    if (numRegexp < maxHeight) {
      return;
    }
    if (!height) {
      height.emplace();
      for (auto& s : stack) {
        checkHeight(s);
      }
    }
    if (calcHeight(re, true) > maxHeight) {
      throw limit_error{ErrNestingDepth};
    }
  }

  auto parser::calcHeight(const ptr<Regexp>& re, bool force) -> int64_t {
    if (!force) {
      if (auto* h = height->find(re); h != nullptr) {
        return *h;
      }
    }
    int64_t h = 1;
    for (auto& sub : re->Sub) {
      auto hsub = calcHeight(sub, false);
      if (h < 1 + hsub) {
        h = 1 + hsub;
      }
    }
    height->set(re, h);
    return h;
  }

  // push pushes the regexp re onto the parse stack and returns the regexp.
  auto parser::push(ptr<Regexp> re) -> ptr<Regexp> {
    numRunes += eo::len(re->Rune);
    if (re->Op == OpCharClass && eo::len(re->Rune) == 2 && eo::at(re->Rune, 0) == eo::at(re->Rune, 1)) {
      // Single rune.
      if (maybeConcat(eo::at(re->Rune, 0), flags & ~FoldCase)) {
        return nullptr;
      }
      re->Op = OpLiteral;
      re->Rune = eo::subslice(re->Rune, 0, 1);
      re->Flags = flags & ~FoldCase;
    } else if ((re->Op == OpCharClass && eo::len(re->Rune) == 4 && eo::at(re->Rune, 0) == eo::at(re->Rune, 1) &&
                 eo::at(re->Rune, 2) == eo::at(re->Rune, 3) &&
                 simple_fold(eo::at(re->Rune, 0)) == eo::at(re->Rune, 2) &&
                 simple_fold(eo::at(re->Rune, 2)) == eo::at(re->Rune, 0)) ||
      (re->Op == OpCharClass && eo::len(re->Rune) == 2 && eo::at(re->Rune, 0) + 1 == eo::at(re->Rune, 1) &&
        simple_fold(eo::at(re->Rune, 0)) == eo::at(re->Rune, 1) &&
        simple_fold(eo::at(re->Rune, 1)) == eo::at(re->Rune, 0))) {
      // Case-insensitive rune like [Aa] or [Δδ].
      if (maybeConcat(eo::at(re->Rune, 0), flags | FoldCase)) {
        return nullptr;
      }

      // Rewrite as (case-insensitive) literal.
      re->Op = OpLiteral;
      re->Rune = eo::subslice(re->Rune, 0, 1);
      re->Flags = flags | FoldCase;
    } else {
      // Incremental concatenation.
      maybeConcat(-1, Flags{0});
    }

    stack = eo::append(stack, {re});
    checkLimits(re);
    return re;
  }

  // maybeConcat implements incremental concatenation of literal runes into string nodes.
  auto parser::maybeConcat(int32_t r, Flags fl) -> bool {
    auto n = eo::len(stack);
    if (n < 2) {
      return false;
    }

    auto re1 = eo::at(stack, n - 1);
    auto re2 = eo::at(stack, n - 2);
    if (re1->Op != OpLiteral || re2->Op != OpLiteral || (re1->Flags & FoldCase) != (re2->Flags & FoldCase)) {
      return false;
    }

    // Push re1 into re2.
    re2->Rune = eo::append_slice(re2->Rune, re1->Rune);

    // Reuse re1 if possible.
    if (r >= 0) {
      re1->Rune = local_storage<int32_t>(1, 2);
      eo::at(re1->Rune, 0) = r;
      re1->Flags = fl;
      return true;
    }

    stack = eo::subslice(stack, 0, n - 1);
    reuse(re1);
    return false; // did not push r
  }

  // minFoldRune returns the minimum rune fold-equivalent to r.
  auto minFoldRune(int32_t r) -> int32_t {
    if (r < minFold || r > maxFold) {
      return r;
    }
    auto m = r;
    auto r0 = r;
    for (r = simple_fold(r); r != r0; r = simple_fold(r)) {
      m = std::min(m, r);
    }
    return m;
  }

  // literal pushes a literal regexp for the rune r on the stack.
  void parser::literal(int32_t r) {
    auto re = newRegexp(OpLiteral);
    re->Flags = flags;
    if (has(flags, FoldCase)) {
      r = minFoldRune(r);
    }
    re->Rune = local_storage<int32_t>(1, 2);
    eo::at(re->Rune, 0) = r;
    push(re);
  }

  // op pushes a regexp with the given op onto the stack and returns that regexp.
  auto parser::op(Op o) -> ptr<Regexp> {
    auto re = newRegexp(o);
    re->Flags = flags;
    return push(re);
  }

  // repeatIsValid reports whether the repetition re is valid.
  auto repeatIsValid(const ptr<Regexp>& re, int64_t n) -> bool {
    if (re->Op == OpRepeat) {
      auto m = re->Max;
      if (m == 0) {
        return true;
      }
      if (m < 0) {
        m = re->Min;
      }
      if (m > n) {
        return false;
      }
      if (m > 0) {
        n /= m;
      }
    }
    for (auto& sub : re->Sub) {
      if (!repeatIsValid(sub, n)) {
        return false;
      }
    }
    return true;
  }

  // repeat replaces the top stack element with itself repeated according to op, min, max.
  auto parser::repeat(
    Op o, int64_t min, int64_t max, std::string_view before, std::string_view after, std::string_view lastRepeat)
    -> std::pair<std::string_view, error> {
    auto fl = flags;
    if (has(flags, PerlX)) {
      if (!after.empty() && after[0] == '?') {
        after = after.substr(1);
        fl = fl ^ NonGreedy;
      }
      if (!lastRepeat.empty()) {
        // In Perl it is not allowed to stack repetition operators.
        return {{}, make_error(ErrInvalidRepeatOp, lastRepeat.substr(0, lastRepeat.size() - after.size()))};
      }
    }
    auto n = eo::len(stack);
    if (n == 0) {
      return {{}, make_error(ErrMissingRepeatArgument, before.substr(0, before.size() - after.size()))};
    }
    auto sub = eo::at(stack, n - 1);
    if (sub->Op >= opPseudo) {
      return {{}, make_error(ErrMissingRepeatArgument, before.substr(0, before.size() - after.size()))};
    }

    auto re = newRegexp(o);
    re->Min = min;
    re->Max = max;
    re->Flags = fl;
    re->Sub = local_storage<ptr<Regexp>>(1, 1);
    eo::at(re->Sub, 0) = sub;
    eo::at(stack, n - 1) = re;
    checkLimits(re);

    if (o == OpRepeat && (min >= 2 || max >= 2) && !repeatIsValid(re, 1000)) {
      return {{}, make_error(ErrInvalidRepeatSize, before.substr(0, before.size() - after.size()))};
    }

    return {after, nullptr};
  }

  // concat replaces the top of the stack (above the topmost '|' or '(') with its concatenation.
  auto parser::concat() -> ptr<Regexp> {
    maybeConcat(-1, Flags{0});

    // Scan down to find pseudo-operator | or (.
    auto i = eo::len(stack);
    while (i > 0 && eo::at(stack, i - 1)->Op < opPseudo) {
      i--;
    }
    auto subs = eo::subslice(stack, i);
    stack = eo::subslice(stack, 0, i);

    // Empty concatenation is special case.
    if (eo::len(subs) == 0) {
      return push(newRegexp(OpEmptyMatch));
    }

    return push(collapse(subs, OpConcat));
  }

  void cleanAlt(const ptr<Regexp>& re);

  // alternate replaces the top of the stack (above the topmost '(') with its alternation.
  auto parser::alternate() -> ptr<Regexp> {
    // Scan down to find pseudo-operator (. There are no | above (.
    auto i = eo::len(stack);
    while (i > 0 && eo::at(stack, i - 1)->Op < opPseudo) {
      i--;
    }
    auto subs = eo::subslice(stack, i);
    stack = eo::subslice(stack, 0, i);

    // Make sure top class is clean. All the others already are (see swapVerticalBar).
    if (eo::len(subs) > 0) {
      cleanAlt(eo::at(subs, eo::len(subs) - 1));
    }

    // Empty alternate is special case (shouldn't happen but easy to handle).
    if (eo::len(subs) == 0) {
      return push(newRegexp(OpNoMatch));
    }

    return push(collapse(subs, OpAlternate));
  }

  // cleanAlt cleans re for eventual inclusion in an alternation.
  void cleanAlt(const ptr<Regexp>& re) {
    if (re->Op == OpCharClass) {
      re->Rune = cleanClass(re->Rune);
      if (eo::len(re->Rune) == 2 && eo::at(re->Rune, 0) == 0 && eo::at(re->Rune, 1) == max_rune) {
        re->Rune = nullptr;
        re->Op = OpAnyChar;
        return;
      }
      if (eo::len(re->Rune) == 4 && eo::at(re->Rune, 0) == 0 && eo::at(re->Rune, 1) == '\n' - 1 &&
        eo::at(re->Rune, 2) == '\n' + 1 && eo::at(re->Rune, 3) == max_rune) {
        re->Rune = nullptr;
        re->Op = OpAnyCharNotNL;
        return;
      }
      if (eo::cap(re->Rune) - eo::len(re->Rune) > 100) {
        // re.Rune will not grow any more. Make a copy or inline to reclaim storage.
        re->Rune = eo::append_slice(local_storage<int32_t>(0, 2), re->Rune);
      }
    }
  }

  // collapse returns the result of applying op to sub.
  auto parser::collapse(slice<ptr<Regexp>> subs, Op o) -> ptr<Regexp> {
    if (eo::len(subs) == 1) {
      return eo::at(subs, 0);
    }
    auto re = newRegexp(o);
    re->Sub = local_storage<ptr<Regexp>>(0, 1);
    for (auto [_k, sub] : eo::range(subs)) {
      if (sub->Op == o) {
        re->Sub = eo::append_slice(re->Sub, sub->Sub);
        reuse(sub);
      } else {
        re->Sub = eo::append(re->Sub, {sub});
      }
    }
    if (o == OpAlternate) {
      re->Sub = factor(re->Sub);
      if (eo::len(re->Sub) == 1) {
        auto old = re;
        re = eo::at(re->Sub, 0);
        reuse(old);
      }
    }
    return re;
  }

  auto isCharClass(const ptr<Regexp>& re) -> bool;
  void mergeCharClass(const ptr<Regexp>& dst, const ptr<Regexp>& src);

  // factor factors common prefixes from the alternation list sub.
  auto parser::factor(slice<ptr<Regexp>> sub) -> slice<ptr<Regexp>> {
    if (eo::len(sub) < 2) {
      return sub;
    }

    // Round 1: Factor out common literal prefixes.
    runes str;
    Flags strflags{};
    int64_t start = 0;
    auto out = eo::subslice(sub, 0, 0);
    for (int64_t i = 0; i <= eo::len(sub); i++) {
      runes istr;
      Flags iflags{};
      if (i < eo::len(sub)) {
        std::tie(istr, iflags) = leadingString(eo::at(sub, i));
        if (iflags == strflags) {
          int64_t same = 0;
          while (same < eo::len(str) && same < eo::len(istr) && eo::at(str, same) == eo::at(istr, same)) {
            same++;
          }
          if (same > 0) {
            // Matches at least one rune in current range. Keep going around.
            str = eo::subslice(str, 0, same);
            continue;
          }
        }
      }

      // Found end of a run with common leading literal string: sub[start:i] all begin with
      // str[:len(str)], but sub[i] does not even begin with str[0].
      if (i == start) {
        // Nothing to do - run of length 0.
      } else if (i == start + 1) {
        // Just one: don't bother factoring.
        out = eo::append(out, {eo::at(sub, start)});
      } else {
        // Construct factored form: prefix(suffix1|suffix2|...)
        auto prefix = newRegexp(OpLiteral);
        prefix->Flags = strflags;
        prefix->Rune = eo::append_slice(eo::subslice(prefix->Rune, 0, 0), str);

        for (auto j = start; j < i; j++) {
          eo::at(sub, j) = removeLeadingString(eo::at(sub, j), eo::len(str));
          checkLimits(eo::at(sub, j));
        }
        auto suffix = collapse(eo::subslice(sub, start, i), OpAlternate); // recurse

        auto re = newRegexp(OpConcat);
        re->Sub = eo::append(eo::subslice(re->Sub, 0, 0), {prefix, suffix});
        out = eo::append(out, {re});
      }

      // Prepare for next iteration.
      start = i;
      str = istr;
      strflags = iflags;
    }
    sub = out;

    // Round 2: Factor out common simple prefixes, just the first piece of each concatenation.
    start = 0;
    out = eo::subslice(sub, 0, 0);
    ptr<Regexp> first;
    for (int64_t i = 0; i <= eo::len(sub); i++) {
      ptr<Regexp> ifirst;
      if (i < eo::len(sub)) {
        ifirst = leadingRegexp(eo::at(sub, i));
        if (first != nullptr && Regexp::Equal(first, ifirst) &&
          // first must be a character class OR a fixed repeat of a character class.
          (isCharClass(first) ||
            (first->Op == OpRepeat && first->Min == first->Max && isCharClass(eo::at(first->Sub, 0))))) {
          continue;
        }
      }

      // Found end of a run with common leading regexp: sub[start:i] all begin with first but sub[i]
      // does not.
      if (i == start) {
        // Nothing to do - run of length 0.
      } else if (i == start + 1) {
        // Just one: don't bother factoring.
        out = eo::append(out, {eo::at(sub, start)});
      } else {
        // Construct factored form: prefix(suffix1|suffix2|...)
        auto prefix = first;
        for (auto j = start; j < i; j++) {
          auto reuse = j != start; // prefix came from sub[start]
          eo::at(sub, j) = removeLeadingRegexp(eo::at(sub, j), reuse);
          checkLimits(eo::at(sub, j));
        }
        auto suffix = collapse(eo::subslice(sub, start, i), OpAlternate); // recurse

        auto re = newRegexp(OpConcat);
        re->Sub = eo::append(eo::subslice(re->Sub, 0, 0), {prefix, suffix});
        out = eo::append(out, {re});
      }

      // Prepare for next iteration.
      start = i;
      first = ifirst;
    }
    sub = out;

    // Round 3: Collapse runs of single literals into character classes.
    start = 0;
    out = eo::subslice(sub, 0, 0);
    for (int64_t i = 0; i <= eo::len(sub); i++) {
      if (i < eo::len(sub) && isCharClass(eo::at(sub, i))) {
        continue;
      }

      // sub[i] is not a char or char class; emit char class for sub[start:i]...
      if (i == start) {
        // Nothing to do - run of length 0.
      } else if (i == start + 1) {
        out = eo::append(out, {eo::at(sub, start)});
      } else {
        // Make new char class. Start with most complex regexp in sub[start].
        auto max = start;
        for (auto j = start + 1; j < i; j++) {
          if (eo::at(sub, max)->Op < eo::at(sub, j)->Op ||
            (eo::at(sub, max)->Op == eo::at(sub, j)->Op &&
              eo::len(eo::at(sub, max)->Rune) < eo::len(eo::at(sub, j)->Rune))) {
            max = j;
          }
        }
        std::swap(eo::at(sub, start), eo::at(sub, max));

        for (auto j = start + 1; j < i; j++) {
          mergeCharClass(eo::at(sub, start), eo::at(sub, j));
          reuse(eo::at(sub, j));
        }
        cleanAlt(eo::at(sub, start));
        out = eo::append(out, {eo::at(sub, start)});
      }

      // ... and then emit sub[i].
      if (i < eo::len(sub)) {
        out = eo::append(out, {eo::at(sub, i)});
      }
      start = i + 1;
    }
    sub = out;

    // Round 4: Collapse runs of empty matches into a single empty match.
    start = 0;
    out = eo::subslice(sub, 0, 0);
    for (int64_t i = 0; i < eo::len(sub); i++) {
      if (i + 1 < eo::len(sub) && eo::at(sub, i)->Op == OpEmptyMatch && eo::at(sub, i + 1)->Op == OpEmptyMatch) {
        continue;
      }
      out = eo::append(out, {eo::at(sub, i)});
    }
    sub = out;

    return sub;
  }

  // leadingString returns the leading literal string that re begins with. The string refers to
  // storage in re or its children.
  auto parser::leadingString(ptr<Regexp> re) -> std::pair<runes, Flags> {
    if (re->Op == OpConcat && eo::len(re->Sub) > 0) {
      re = eo::at(re->Sub, 0);
    }
    if (re->Op != OpLiteral) {
      return {nullptr, Flags{0}};
    }
    return {re->Rune, re->Flags & FoldCase};
  }

  // removeLeadingString removes the first n leading runes from the beginning of re. It returns the
  // replacement for re.
  auto parser::removeLeadingString(ptr<Regexp> re, int64_t n) -> ptr<Regexp> {
    if (re->Op == OpConcat && eo::len(re->Sub) > 0) {
      // Removing a leading string in a concatenation might simplify the concatenation.
      auto sub = eo::at(re->Sub, 0);
      sub = removeLeadingString(sub, n);
      eo::at(re->Sub, 0) = sub;
      if (sub->Op == OpEmptyMatch) {
        reuse(sub);
        switch (eo::len(re->Sub)) {
        case 0:
        case 1:
          // Impossible but handle.
          re->Op = OpEmptyMatch;
          re->Sub = nullptr;
          break;
        case 2: {
          auto old = re;
          re = eo::at(re->Sub, 1);
          reuse(old);
          break;
        }
        default:
          eo::copy(re->Sub, eo::subslice(re->Sub, 1));
          re->Sub = eo::subslice(re->Sub, 0, eo::len(re->Sub) - 1);
        }
      }
      return re;
    }

    if (re->Op == OpLiteral) {
      re->Rune = eo::subslice(re->Rune, 0, eo::copy(re->Rune, eo::subslice(re->Rune, n)));
      if (eo::len(re->Rune) == 0) {
        re->Op = OpEmptyMatch;
      }
    }
    return re;
  }

  // leadingRegexp returns the leading regexp that re begins with. The regexp refers to storage in re
  // or its children.
  auto parser::leadingRegexp(ptr<Regexp> re) -> ptr<Regexp> {
    if (re->Op == OpEmptyMatch) {
      return nullptr;
    }
    if (re->Op == OpConcat && eo::len(re->Sub) > 0) {
      auto sub = eo::at(re->Sub, 0);
      if (sub->Op == OpEmptyMatch) {
        return nullptr;
      }
      return sub;
    }
    return re;
  }

  // removeLeadingRegexp removes the leading regexp in re. It returns the replacement for re. If reuse
  // is true, it passes the removed regexp (if no longer needed) to p.reuse.
  auto parser::removeLeadingRegexp(ptr<Regexp> re, bool doReuse) -> ptr<Regexp> {
    if (re->Op == OpConcat && eo::len(re->Sub) > 0) {
      if (doReuse) {
        reuse(eo::at(re->Sub, 0));
      }
      re->Sub = eo::subslice(re->Sub, 0, eo::copy(re->Sub, eo::subslice(re->Sub, 1)));
      switch (eo::len(re->Sub)) {
      case 0:
        re->Op = OpEmptyMatch;
        re->Sub = nullptr;
        break;
      case 1: {
        auto old = re;
        re = eo::at(re->Sub, 0);
        reuse(old);
        break;
      }
      default:
        break;
      }
      return re;
    }
    if (doReuse) {
      reuse(re);
    }
    return newRegexp(OpEmptyMatch);
  }

  auto literalRegexp(std::string_view s, Flags flags) -> ptr<Regexp> {
    auto re = New<Regexp>(Regexp{.Op = OpLiteral});
    re->Flags = flags;
    re->Rune = local_storage<int32_t>(0, 2); // use local storage for small strings
    for (std::size_t i = 0; i < s.size();) {
      auto [c, n] = decode(s.substr(i));
      if (eo::len(re->Rune) >= eo::cap(re->Rune)) {
        // string is too long to fit in Rune0.  let Go handle it
        re->Rune = eo::runes_from_string(std::string{s});
        break;
      }
      re->Rune = eo::append(re->Rune, {c});
      i += static_cast<std::size_t>(n);
    }
    return re;
  }

  // parseRepeat parses {min} (max=min) or {min,} (max=-1) or {min,max}. If s is not of that form, it
  // returns ok == false. If s has the right form but the values are too big, it returns min == -1,
  // ok == true.
  auto parser::parseRepeat(std::string_view s, int64_t& min, int64_t& max, std::string_view& rest) -> bool {
    min = 0;
    max = 0;
    rest = {};
    if (s.empty() || s[0] != '{') {
      return false;
    }
    s = s.substr(1);
    if (!parseInt(s, min, s)) {
      return false;
    }
    if (s.empty()) {
      return false;
    }
    if (s[0] != ',') {
      max = min;
    } else {
      s = s.substr(1);
      if (s.empty()) {
        return false;
      }
      if (s[0] == '}') {
        max = -1;
      } else if (!parseInt(s, max, s)) {
        return false;
      } else if (max < 0) {
        // parseInt found too big a number
        min = -1;
      }
    }
    if (s.empty() || s[0] != '}') {
      return false;
    }
    rest = s.substr(1);
    return true;
  }

  auto isValidCaptureName(std::string_view name) -> bool;

  // parsePerlFlags parses a Perl flag setting or non-capturing group or both, like (?i) or (?: or
  // (?i:. It removes the prefix from s and updates the parse state. The caller must have ensured that
  // s begins with "(?".
  auto parser::parsePerlFlags(std::string_view s, std::string_view& rest) -> error {
    auto t = s;
    rest = {};

    // Check for named captures: (?P<name>expr) and (?<name>expr).
    auto startsWithP = t.size() > 4 && t[2] == 'P' && t[3] == '<';
    auto startsWithName = t.size() > 3 && t[2] == '<';

    if (startsWithP || startsWithName) {
      // position of expr start
      std::size_t exprStartPos = 4;
      if (startsWithName) {
        exprStartPos = 3;
      }

      // Pull out name.
      auto end = t.find('>');
      if (end == std::string_view::npos) {
        if (auto err = checkUTF8(t); err != nullptr) {
          return err;
        }
        return make_error(ErrInvalidNamedCapture, s);
      }

      auto capture = t.substr(0, end + 1); // "(?P<name>" or "(?<name>"
      auto name = t.substr(exprStartPos, end - exprStartPos); // "name"
      if (auto err = checkUTF8(name); err != nullptr) {
        return err;
      }
      if (!isValidCaptureName(name)) {
        return make_error(ErrInvalidNamedCapture, capture);
      }

      // Like ordinary capture, but named.
      numCap++;
      auto re = op(opLeftParen);
      re->Cap = numCap;
      re->Name = std::string{name};
      rest = t.substr(end + 1);
      return nullptr;
    }

    // Non-capturing group. Might also twiddle Perl flags.
    int32_t c = 0;
    t = t.substr(2); // skip (?
    auto fl = flags;
    auto sign = +1;
    auto sawFlag = false;
    while (!t.empty()) {
      if (auto err = nextRune(t, c, t); err != nullptr) {
        return err;
      }
      auto done = false;
      switch (c) {
      default:
        done = true;
        break;

      // Flags.
      case 'i':
        fl = fl | FoldCase;
        sawFlag = true;
        break;
      case 'm':
        fl = fl & ~OneLine;
        sawFlag = true;
        break;
      case 's':
        fl = fl | DotNL;
        sawFlag = true;
        break;
      case 'U':
        fl = fl | NonGreedy;
        sawFlag = true;
        break;

      // Switch to negation.
      case '-':
        if (sign < 0) {
          done = true;
          break;
        }
        sign = -1;
        // Invert flags so that | above turn into &^ and vice versa. We'll invert flags again before
        // using it below.
        fl = ~fl;
        sawFlag = false;
        break;

      // End of flags, starting group or not.
      case ':':
      case ')':
        if (sign < 0) {
          if (!sawFlag) {
            done = true;
            break;
          }
          fl = ~fl;
        }
        if (c == ':') {
          // Open new group
          op(opLeftParen);
        }
        flags = fl;
        rest = t;
        return nullptr;
      }
      if (done) {
        break;
      }
    }

    return make_error(ErrInvalidPerlOp, s.substr(0, s.size() - t.size()));
  }

  // isValidCaptureName reports whether name is a valid capture name: [A-Za-z0-9_]+.
  auto isValidCaptureName(std::string_view name) -> bool {
    if (name.empty()) {
      return false;
    }
    for (std::size_t i = 0; i < name.size();) {
      auto [c, n] = decode(name.substr(i));
      if (c != '_' && !isalnum(c)) {
        return false;
      }
      i += static_cast<std::size_t>(n);
    }
    return true;
  }

  // parseInt parses a decimal integer.
  auto parser::parseInt(std::string_view s, int64_t& n, std::string_view& rest) -> bool {
    n = 0;
    if (s.empty() || s[0] < '0' || '9' < s[0]) {
      rest = {};
      return false;
    }
    // Disallow leading zeros.
    if (s.size() >= 2 && s[0] == '0' && '0' <= s[1] && s[1] <= '9') {
      rest = {};
      return false;
    }
    auto t = s;
    while (!s.empty() && '0' <= s[0] && s[0] <= '9') {
      s = s.substr(1);
    }
    rest = s;
    // Have digits, compute value.
    t = t.substr(0, t.size() - s.size());
    for (std::size_t i = 0; i < t.size(); i++) {
      // Avoid overflow.
      if (n >= 100000000) {
        n = -1;
        break;
      }
      n = n * 10 + static_cast<int64_t>(t[i]) - '0';
    }
    return true;
  }

  // can this be represented as a character class? single-rune literal string, char class, ., and .|\n.
  auto isCharClass(const ptr<Regexp>& re) -> bool {
    return (re->Op == OpLiteral && eo::len(re->Rune) == 1) || re->Op == OpCharClass || re->Op == OpAnyCharNotNL ||
      re->Op == OpAnyChar;
  }

  // does re match r?
  auto matchRune(const ptr<Regexp>& re, int32_t r) -> bool {
    if (re->Op == OpLiteral) {
      return eo::len(re->Rune) == 1 && eo::at(re->Rune, 0) == r;
    }
    if (re->Op == OpCharClass) {
      for (int64_t i = 0; i < eo::len(re->Rune); i += 2) {
        if (eo::at(re->Rune, i) <= r && r <= eo::at(re->Rune, i + 1)) {
          return true;
        }
      }
      return false;
    }
    if (re->Op == OpAnyCharNotNL) {
      return r != '\n';
    }
    if (re->Op == OpAnyChar) {
      return true;
    }
    return false;
  }

  // parseVerticalBar handles a | in the input.
  void parser::parseVerticalBar() {
    concat();

    // The concatenation we just parsed is on top of the stack. If it sits above an opVerticalBar, swap
    // it below (things below an opVerticalBar become an alternation). Otherwise, push a new vertical
    // bar.
    if (!swapVerticalBar()) {
      op(opVerticalBar);
    }
  }

  // mergeCharClass makes dst = dst|src. The caller must ensure that dst.Op >= src.Op, to reduce the
  // amount of copying.
  void mergeCharClass(const ptr<Regexp>& dst, const ptr<Regexp>& src) {
    if (dst->Op == OpAnyChar) {
      // src doesn't add anything.
    } else if (dst->Op == OpAnyCharNotNL) {
      // src might add \n
      if (matchRune(src, '\n')) {
        dst->Op = OpAnyChar;
      }
    } else if (dst->Op == OpCharClass) {
      // src is simpler, so either literal or char class
      auto r = rbuf(dst->Rune.begin(), dst->Rune.end());
      if (src->Op == OpLiteral) {
        appendLiteral(r, eo::at(src->Rune, 0), src->Flags);
      } else {
        appendClass(r, span_of(src->Rune));
      }
      dst->Rune = to_runes(r);
    } else if (dst->Op == OpLiteral) {
      // both literal
      if (eo::at(src->Rune, 0) == eo::at(dst->Rune, 0) && src->Flags == dst->Flags) {
        return;
      }
      dst->Op = OpCharClass;
      auto r = rbuf{};
      appendLiteral(r, eo::at(dst->Rune, 0), dst->Flags);
      appendLiteral(r, eo::at(src->Rune, 0), src->Flags);
      dst->Rune = to_runes(r);
    }
  }

  // If the top of the stack is an element followed by an opVerticalBar swapVerticalBar swaps the two
  // and returns true. Otherwise it returns false.
  auto parser::swapVerticalBar() -> bool {
    // If above and below vertical bar are literal or char class, can merge into a single char class.
    auto n = eo::len(stack);
    if (n >= 3 && eo::at(stack, n - 2)->Op == opVerticalBar && isCharClass(eo::at(stack, n - 1)) &&
      isCharClass(eo::at(stack, n - 3))) {
      auto re1 = eo::at(stack, n - 1);
      auto re3 = eo::at(stack, n - 3);
      // Make re3 the more complex of the two.
      if (re1->Op > re3->Op) {
        std::swap(re1, re3);
        eo::at(stack, n - 3) = re3;
      }
      mergeCharClass(re3, re1);
      reuse(re1);
      stack = eo::subslice(stack, 0, n - 1);
      return true;
    }

    if (n >= 2) {
      auto re1 = eo::at(stack, n - 1);
      auto re2 = eo::at(stack, n - 2);
      if (re2->Op == opVerticalBar) {
        if (n >= 3) {
          // Now out of reach. Clean opportunistically.
          cleanAlt(eo::at(stack, n - 3));
        }
        eo::at(stack, n - 2) = re1;
        eo::at(stack, n - 1) = re2;
        return true;
      }
    }
    return false;
  }

  // parseRightParen handles a ) in the input.
  auto parser::parseRightParen() -> error {
    concat();
    if (swapVerticalBar()) {
      // pop vertical bar
      stack = eo::subslice(stack, 0, eo::len(stack) - 1);
    }
    alternate();

    auto n = eo::len(stack);
    if (n < 2) {
      return make_error(ErrUnexpectedParen, wholeRegexp);
    }
    auto re1 = eo::at(stack, n - 1);
    auto re2 = eo::at(stack, n - 2);
    stack = eo::subslice(stack, 0, n - 2);
    if (re2->Op != opLeftParen) {
      return make_error(ErrUnexpectedParen, wholeRegexp);
    }
    // Restore flags at time of paren.
    flags = re2->Flags;
    if (re2->Cap == 0) {
      // Just for grouping.
      push(re1);
    } else {
      re2->Op = OpCapture;
      re2->Sub = local_storage<ptr<Regexp>>(1, 1);
      eo::at(re2->Sub, 0) = re1;
      push(re2);
    }
    return nullptr;
  }

  // parseEscape parses an escape sequence at the beginning of s and returns the rune.
  auto parser::parseEscape(std::string_view s, int32_t& r, std::string_view& rest) -> error {
    r = 0;
    rest = {};
    auto t = s.substr(1);
    if (t.empty()) {
      return make_error(ErrTrailingBackslash, "");
    }
    int32_t c = 0;
    if (auto err = nextRune(t, c, t); err != nullptr) {
      return err;
    }

    switch (c) {
    default:
      if (c < rune_self && !isalnum(c)) {
        // Escaped non-word characters are always themselves.
        r = c;
        rest = t;
        return nullptr;
      }
      break;

    // Octal escapes.
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
      // Single non-zero digit is a backreference; not supported
      if (t.empty() || t[0] < '0' || t[0] > '7') {
        break;
      }
      [[fallthrough]];
    case '0':
      // Consume up to three octal digits; already have one.
      r = c - '0';
      for (int i = 1; i < 3; i++) {
        if (t.empty() || t[0] < '0' || t[0] > '7') {
          break;
        }
        r = r * 8 + static_cast<int32_t>(t[0]) - '0';
        t = t.substr(1);
      }
      rest = t;
      return nullptr;

    // Hexadecimal escapes.
    case 'x': {
      if (t.empty()) {
        break;
      }
      if (auto err = nextRune(t, c, t); err != nullptr) {
        return err;
      }
      if (c == '{') {
        // Any number of digits in braces. We require only hex digits, and at least one.
        auto nhex = 0;
        r = 0;
        auto bad = false;
        for (;;) {
          if (t.empty()) {
            bad = true;
            break;
          }
          if (auto err = nextRune(t, c, t); err != nullptr) {
            r = 0;
            return err;
          }
          if (c == '}') {
            break;
          }
          auto v = unhex(c);
          if (v < 0) {
            bad = true;
            break;
          }
          r = r * 16 + v;
          if (r > max_rune) {
            bad = true;
            break;
          }
          nhex++;
        }
        if (bad || nhex == 0) {
          r = 0;
          break;
        }
        rest = t;
        return nullptr;
      }

      // Easy case: two hex digits.
      auto x = unhex(c);
      if (auto err = nextRune(t, c, t); err != nullptr) {
        return err;
      }
      auto y = unhex(c);
      if (x < 0 || y < 0) {
        break;
      }
      r = x * 16 + y;
      rest = t;
      return nullptr;
    }

    // C escapes. There is no case 'b', to avoid misparsing the Perl word-boundary \b as the C
    // backspace \b when in POSIX mode.
    case 'a':
      r = '\a';
      rest = t;
      return nullptr;
    case 'f':
      r = '\f';
      rest = t;
      return nullptr;
    case 'n':
      r = '\n';
      rest = t;
      return nullptr;
    case 'r':
      r = '\r';
      rest = t;
      return nullptr;
    case 't':
      r = '\t';
      rest = t;
      return nullptr;
    case 'v':
      r = '\v';
      rest = t;
      return nullptr;
    }
    r = 0;
    return make_error(ErrInvalidEscape, s.substr(0, s.size() - t.size()));
  }

  // parseClassChar parses a character class character at the beginning of s and returns it.
  auto parser::parseClassChar(
    std::string_view s, std::string_view wholeClass, int32_t& r, std::string_view& rest) -> error {
    if (s.empty()) {
      r = 0;
      rest = {};
      return make_error(ErrMissingBracket, wholeClass);
    }

    // Allow regular escape sequences even though many need not be escaped in this context.
    if (s[0] == '\\') {
      return parseEscape(s, r, rest);
    }

    return nextRune(s, r, rest);
  }

  // perl_groups.go
  constexpr int32_t code1[] = {/* \d */ 0x30, 0x39};
  constexpr int32_t code2[] = {/* \s */ 0x9, 0xa, 0xc, 0xd, 0x20, 0x20};
  constexpr int32_t code3[] = {/* \w */ 0x30, 0x39, 0x41, 0x5a, 0x5f, 0x5f, 0x61, 0x7a};
  constexpr int32_t code4[] = {/* [:alnum:] */ 0x30, 0x39, 0x41, 0x5a, 0x61, 0x7a};
  constexpr int32_t code5[] = {/* [:alpha:] */ 0x41, 0x5a, 0x61, 0x7a};
  constexpr int32_t code6[] = {/* [:ascii:] */ 0x0, 0x7f};
  constexpr int32_t code7[] = {/* [:blank:] */ 0x9, 0x9, 0x20, 0x20};
  constexpr int32_t code8[] = {/* [:cntrl:] */ 0x0, 0x1f, 0x7f, 0x7f};
  constexpr int32_t code9[] = {/* [:digit:] */ 0x30, 0x39};
  constexpr int32_t code10[] = {/* [:graph:] */ 0x21, 0x7e};
  constexpr int32_t code11[] = {/* [:lower:] */ 0x61, 0x7a};
  constexpr int32_t code12[] = {/* [:print:] */ 0x20, 0x7e};
  constexpr int32_t code13[] = {/* [:punct:] */ 0x21, 0x2f, 0x3a, 0x40, 0x5b, 0x60, 0x7b, 0x7e};
  constexpr int32_t code14[] = {/* [:space:] */ 0x9, 0xd, 0x20, 0x20};
  constexpr int32_t code15[] = {/* [:upper:] */ 0x41, 0x5a};
  constexpr int32_t code16[] = {/* [:word:] */ 0x30, 0x39, 0x41, 0x5a, 0x5f, 0x5f, 0x61, 0x7a};
  constexpr int32_t code17[] = {/* [:xdigit:] */ 0x30, 0x39, 0x41, 0x46, 0x61, 0x66};

  struct charGroup {
    std::string_view name;
    int sign;
    std::span<const int32_t> cls;
  };

  constexpr charGroup perlGroup[] = {
    {R"(\d)", +1, code1},
    {R"(\D)", -1, code1},
    {R"(\s)", +1, code2},
    {R"(\S)", -1, code2},
    {R"(\w)", +1, code3},
    {R"(\W)", -1, code3},
  };

  constexpr charGroup posixGroup[] = {
    {"[:alnum:]", +1, code4},
    {"[:^alnum:]", -1, code4},
    {"[:alpha:]", +1, code5},
    {"[:^alpha:]", -1, code5},
    {"[:ascii:]", +1, code6},
    {"[:^ascii:]", -1, code6},
    {"[:blank:]", +1, code7},
    {"[:^blank:]", -1, code7},
    {"[:cntrl:]", +1, code8},
    {"[:^cntrl:]", -1, code8},
    {"[:digit:]", +1, code9},
    {"[:^digit:]", -1, code9},
    {"[:graph:]", +1, code10},
    {"[:^graph:]", -1, code10},
    {"[:lower:]", +1, code11},
    {"[:^lower:]", -1, code11},
    {"[:print:]", +1, code12},
    {"[:^print:]", -1, code12},
    {"[:punct:]", +1, code13},
    {"[:^punct:]", -1, code13},
    {"[:space:]", +1, code14},
    {"[:^space:]", -1, code14},
    {"[:upper:]", +1, code15},
    {"[:^upper:]", -1, code15},
    {"[:word:]", +1, code16},
    {"[:^word:]", -1, code16},
    {"[:xdigit:]", +1, code17},
    {"[:^xdigit:]", -1, code17},
  };

  template<std::size_t N>
  auto lookupGroup(const charGroup (&groups)[N], std::string_view name) -> const charGroup* {
    for (const auto& g : groups) {
      if (g.name == name) {
        return &g;
      }
    }
    return nullptr;
  }

  // parsePerlClassEscape parses a leading Perl character class escape like \d from the beginning of s.
  // If one is present, it appends the characters to r and returns the new slice r and the remainder
  // of the string.
  auto parser::parsePerlClassEscape(std::string_view s, rbuf& r, std::string_view& rest) -> bool {
    rest = {};
    if (!has(flags, PerlX) || s.size() < 2 || s[0] != '\\') {
      return false;
    }
    auto* g = lookupGroup(perlGroup, s.substr(0, 2));
    if (g == nullptr) {
      return false;
    }
    rest = s.substr(2);
    appendGroup(r, g->sign, g->cls);
    return true;
  }

  // parseNamedClass parses a leading POSIX named character class like [:alnum:] from the beginning of
  // s. If one is present, it appends the characters to r and returns the new slice r and the
  // remainder of the string.
  auto parser::parseNamedClass(std::string_view s, rbuf& r, std::string_view& rest, error& err) -> bool {
    rest = {};
    err = nullptr;
    if (s.size() < 2 || s[0] != '[' || s[1] != ':') {
      return false;
    }

    auto i = s.substr(2).find(":]");
    if (i == std::string_view::npos) {
      return false;
    }
    i += 2;
    auto name = s.substr(0, i + 2);
    s = s.substr(i + 2);
    auto* g = lookupGroup(posixGroup, name);
    if (g == nullptr) {
      err = make_error(ErrInvalidCharRange, name);
      return false;
    }
    rest = s;
    appendGroup(r, g->sign, g->cls);
    return true;
  }

  void parser::appendGroup(rbuf& r, int sign, std::span<const int32_t> cls) {
    if (!has(flags, FoldCase)) {
      if (sign < 0) {
        appendNegatedClass(r, cls);
      } else {
        appendClass(r, cls);
      }
    } else {
      tmpClass.clear();
      appendFoldedClass(tmpClass, cls);
      cleanClass(tmpClass);
      if (sign < 0) {
        appendNegatedClass(r, tmpClass);
      } else {
        appendClass(r, tmpClass);
      }
    }
  }

  using table = std::span<const eo::detail::unicode::stride_range>;

  constexpr eo::detail::unicode::stride_range anyTableRanges[] = {{0, (1 << 16) - 1, 1}, {1 << 16, max_rune, 1}};
  constexpr eo::detail::unicode::stride_range asciiTableRanges[] = {{0, 0x7F, 1}};
  constexpr eo::detail::unicode::stride_range asciiFoldTableRanges[] = {
    {0, 0x7F, 1},
    {0x017F, 0x017F, 1}, // Old English long s (ſ), folds to S/s.
    {0x212A, 0x212A, 1}, // Kelvin K, folds to K/k.
  };

  // A RangeTable that may be nil.
  struct optional_table {
    table t;
    bool ok = false;
  };

  template<std::size_t N>
  auto lookupTable(const eo::detail::unicode::ranges::named_table (&tables)[N],
    std::string_view name) -> optional_table {
    auto it = std::lower_bound(std::begin(tables),
      std::end(tables),
      name,
      [](const eo::detail::unicode::ranges::named_table& t, std::string_view n) { return t.name < n; });
    if (it == std::end(tables) || it->name != name) {
      return {};
    }
    return {it->table, true};
  }

  // canonicalName returns the canonical lookup string for name. The canonical name has a leading
  // uppercase letter and then lowercase letters, and it omits all underscores, spaces, and hyphens.
  auto canonicalName(std::string_view name) -> std::string {
    std::string b;
    auto first = true;
    for (auto c : name) {
      if (c == '_' || c == '-' || c == ' ') {
        continue;
      }
      if (first) {
        if ('a' <= c && c <= 'z') {
          c = static_cast<char>(c - ('a' - 'A'));
        }
        first = false;
      } else if ('A' <= c && c <= 'Z') {
        c = static_cast<char>(c + ('a' - 'A'));
      }
      b += c;
    }
    return b;
  }

  // categoryAliases is a lazily constructed copy of unicode.CategoryAliases but with the keys passed
  // through canonicalName, to support inexact matches.
  auto categoryAliases() -> const std::unordered_map<std::string, std::string_view>& {
    static const auto m = [] {
      auto m = std::unordered_map<std::string, std::string_view>{};
      for (const auto& a : eo::detail::unicode::ranges::category_aliases) {
        m[canonicalName(a.name)] = a.actual;
      }
      return m;
    }();
    return m;
  }

  // unicodeTable returns the unicode.RangeTable identified by name and the table of additional
  // fold-equivalent code points. If sign < 0, the result should be inverted.
  void unicodeTable(std::string_view rawName, optional_table& tab, optional_table& fold, int& sign) {
    namespace u = eo::detail::unicode::ranges;
    auto name = canonicalName(rawName);
    tab = {};
    fold = {};
    sign = 0;

    // Special cases: Any, Assigned, and ASCII. Also LC is the only non-canonical Categories key, so
    // handle it here.
    if (name == "Any") {
      tab = {anyTableRanges, true};
      fold = tab;
      sign = +1;
      return;
    }
    if (name == "Assigned") {
      tab = lookupTable(u::categories, "Cn");
      fold = tab;
      sign = -1; // invert Cn (unassigned)
      return;
    }
    if (name == "Ascii") {
      tab = {asciiTableRanges, true};
      fold = {asciiFoldTableRanges, true};
      sign = +1;
      return;
    }
    if (name == "Lc") {
      tab = lookupTable(u::categories, "LC");
      fold = lookupTable(u::fold_category, "LC");
      sign = +1;
      return;
    }
    if (auto t = lookupTable(u::categories, name); t.ok) {
      tab = t;
      fold = lookupTable(u::fold_category, name);
      sign = +1;
      return;
    }
    if (auto t = lookupTable(u::scripts, name); t.ok) {
      tab = t;
      fold = lookupTable(u::fold_script, name);
      sign = +1;
      return;
    }

    // unicode.CategoryAliases makes liberal use of underscores in its names, but we want to match
    // ignoring the underscores, so make our own map with canonical names.
    const auto& aliases = categoryAliases();
    if (auto it = aliases.find(name); it != aliases.end() && !it->second.empty()) {
      tab = lookupTable(u::categories, it->second);
      fold = lookupTable(u::fold_category, it->second);
      sign = +1;
      return;
    }
  }

  void appendTable(rbuf& r, table x);
  void appendNegatedTable(rbuf& r, table x);

  // parseUnicodeClass parses a leading Unicode character class like \p{Han} from the beginning of s.
  // If one is present, it appends the characters to r and returns the new slice r and the remainder
  // of the string.
  auto parser::parseUnicodeClass(std::string_view s, rbuf& r, std::string_view& rest, error& err) -> bool {
    rest = {};
    err = nullptr;
    if (!has(flags, UnicodeGroups) || s.size() < 2 || s[0] != '\\' || (s[1] != 'p' && s[1] != 'P')) {
      return false;
    }

    // Committed to parse or return error.
    auto sign = +1;
    if (s[1] == 'P') {
      sign = -1;
    }
    auto t = s.substr(2);
    int32_t c = 0;
    if (err = nextRune(t, c, t); err != nullptr) {
      return false;
    }
    std::string_view seq, name;
    if (c != '{') {
      // Single-letter name.
      seq = s.substr(0, s.size() - t.size());
      name = seq.substr(2);
    } else {
      // Name is in braces.
      auto end = s.find('}');
      if (end == std::string_view::npos) {
        if (err = checkUTF8(s); err != nullptr) {
          return false;
        }
        err = make_error(ErrInvalidCharRange, s);
        return false;
      }
      seq = s.substr(0, end + 1);
      t = s.substr(end + 1);
      name = s.substr(3, end - 3);
      if (err = checkUTF8(name); err != nullptr) {
        return false;
      }
    }

    // Group can have leading negation too.  \p{^Han} == \P{Han}, \P{^Han} == \p{Han}.
    if (!name.empty() && name[0] == '^') {
      sign = -sign;
      name = name.substr(1);
    }

    optional_table tab, fold;
    int tsign = 0;
    unicodeTable(name, tab, fold, tsign);
    if (!tab.ok) {
      err = make_error(ErrInvalidCharRange, seq);
      return false;
    }
    if (tsign < 0) {
      sign = -sign;
    }

    if (!has(flags, FoldCase) || !fold.ok) {
      if (sign > 0) {
        appendTable(r, tab.t);
      } else {
        appendNegatedTable(r, tab.t);
      }
    } else {
      // Merge and clean tab and fold in a temporary buffer. This is necessary for the negative case
      // and just tidy for the positive case.
      tmpClass.clear();
      appendTable(tmpClass, tab.t);
      appendTable(tmpClass, fold.t);
      cleanClass(tmpClass);
      if (sign > 0) {
        appendClass(r, tmpClass);
      } else {
        appendNegatedClass(r, tmpClass);
      }
    }
    rest = t;
    return true;
  }

  // parseClass parses a character class at the beginning of s and pushes it onto the parse stack.
  auto parser::parseClass(std::string_view s, std::string_view& rest) -> error {
    rest = {};
    auto t = s.substr(1); // chop [
    auto re = newRegexp(OpCharClass);
    re->Flags = flags;
    auto cls = rbuf{};

    auto sign = +1;
    if (!t.empty() && t[0] == '^') {
      sign = -1;
      t = t.substr(1);

      // If character class does not match \n, add it here, so that negation later will do the right
      // thing.
      if (!has(flags, ClassNL)) {
        cls.insert(cls.end(), {'\n', '\n'});
      }
    }

    auto first = true; // ] and - are okay as first char in class
    while (t.empty() || t[0] != ']' || first) {
      // POSIX: - is only okay unescaped as first or last in class. Perl: - is okay anywhere.
      if (!t.empty() && t[0] == '-' && !has(flags, PerlX) && !first && (t.size() == 1 || t[1] != ']')) {
        auto size = t.size() > 1 ? decode(t.substr(1)).second : 0;
        return make_error(ErrInvalidCharRange, t.substr(0, 1 + static_cast<std::size_t>(size)));
      }
      first = false;

      // Look for POSIX [:alnum:] etc.
      if (t.size() > 2 && t[0] == '[' && t[1] == ':') {
        std::string_view nt;
        error err;
        auto found = parseNamedClass(t, cls, nt, err);
        if (err != nullptr) {
          return err;
        }
        if (found) {
          t = nt;
          continue;
        }
      }

      // Look for Unicode character group like \p{Han}.
      {
        std::string_view nt;
        error err;
        auto found = parseUnicodeClass(t, cls, nt, err);
        if (err != nullptr) {
          return err;
        }
        if (found) {
          t = nt;
          continue;
        }
      }

      // Look for Perl character class symbols (extension).
      {
        std::string_view nt;
        if (parsePerlClassEscape(t, cls, nt)) {
          t = nt;
          continue;
        }
      }

      // Single character or simple range.
      auto rng = t;
      int32_t lo = 0, hi = 0;
      if (auto err = parseClassChar(t, s, lo, t); err != nullptr) {
        return err;
      }
      hi = lo;
      // [a-] means (a|-) so check for final ].
      if (t.size() >= 2 && t[0] == '-' && t[1] != ']') {
        t = t.substr(1);
        if (auto err = parseClassChar(t, s, hi, t); err != nullptr) {
          return err;
        }
        if (hi < lo) {
          rng = rng.substr(0, rng.size() - t.size());
          return make_error(ErrInvalidCharRange, rng);
        }
      }
      if (!has(flags, FoldCase)) {
        appendRange(cls, lo, hi);
      } else {
        appendFoldedRange(cls, lo, hi);
      }
    }
    t = t.substr(1); // chop ]

    cleanClass(cls);
    if (sign < 0) {
      negateClass(cls);
    }
    re->Rune = to_runes(cls);
    push(re);
    rest = t;
    return nullptr;
  }

  // cleanClass sorts the ranges (pairs of elements of r), merges them, and eliminates duplicates.
  auto cleanClass(runes& rp) -> runes {
    // Sort by lo increasing, hi decreasing to break ties. Ties of both are equal pairs, so the order
    // that Go's unstable sort.Sort leaves them in cannot be told apart.
    {
      auto n = static_cast<std::size_t>(eo::len(rp) / 2);
      auto pairs = std::vector<std::pair<int32_t, int32_t>>(n);
      auto* d = rp.data();
      for (std::size_t i = 0; i < n; i++) {
        pairs[i] = {d[2 * i], d[2 * i + 1]};
      }
      std::sort(pairs.begin(), pairs.end(), [](const auto& a, const auto& b) {
        return a.first < b.first || (a.first == b.first && a.second > b.second);
      });
      for (std::size_t i = 0; i < n; i++) {
        d[2 * i] = pairs[i].first;
        d[2 * i + 1] = pairs[i].second;
      }
    }

    auto r = rp;
    if (eo::len(r) < 2) {
      return r;
    }

    // Merge abutting, overlapping.
    int64_t w = 2; // write index
    for (int64_t i = 2; i < eo::len(r); i += 2) {
      auto lo = eo::at(r, i);
      auto hi = eo::at(r, i + 1);
      if (lo <= eo::at(r, w - 1) + 1) {
        // merge with previous range
        if (hi > eo::at(r, w - 1)) {
          eo::at(r, w - 1) = hi;
        }
        continue;
      }
      // new disjoint range
      eo::at(r, w) = lo;
      eo::at(r, w + 1) = hi;
      w += 2;
    }

    return eo::subslice(r, 0, w);
  }

  // cleanClass of a class that is being built.
  void cleanClass(rbuf& r) {
    auto n = r.size() / 2;
    auto pairs = std::vector<std::pair<int32_t, int32_t>>(n);
    for (std::size_t i = 0; i < n; i++) {
      pairs[i] = {r[2 * i], r[2 * i + 1]};
    }
    std::sort(pairs.begin(), pairs.end(), [](const auto& a, const auto& b) {
      return a.first < b.first || (a.first == b.first && a.second > b.second);
    });
    for (std::size_t i = 0; i < n; i++) {
      r[2 * i] = pairs[i].first;
      r[2 * i + 1] = pairs[i].second;
    }
    if (r.size() < 2) {
      return;
    }

    // Merge abutting, overlapping.
    std::size_t w = 2; // write index
    for (std::size_t i = 2; i < r.size(); i += 2) {
      auto lo = r[i];
      auto hi = r[i + 1];
      if (lo <= r[w - 1] + 1) {
        // merge with previous range
        if (hi > r[w - 1]) {
          r[w - 1] = hi;
        }
        continue;
      }
      // new disjoint range
      r[w] = lo;
      r[w + 1] = hi;
      w += 2;
    }
    r.resize(w);
  }

  // inCharClass reports whether r is in the class. It assumes the class has been cleaned by cleanClass.
  auto inCharClass(int32_t r, const runes& cls) -> bool {
    int64_t lo = 0;
    int64_t hi = eo::len(cls) / 2;
    while (lo < hi) {
      auto m = lo + (hi - lo) / 2;
      if (r > eo::at(cls, 2 * m + 1)) {
        lo = m + 1;
      } else {
        hi = m;
      }
    }
    return lo < eo::len(cls) / 2 && eo::at(cls, 2 * lo) <= r && r <= eo::at(cls, 2 * lo + 1);
  }

  // appendLiteral appends the literal x to the class r.
  void appendLiteral(rbuf& r, int32_t x, Flags flags) {
    if (has(flags, FoldCase)) {
      appendFoldedRange(r, x, x);
      return;
    }
    appendRange(r, x, x);
  }

  // appendRange appends the range lo-hi to the class r.
  void appendRange(rbuf& r, int32_t lo, int32_t hi) {
    // Expand last range or next to last range if it overlaps or abuts. Checking two ranges helps when
    // appending case-folded alphabets, so that one range can be expanding A-Z and the other
    // expanding a-z.
    auto n = r.size();
    for (std::size_t i = 2; i <= 4; i += 2) { // twice, using i=2, i=4
      if (n >= i) {
        auto rlo = r[n - i];
        auto rhi = r[n - i + 1];
        if (lo <= rhi + 1 && rlo <= hi + 1) {
          if (lo < rlo) {
            r[n - i] = lo;
          }
          if (hi > rhi) {
            r[n - i + 1] = hi;
          }
          return;
        }
      }
    }

    r.push_back(lo);
    r.push_back(hi);
  }

  // appendFoldedRange appends the range lo-hi and its case folding-equivalent runes to the class r.
  void appendFoldedRange(rbuf& r, int32_t lo, int32_t hi) {
    // Optimizations.
    if (lo <= minFold && hi >= maxFold) {
      // Range is full: folding can't add more.
      appendRange(r, lo, hi);
      return;
    }
    if (hi < minFold || lo > maxFold) {
      // Range is outside folding possibilities.
      appendRange(r, lo, hi);
      return;
    }
    if (lo < minFold) {
      // [lo, minFold-1] needs no folding.
      appendRange(r, lo, minFold - 1);
      lo = minFold;
    }
    if (hi > maxFold) {
      // [maxFold+1, hi] needs no folding.
      appendRange(r, maxFold + 1, hi);
      hi = maxFold;
    }

    // Brute force. Depend on appendRange to coalesce ranges on the fly.
    for (auto c = lo; c <= hi; c++) {
      appendRange(r, c, c);
      auto f = simple_fold(c);
      while (f != c) {
        appendRange(r, f, f);
        f = simple_fold(f);
      }
    }
  }

  // appendClass appends the class x to the class r. It assumes x is clean.
  void appendClass(rbuf& r, std::span<const int32_t> x) {
    for (std::size_t i = 0; i < x.size(); i += 2) {
      appendRange(r, x[i], x[i + 1]);
    }
  }

  // appendFoldedClass appends the case folding of the class x to the class r.
  void appendFoldedClass(rbuf& r, std::span<const int32_t> x) {
    for (std::size_t i = 0; i < x.size(); i += 2) {
      appendFoldedRange(r, x[i], x[i + 1]);
    }
  }

  // appendNegatedClass appends the negation of the class x to the class r. It assumes x is clean.
  void appendNegatedClass(rbuf& r, std::span<const int32_t> x) {
    auto nextLo = int32_t{0};
    for (std::size_t i = 0; i < x.size(); i += 2) {
      auto lo = x[i];
      auto hi = x[i + 1];
      if (nextLo <= lo - 1) {
        appendRange(r, nextLo, lo - 1);
      }
      nextLo = hi + 1;
    }
    if (nextLo <= max_rune) {
      appendRange(r, nextLo, max_rune);
    }
  }

  // appendTable appends x to the class r.
  void appendTable(rbuf& r, table x) {
    for (const auto& xr : x) {
      auto lo = static_cast<int32_t>(xr.lo);
      auto hi = static_cast<int32_t>(xr.hi);
      auto stride = static_cast<int32_t>(xr.stride);
      if (stride == 1) {
        appendRange(r, lo, hi);
        continue;
      }
      for (auto c = lo; c <= hi; c += stride) {
        appendRange(r, c, c);
      }
    }
  }

  // appendNegatedTable appends the negation of x to the class r.
  void appendNegatedTable(rbuf& r, table x) {
    auto nextLo = int32_t{0}; // lo end of next class to add
    for (const auto& xr : x) {
      auto lo = static_cast<int32_t>(xr.lo);
      auto hi = static_cast<int32_t>(xr.hi);
      auto stride = static_cast<int32_t>(xr.stride);
      if (stride == 1) {
        if (nextLo <= lo - 1) {
          appendRange(r, nextLo, lo - 1);
        }
        nextLo = hi + 1;
        continue;
      }
      for (auto c = lo; c <= hi; c += stride) {
        if (nextLo <= c - 1) {
          appendRange(r, nextLo, c - 1);
        }
        nextLo = c + 1;
      }
    }
    if (nextLo <= max_rune) {
      appendRange(r, nextLo, max_rune);
    }
  }

  // negateClass overwrites r with r's negation. It assumes the class r is already clean.
  void negateClass(rbuf& r) {
    auto nextLo = int32_t{0}; // lo end of next class to add
    std::size_t w = 0; // write index
    for (std::size_t i = 0; i < r.size(); i += 2) {
      auto lo = r[i];
      auto hi = r[i + 1];
      if (nextLo <= lo - 1) {
        r[w] = nextLo;
        r[w + 1] = lo - 1;
        w += 2;
      }
      nextLo = hi + 1;
    }
    r.resize(w);
    if (nextLo <= max_rune) {
      // It's possible for the negation to have one more range - this one - than the original class,
      // so use append.
      r.push_back(nextLo);
      r.push_back(max_rune);
    }
  }

  auto checkUTF8(std::string_view s) -> error {
    while (!s.empty()) {
      auto [r, size] = decode(s);
      if (r == rune_error && size == 1) {
        return make_error(ErrInvalidUTF8, s);
      }
      s = s.substr(static_cast<std::size_t>(size));
    }
    return nullptr;
  }

  auto nextRune(std::string_view s, int32_t& c, std::string_view& t) -> error {
    auto [r, size] = decode(s);
    if (r == rune_error && size == 1) {
      c = 0;
      auto err = make_error(ErrInvalidUTF8, s);
      t = {};
      return err;
    }
    c = r;
    t = s.substr(static_cast<std::size_t>(size));
    return nullptr;
  }

  auto isalnum(int32_t c) -> bool {
    return ('0' <= c && c <= '9') || ('A' <= c && c <= 'Z') || ('a' <= c && c <= 'z');
  }

  auto unhex(int32_t c) -> int32_t {
    if ('0' <= c && c <= '9') {
      return c - '0';
    }
    if ('a' <= c && c <= 'f') {
      return c - 'a' + 10;
    }
    if ('A' <= c && c <= 'F') {
      return c - 'A' + 10;
    }
    return -1;
  }

  auto parse(std::string_view s, Flags flags) -> std::tuple<ptr<Regexp>, error> {
    if (has(flags, Literal)) {
      // Trivial parser for literal string.
      if (auto err = checkUTF8(s); err != nullptr) {
        return {nullptr, err};
      }
      return {literalRegexp(s, flags), nullptr};
    }

    // Otherwise, must do real work.
    parser p;
    int32_t c = 0;
    Op o{};
    std::string_view lastRepeat;
    p.flags = flags;
    p.wholeRegexp = s;
    auto t = s;
    while (!t.empty()) {
      std::string_view repeat;
      error err;
      switch (t[0]) {
      default:
        if (err = nextRune(t, c, t); err != nullptr) {
          return {nullptr, err};
        }
        p.literal(c);
        break;

      case '(':
        if (has(p.flags, PerlX) && t.size() >= 2 && t[1] == '?') {
          // Flag changes and non-capturing groups.
          if (err = p.parsePerlFlags(t, t); err != nullptr) {
            return {nullptr, err};
          }
          break;
        }
        p.numCap++;
        p.op(opLeftParen)->Cap = p.numCap;
        t = t.substr(1);
        break;
      case '|':
        p.parseVerticalBar();
        t = t.substr(1);
        break;
      case ')':
        if (err = p.parseRightParen(); err != nullptr) {
          return {nullptr, err};
        }
        t = t.substr(1);
        break;
      case '^':
        if (has(p.flags, OneLine)) {
          p.op(OpBeginText);
        } else {
          p.op(OpBeginLine);
        }
        t = t.substr(1);
        break;
      case '$':
        if (has(p.flags, OneLine)) {
          auto re = p.op(OpEndText);
          re->Flags = re->Flags | WasDollar;
        } else {
          p.op(OpEndLine);
        }
        t = t.substr(1);
        break;
      case '.':
        if (has(p.flags, DotNL)) {
          p.op(OpAnyChar);
        } else {
          p.op(OpAnyCharNotNL);
        }
        t = t.substr(1);
        break;
      case '[':
        if (err = p.parseClass(t, t); err != nullptr) {
          return {nullptr, err};
        }
        break;
      case '*':
      case '+':
      case '?': {
        auto before = t;
        switch (t[0]) {
        case '*':
          o = OpStar;
          break;
        case '+':
          o = OpPlus;
          break;
        case '?':
          o = OpQuest;
          break;
        }
        auto after = t.substr(1);
        std::tie(after, err) = p.repeat(o, 0, 0, before, after, lastRepeat);
        if (err != nullptr) {
          return {nullptr, err};
        }
        repeat = before;
        t = after;
        break;
      }
      case '{': {
        o = OpRepeat;
        auto before = t;
        int64_t min = 0, max = 0;
        std::string_view after;
        auto ok = p.parseRepeat(t, min, max, after);
        if (!ok) {
          // If the repeat cannot be parsed, { is a literal.
          p.literal('{');
          t = t.substr(1);
          break;
        }
        if (min < 0 || min > 1000 || max > 1000 || (max >= 0 && min > max)) {
          // Numbers were too big, or max is present and min > max.
          return {nullptr, make_error(ErrInvalidRepeatSize, before.substr(0, before.size() - after.size()))};
        }
        std::tie(after, err) = p.repeat(o, min, max, before, after, lastRepeat);
        if (err != nullptr) {
          return {nullptr, err};
        }
        repeat = before;
        t = after;
        break;
      }
      case '\\': {
        if (has(p.flags, PerlX) && t.size() >= 2) {
          auto done = true;
          switch (t[1]) {
          case 'A':
            p.op(OpBeginText);
            t = t.substr(2);
            break;
          case 'b':
            p.op(OpWordBoundary);
            t = t.substr(2);
            break;
          case 'B':
            p.op(OpNoWordBoundary);
            t = t.substr(2);
            break;
          case 'C':
            // any byte; not supported
            return {nullptr, make_error(ErrInvalidEscape, t.substr(0, 2))};
          case 'Q': {
            // \Q ... \E: the ... is always literals
            std::string_view lit;
            auto rest = t.substr(2);
            if (auto i = rest.find(R"(\E)"); i != std::string_view::npos) {
              lit = rest.substr(0, i);
              t = rest.substr(i + 2);
            } else {
              lit = rest;
              t = {};
            }
            while (!lit.empty()) {
              int32_t lc = 0;
              std::string_view lrest;
              if (auto lerr = nextRune(lit, lc, lrest); lerr != nullptr) {
                return {nullptr, lerr};
              }
              p.literal(lc);
              lit = lrest;
            }
            break;
          }
          case 'z':
            p.op(OpEndText);
            t = t.substr(2);
            break;
          default:
            done = false;
          }
          if (done) {
            break;
          }
        }

        auto re = p.newRegexp(OpCharClass);
        re->Flags = p.flags;

        // Look for Unicode character group like \p{Han}
        if (t.size() >= 2 && (t[1] == 'p' || t[1] == 'P')) {
          std::string_view rest;
          error uerr;
          auto r = rbuf{};
          auto found = p.parseUnicodeClass(t, r, rest, uerr);
          if (uerr != nullptr) {
            return {nullptr, uerr};
          }
          if (found) {
            re->Rune = to_runes(r);
            t = rest;
            p.push(re);
            break;
          }
        }

        // Perl character class escape.
        {
          std::string_view rest;
          auto r = rbuf{};
          if (p.parsePerlClassEscape(t, r, rest)) {
            re->Rune = to_runes(r);
            t = rest;
            p.push(re);
            break;
          }
        }
        p.reuse(re);

        // Ordinary single-character escape.
        if (err = p.parseEscape(t, c, t); err != nullptr) {
          return {nullptr, err};
        }
        p.literal(c);
        break;
      }
      }
      lastRepeat = repeat;
    }

    p.concat();
    if (p.swapVerticalBar()) {
      // pop vertical bar
      p.stack = eo::subslice(p.stack, 0, eo::len(p.stack) - 1);
    }
    p.alternate();

    auto n = eo::len(p.stack);
    if (n != 1) {
      return {nullptr, make_error(ErrMissingParen, s)};
    }
    return {eo::at(p.stack, 0), nullptr};
  }

  // regexp.go: printing.

  // printFlags is a bit set indicating which flags (including non-capturing parens) to print around a
  // regexp.
  using printFlags = uint8_t;

  constexpr printFlags flagI = 1; // (?i:
  constexpr printFlags flagM = 2; // (?m:
  constexpr printFlags flagS = 4; // (?s:
  constexpr printFlags flagOff = 8; // )
  constexpr printFlags flagPrec = 16; // (?: )
  constexpr int negShift = 5; // flagI<<negShift is (?-i:

  using flag_map = std::unordered_map<const Regexp*, printFlags>;

  // addSpan enables the flags f around start..last, by setting flags[start] = f and
  // flags[last] = flagOff.
  void addSpan(const ptr<Regexp>& start, const ptr<Regexp>& last, printFlags f, flag_map& flags) {
    flags[start.get()] = f;
    flags[last.get()] |= flagOff; // maybe start==last
  }

  // calcFlags calculates the flags to print around each subexpression in re, storing that information
  // in flags[sub] for each affected subexpression. calcFlags also calculates the flags that must be
  // active or can't be active around re and returns those flags.
  auto calcFlags(const ptr<Regexp>& re, flag_map& flags) -> std::pair<printFlags, printFlags> {
    auto o = re->Op;
    if (o == OpLiteral) {
      // If literal is fold-sensitive, return (flagI, 0) or (0, flagI) according to whether (?i) is
      // active. If literal is not fold-sensitive, return 0, 0.
      for (auto r : re->Rune) {
        if (minFold <= r && r <= maxFold && simple_fold(r) != r) {
          if (has(re->Flags, FoldCase)) {
            return {flagI, 0};
          }
          return {0, flagI};
        }
      }
      return {0, 0};
    }
    if (o == OpCharClass) {
      // If literal is fold-sensitive, return 0, flagI - (?i) has been compiled out. If literal is not
      // fold-sensitive, return 0, 0.
      for (int64_t i = 0; i < eo::len(re->Rune); i += 2) {
        auto lo = std::max(minFold, eo::at(re->Rune, i));
        auto hi = std::min(maxFold, eo::at(re->Rune, i + 1));
        for (auto r = lo; r <= hi; r++) {
          for (auto f = simple_fold(r); f != r; f = simple_fold(f)) {
            if (!(lo <= f && f <= hi) && !inCharClass(f, re->Rune)) {
              return {0, flagI};
            }
          }
        }
      }
      return {0, 0};
    }
    if (o == OpAnyCharNotNL) { // (?-s).
      return {0, flagS};
    }
    if (o == OpAnyChar) { // (?s).
      return {flagS, 0};
    }
    if (o == OpBeginLine || o == OpEndLine) { // (?m)^ (?m)$
      return {flagM, 0};
    }
    if (o == OpEndText) {
      if (has(re->Flags, WasDollar)) { // (?-m)$
        return {0, flagM};
      }
      return {0, 0};
    }
    if (o == OpCapture || o == OpStar || o == OpPlus || o == OpQuest || o == OpRepeat) {
      return calcFlags(eo::at(re->Sub, 0), flags);
    }
    if (o == OpConcat || o == OpAlternate) {
      // Gather the must and cant for each subexpression. When we find a conflicting subexpression,
      // insert the necessary flags around the previously identified span and start over.
      printFlags must = 0, cant = 0, allCant = 0;
      int64_t start = 0;
      int64_t last = 0;
      auto did = false;
      for (int64_t i = 0; i < eo::len(re->Sub); i++) {
        auto [subMust, subCant] = calcFlags(eo::at(re->Sub, i), flags);
        if ((must & subCant) != 0 || (subMust & cant) != 0) {
          if (must != 0) {
            addSpan(eo::at(re->Sub, start), eo::at(re->Sub, last), must, flags);
          }
          must = 0;
          cant = 0;
          start = i;
          did = true;
        }
        must |= subMust;
        cant |= subCant;
        allCant |= subCant;
        if (subMust != 0) {
          last = i;
        }
        if (must == 0 && start == i) {
          start++;
        }
      }
      if (!did) {
        // No conflicts: pass the accumulated must and cant upward.
        return {must, cant};
      }
      if (must != 0) {
        // Conflicts found; need to finish final span.
        addSpan(eo::at(re->Sub, start), eo::at(re->Sub, last), must, flags);
      }
      return {0, allCant};
    }
    return {0, 0};
  }

  constexpr std::string_view meta = R"(\.+*?()|[]{}^$)";

  void escape(std::string& b, int32_t r, bool force) {
    if (eo::unicode::IsPrint(r)) {
      if ((r >= 0 && r < 0x80 && meta.find(static_cast<char>(r)) != std::string_view::npos) || force) {
        b += '\\';
      }
      eo::detail::append_rune(b, r);
      return;
    }

    switch (r) {
    case '\a':
      b += R"(\a)";
      break;
    case '\f':
      b += R"(\f)";
      break;
    case '\n':
      b += R"(\n)";
      break;
    case '\r':
      b += R"(\r)";
      break;
    case '\t':
      b += R"(\t)";
      break;
    case '\v':
      b += R"(\v)";
      break;
    default:
      if (r < 0x100) {
        b += R"(\x)";
        auto s = eo::strconv::FormatInt(r, 16);
        if (s.size() == 1) {
          b += '0';
        }
        b += s;
        break;
      }
      b += R"(\x{)";
      b += eo::strconv::FormatInt(r, 16);
      b += "}";
    }
  }

  auto lookup(const flag_map& flags, const Regexp* re) -> printFlags {
    auto it = flags.find(re);
    return it == flags.end() ? printFlags{0} : it->second;
  }

  // writeRegexp writes the Perl syntax for the regular expression re to b.
  void writeRegexp(std::string& b, const ptr<Regexp>& re, printFlags f, const flag_map& flags) {
    f |= lookup(flags, re.get());
    if ((f & flagPrec) != 0 && (f & ~(flagOff | flagPrec)) != 0 && (f & flagOff) != 0) {
      // flagPrec is redundant with other flags being added and terminated
      f &= ~flagPrec;
    }
    if ((f & ~(flagOff | flagPrec)) != 0) {
      b += "(?";
      if ((f & flagI) != 0) {
        b += "i";
      }
      if ((f & flagM) != 0) {
        b += "m";
      }
      if ((f & flagS) != 0) {
        b += "s";
      }
      if ((f & ((flagM | flagS) << negShift)) != 0) {
        b += "-";
        if ((f & (flagM << negShift)) != 0) {
          b += "m";
        }
        if ((f & (flagS << negShift)) != 0) {
          b += "s";
        }
      }
      b += ":";
    }
    // Go defers the closing parentheses; they run when writeRegexp returns.
    auto closing = 0;
    if ((f & flagOff) != 0) {
      closing++;
    }
    if ((f & flagPrec) != 0) {
      b += "(?:";
      closing++;
    }

    auto o = re->Op;
    if (o == OpNoMatch) {
      b += R"([^\x00-\x{10FFFF}])";
    } else if (o == OpEmptyMatch) {
      b += "(?:)";
    } else if (o == OpLiteral) {
      for (auto r : re->Rune) {
        escape(b, r, false);
      }
    } else if (o == OpCharClass) {
      if (eo::len(re->Rune) % 2 != 0) {
        b += "[invalid char class]";
      } else {
        b += '[';
        if (eo::len(re->Rune) == 0) {
          b += R"(^\x00-\x{10FFFF})";
        } else if (eo::at(re->Rune, 0) == 0 && eo::at(re->Rune, eo::len(re->Rune) - 1) == max_rune &&
          eo::len(re->Rune) > 2) {
          // Contains 0 and MaxRune. Probably a negated class. Print the gaps.
          b += '^';
          for (int64_t i = 1; i < eo::len(re->Rune) - 1; i += 2) {
            auto lo = eo::at(re->Rune, i) + 1;
            auto hi = eo::at(re->Rune, i + 1) - 1;
            escape(b, lo, lo == '-');
            if (lo != hi) {
              if (hi != lo + 1) {
                b += '-';
              }
              escape(b, hi, hi == '-');
            }
          }
        } else {
          for (int64_t i = 0; i < eo::len(re->Rune); i += 2) {
            auto lo = eo::at(re->Rune, i);
            auto hi = eo::at(re->Rune, i + 1);
            escape(b, lo, lo == '-');
            if (lo != hi) {
              if (hi != lo + 1) {
                b += '-';
              }
              escape(b, hi, hi == '-');
            }
          }
        }
        b += ']';
      }
    } else if (o == OpAnyCharNotNL || o == OpAnyChar) {
      b += ".";
    } else if (o == OpBeginLine) {
      b += "^";
    } else if (o == OpEndLine) {
      b += "$";
    } else if (o == OpBeginText) {
      b += R"(\A)";
    } else if (o == OpEndText) {
      if (has(re->Flags, WasDollar)) {
        b += "$";
      } else {
        b += R"(\z)";
      }
    } else if (o == OpWordBoundary) {
      b += R"(\b)";
    } else if (o == OpNoWordBoundary) {
      b += R"(\B)";
    } else if (o == OpCapture) {
      if (!re->Name.empty()) {
        b += "(?P<";
        b += re->Name;
        b += '>';
      } else {
        b += '(';
      }
      if (eo::at(re->Sub, 0)->Op != OpEmptyMatch) {
        writeRegexp(b, eo::at(re->Sub, 0), lookup(flags, eo::at(re->Sub, 0).get()), flags);
      }
      b += ')';
    } else if (o == OpStar || o == OpPlus || o == OpQuest || o == OpRepeat) {
      printFlags p = 0;
      auto sub = eo::at(re->Sub, 0);
      if (sub->Op > OpCapture || (sub->Op == OpLiteral && eo::len(sub->Rune) > 1)) {
        p = flagPrec;
      }
      writeRegexp(b, sub, p, flags);

      if (o == OpStar) {
        b += '*';
      } else if (o == OpPlus) {
        b += '+';
      } else if (o == OpQuest) {
        b += '?';
      } else if (o == OpRepeat) {
        b += '{';
        b += eo::strconv::Itoa(re->Min);
        if (re->Max != re->Min) {
          b += ',';
          if (re->Max >= 0) {
            b += eo::strconv::Itoa(re->Max);
          }
        }
        b += '}';
      }
      if (has(re->Flags, NonGreedy)) {
        b += '?';
      }
    } else if (o == OpConcat) {
      for (auto& sub : re->Sub) {
        printFlags p = 0;
        if (sub->Op == OpAlternate) {
          p = flagPrec;
        }
        writeRegexp(b, sub, p, flags);
      }
    } else if (o == OpAlternate) {
      for (int64_t i = 0; i < eo::len(re->Sub); i++) {
        if (i > 0) {
          b += '|';
        }
        writeRegexp(b, eo::at(re->Sub, i), 0, flags);
      }
    } else {
      b += "<invalid op" + eo::strconv::Itoa(static_cast<int64_t>(re->Op._eo_value)) + ">";
    }
    for (; closing > 0; closing--) {
      b += ')';
    }
  }

  void capNames(const ptr<Regexp>& re, slice<std::string>& names) {
    if (re->Op == OpCapture) {
      eo::at(names, re->Cap) = re->Name;
    }
    for (auto& sub : re->Sub) {
      capNames(sub, names);
    }
  }

  // simplify1 implements Simplify for the unary OpStar, OpPlus, and OpQuest operators.
  auto simplify1(Op op, Flags flags, ptr<Regexp> sub, ptr<Regexp> re) -> ptr<Regexp> {
    // Special case: repeat the empty string as much as you want, but it's still the empty string.
    if (sub->Op == OpEmptyMatch) {
      return sub;
    }
    // The operators are idempotent if the flags match.
    if (op == sub->Op && (flags & NonGreedy) == (sub->Flags & NonGreedy)) {
      return sub;
    }
    if (re != nullptr && re->Op == op && (re->Flags & NonGreedy) == (flags & NonGreedy) && sub == eo::at(re->Sub, 0)) {
      return re;
    }

    re = New<Regexp>(Regexp{.Op = op, .Flags = flags});
    re->Sub = eo::append(local_storage<ptr<Regexp>>(0, 1), {sub});
    return re;
  }

  // compile.go

  // A patchList is a list of instruction pointers that need to be filled in (patched).
  struct patchList {
    uint32_t head, tail;
  };

  auto makePatchList(uint32_t n) -> patchList {
    return patchList{n, n};
  }

  void patch(patchList l, Prog& p, uint32_t val) {
    auto head = l.head;
    while (head != 0) {
      auto& i = eo::at(p.Inst, head >> 1);
      if ((head & 1) == 0) {
        head = i.Out;
        i.Out = val;
      } else {
        head = i.Arg;
        i.Arg = val;
      }
    }
  }

  auto append(patchList l1, Prog& p, patchList l2) -> patchList {
    if (l1.head == 0) {
      return l2;
    }
    if (l2.head == 0) {
      return l1;
    }

    auto& i = eo::at(p.Inst, l1.tail >> 1);
    if ((l1.tail & 1) == 0) {
      i.Out = l2.head;
    } else {
      i.Arg = l2.head;
    }
    return patchList{l1.head, l2.tail};
  }

  // A frag represents a compiled program fragment.
  struct frag {
    uint32_t i = 0; // index of first instruction
    patchList out{}; // where to record end instruction
    bool nullable = false; // whether fragment can match empty string
  };

  const auto anyRuneNotNL = slice<int32_t>::of({0, '\n' - 1, '\n' + 1, max_rune});
  const auto anyRune = slice<int32_t>::of({0, max_rune});

  struct compiler {
    ptr<Prog> p;

    void init() {
      p = New<Prog>();
      p->NumCap = 2; // implicit ( and ) for whole match $0
      inst(InstFail);
    }

    auto inst(InstOp op) -> frag {
      auto f = frag{.i = static_cast<uint32_t>(eo::len(p->Inst)), .nullable = true};
      p->Inst = eo::append(p->Inst, {Inst{.Op = op}});
      return f;
    }

    auto nop() -> frag {
      auto f = inst(InstNop);
      f.out = makePatchList(f.i << 1);
      return f;
    }

    auto fail() -> frag {
      return frag{};
    }

    auto cap(uint32_t arg) -> frag {
      auto f = inst(InstCapture);
      f.out = makePatchList(f.i << 1);
      eo::at(p->Inst, f.i).Arg = arg;

      if (p->NumCap < static_cast<int64_t>(arg) + 1) {
        p->NumCap = static_cast<int64_t>(arg) + 1;
      }
      return f;
    }

    auto cat(frag f1, frag f2) -> frag {
      // concat of failure is failure
      if (f1.i == 0 || f2.i == 0) {
        return frag{};
      }

      patch(f1.out, *p, f2.i);
      return frag{f1.i, f2.out, f1.nullable && f2.nullable};
    }

    auto alt(frag f1, frag f2) -> frag {
      // alt of failure is other
      if (f1.i == 0) {
        return f2;
      }
      if (f2.i == 0) {
        return f1;
      }

      auto f = inst(InstAlt);
      auto& i = eo::at(p->Inst, f.i);
      i.Out = f1.i;
      i.Arg = f2.i;
      f.out = append(f1.out, *p, f2.out);
      f.nullable = f1.nullable || f2.nullable;
      return f;
    }

    auto quest(frag f1, bool nongreedy) -> frag {
      auto f = inst(InstAlt);
      auto& i = eo::at(p->Inst, f.i);
      if (nongreedy) {
        i.Arg = f1.i;
        f.out = makePatchList(f.i << 1);
      } else {
        i.Out = f1.i;
        f.out = makePatchList(f.i << 1 | 1);
      }
      f.out = append(f.out, *p, f1.out);
      return f;
    }

    // loop returns the fragment for the main loop of a plus or star.
    auto loop(frag f1, bool nongreedy) -> frag {
      auto f = inst(InstAlt);
      auto& i = eo::at(p->Inst, f.i);
      if (nongreedy) {
        i.Arg = f1.i;
        f.out = makePatchList(f.i << 1);
      } else {
        i.Out = f1.i;
        f.out = makePatchList(f.i << 1 | 1);
      }
      patch(f1.out, *p, f.i);
      return f;
    }

    auto star(frag f1, bool nongreedy) -> frag {
      if (f1.nullable) {
        // Use (f1+)? to get priority match order correct. See golang.org/issue/46123.
        return quest(plus(f1, nongreedy), nongreedy);
      }
      return loop(f1, nongreedy);
    }

    auto plus(frag f1, bool nongreedy) -> frag {
      return frag{f1.i, loop(f1, nongreedy).out, f1.nullable};
    }

    auto empty(EmptyOp op) -> frag {
      auto f = inst(InstEmptyWidth);
      eo::at(p->Inst, f.i).Arg = static_cast<uint32_t>(op._eo_value);
      f.out = makePatchList(f.i << 1);
      return f;
    }

    auto rune(slice<int32_t> r, Flags flags) -> frag {
      auto f = inst(InstRune);
      f.nullable = false;
      auto& i = eo::at(p->Inst, f.i);
      i.Rune = r;
      flags = flags & FoldCase; // only relevant flag is FoldCase
      if (eo::len(r) != 1 || simple_fold(eo::at(r, 0)) == eo::at(r, 0)) {
        // and sometimes not even that
        flags = flags & ~FoldCase;
      }
      i.Arg = static_cast<uint32_t>(flags._eo_value);
      f.out = makePatchList(f.i << 1);

      // Special cases for exec machine.
      if (!has(flags, FoldCase) && (eo::len(r) == 1 || (eo::len(r) == 2 && eo::at(r, 0) == eo::at(r, 1)))) {
        i.Op = InstRune1;
      } else if (eo::len(r) == 2 && eo::at(r, 0) == 0 && eo::at(r, 1) == max_rune) {
        i.Op = InstRuneAny;
      } else if (eo::len(r) == 4 && eo::at(r, 0) == 0 && eo::at(r, 1) == '\n' - 1 && eo::at(r, 2) == '\n' + 1 &&
        eo::at(r, 3) == max_rune) {
        i.Op = InstRuneAnyNotNL;
      }

      return f;
    }

    auto compile(const ptr<Regexp>& re) -> frag {
      auto o = re->Op;
      if (o == OpNoMatch) {
        return fail();
      }
      if (o == OpEmptyMatch) {
        return nop();
      }
      if (o == OpLiteral) {
        if (eo::len(re->Rune) == 0) {
          return nop();
        }
        frag f;
        for (int64_t j = 0; j < eo::len(re->Rune); j++) {
          auto f1 = rune(eo::subslice(re->Rune, j, j + 1), re->Flags);
          if (j == 0) {
            f = f1;
          } else {
            f = cat(f, f1);
          }
        }
        return f;
      }
      if (o == OpCharClass) {
        return rune(re->Rune, re->Flags);
      }
      if (o == OpAnyCharNotNL) {
        return rune(anyRuneNotNL, Flags{0});
      }
      if (o == OpAnyChar) {
        return rune(anyRune, Flags{0});
      }
      if (o == OpBeginLine) {
        return empty(EmptyBeginLine);
      }
      if (o == OpEndLine) {
        return empty(EmptyEndLine);
      }
      if (o == OpBeginText) {
        return empty(EmptyBeginText);
      }
      if (o == OpEndText) {
        return empty(EmptyEndText);
      }
      if (o == OpWordBoundary) {
        return empty(EmptyWordBoundary);
      }
      if (o == OpNoWordBoundary) {
        return empty(EmptyNoWordBoundary);
      }
      if (o == OpCapture) {
        auto bra = cap(static_cast<uint32_t>(re->Cap << 1));
        auto sub = compile(eo::at(re->Sub, 0));
        auto ket = cap(static_cast<uint32_t>(re->Cap << 1 | 1));
        return cat(cat(bra, sub), ket);
      }
      if (o == OpStar) {
        return star(compile(eo::at(re->Sub, 0)), has(re->Flags, NonGreedy));
      }
      if (o == OpPlus) {
        return plus(compile(eo::at(re->Sub, 0)), has(re->Flags, NonGreedy));
      }
      if (o == OpQuest) {
        return quest(compile(eo::at(re->Sub, 0)), has(re->Flags, NonGreedy));
      }
      if (o == OpConcat) {
        if (eo::len(re->Sub) == 0) {
          return nop();
        }
        frag f;
        for (int64_t i = 0; i < eo::len(re->Sub); i++) {
          if (i == 0) {
            f = compile(eo::at(re->Sub, i));
          } else {
            auto f2 = compile(eo::at(re->Sub, i));
            f = cat(f, f2);
          }
        }
        return f;
      }
      if (o == OpAlternate) {
        frag f;
        for (auto& sub : re->Sub) {
          auto f2 = compile(sub);
          f = alt(f, f2);
        }
        return f;
      }
      eo::panic(std::string{"regexp: unhandled case in compile"});
    }
  };

  // prog.go

  const std::string instOpNames[] = {
    "InstAlt",
    "InstAltMatch",
    "InstCapture",
    "InstEmptyWidth",
    "InstMatch",
    "InstFail",
    "InstNop",
    "InstRune",
    "InstRune1",
    "InstRuneAny",
    "InstRuneAnyNotNL",
  };

  // skipNop follows any no-op or capturing instructions.
  auto skipNop(Prog& p, uint32_t pc) -> Inst* {
    auto* i = &eo::at(p.Inst, pc);
    while (i->Op == InstNop || i->Op == InstCapture) {
      i = &eo::at(p.Inst, i->Out);
    }
    return i;
  }

  // op returns i.Op but merges all the Rune special cases into InstRune
  auto instOp(const Inst& i) -> InstOp {
    auto op = i.Op;
    if (op == InstRune1 || op == InstRuneAny || op == InstRuneAnyNotNL) {
      op = InstRune;
    }
    return op;
  }

  constexpr int64_t noMatch = -1;

  auto u32(uint32_t i) -> std::string {
    return eo::strconv::FormatUint(i, 10);
  }

  void dumpInst(std::string& b, const Inst& i) {
    auto o = i.Op;
    if (o == InstAlt) {
      b += "alt -> " + u32(i.Out) + ", " + u32(i.Arg);
    } else if (o == InstAltMatch) {
      b += "altmatch -> " + u32(i.Out) + ", " + u32(i.Arg);
    } else if (o == InstCapture) {
      b += "cap " + u32(i.Arg) + " -> " + u32(i.Out);
    } else if (o == InstEmptyWidth) {
      b += "empty " + u32(i.Arg) + " -> " + u32(i.Out);
    } else if (o == InstMatch) {
      b += "match";
    } else if (o == InstFail) {
      b += "fail";
    } else if (o == InstNop) {
      b += "nop -> " + u32(i.Out);
    } else if (o == InstRune) {
      if (i.Rune == nullptr) {
        // shouldn't happen
        b += "rune <nil>";
      }
      b += "rune " + eo::strconv::QuoteToASCII(eo::string_from_runes(i.Rune));
      if (has(Flags(i.Arg), FoldCase)) {
        b += "/i";
      }
      b += " -> " + u32(i.Out);
    } else if (o == InstRune1) {
      b += "rune1 " + eo::strconv::QuoteToASCII(eo::string_from_runes(i.Rune)) + " -> " + u32(i.Out);
    } else if (o == InstRuneAny) {
      b += "any -> " + u32(i.Out);
    } else if (o == InstRuneAnyNotNL) {
      b += "anynotnl -> " + u32(i.Out);
    }
  }

  void dumpProg(std::string& b, Prog& p) {
    for (int64_t j = 0; j < eo::len(p.Inst); j++) {
      const auto& i = eo::at(p.Inst, j);
      auto pc = eo::strconv::Itoa(j);
      if (pc.size() < 3) {
        b += std::string_view{"   "}.substr(pc.size());
      }
      if (j == p.Start) {
        pc += "*";
      }
      b += pc + "\t";
      dumpInst(b, i);
      b += "\n";
    }
  }

} // namespace

auto ErrorCode::String(ErrorCode e) -> std::string {
  return std::string(e);
}

auto Error_::Error(ptr<Error_> e) -> std::string {
  return "error parsing regexp: " + ErrorCode::String(e->Code) + ": `" + e->Expr + "`";
}

auto Op::String(Op i) -> std::string {
  static constexpr std::string_view _Op_name_0 =
    "NoMatchEmptyMatchLiteralCharClassAnyCharNotNLAnyCharBeginLineEndLineBeginTextEndTextWordBoundaryNoWordBoundary"
    "CaptureStarPlusQuestRepeatConcatAlternate";
  static constexpr std::string_view _Op_name_1 = "opPseudo";
  static constexpr uint8_t _Op_index_0[] =
    {0, 7, 17, 24, 33, 45, 52, 61, 68, 77, 84, 96, 110, 117, 121, 125, 130, 136, 142, 151};
  auto v = i._eo_value;
  if (1 <= v && v <= 19) {
    v -= 1;
    return std::string{_Op_name_0.substr(_Op_index_0[v], _Op_index_0[v + 1] - _Op_index_0[v])};
  }
  if (v == 128) {
    return std::string{_Op_name_1};
  }
  return "Op(" + eo::strconv::FormatInt(v, 10) + ")";
}

// Equal reports whether x and y have identical structure.
auto Regexp::Equal(ptr<Regexp> x, ptr<Regexp> y) -> bool {
  if (x == nullptr || y == nullptr) {
    return x == y;
  }
  if (x->Op != y->Op) {
    return false;
  }
  auto o = x->Op;
  if (o == OpEndText) {
    // The parse flags remember whether this is \z or \Z.
    if ((x->Flags & WasDollar) != (y->Flags & WasDollar)) {
      return false;
    }
  } else if (o == OpLiteral || o == OpCharClass) {
    if ((x->Flags & FoldCase) != (y->Flags & FoldCase) || eo::len(x->Rune) != eo::len(y->Rune)) {
      return false;
    }
    return std::equal(x->Rune.begin(), x->Rune.end(), y->Rune.begin());
  } else if (o == OpAlternate || o == OpConcat) {
    if (eo::len(x->Sub) != eo::len(y->Sub)) {
      return false;
    }
    for (int64_t i = 0; i < eo::len(x->Sub); i++) {
      if (!Equal(eo::at(x->Sub, i), eo::at(y->Sub, i))) {
        return false;
      }
    }
    return true;
  } else if (o == OpStar || o == OpPlus || o == OpQuest) {
    if ((x->Flags & NonGreedy) != (y->Flags & NonGreedy) || !Equal(eo::at(x->Sub, 0), eo::at(y->Sub, 0))) {
      return false;
    }
  } else if (o == OpRepeat) {
    if ((x->Flags & NonGreedy) != (y->Flags & NonGreedy) || x->Min != y->Min || x->Max != y->Max ||
      !Equal(eo::at(x->Sub, 0), eo::at(y->Sub, 0))) {
      return false;
    }
  } else if (o == OpCapture) {
    if (x->Cap != y->Cap || x->Name != y->Name || !Equal(eo::at(x->Sub, 0), eo::at(y->Sub, 0))) {
      return false;
    }
  }
  return true;
}

auto Regexp::String(ptr<Regexp> re) -> std::string {
  auto b = std::string{};
  auto flags = flag_map{};
  auto [must, cant] = calcFlags(re, flags);
  must |= static_cast<printFlags>((cant & ~flagI) << negShift);
  if (must != 0) {
    must |= flagOff;
  }
  writeRegexp(b, re, must, flags);
  return b;
}

// MaxCap walks the regexp to find the maximum capture index.
auto Regexp::MaxCap(ptr<Regexp> re) -> int64_t {
  int64_t m = 0;
  if (re->Op == OpCapture) {
    m = re->Cap;
  }
  for (auto& sub : re->Sub) {
    if (auto n = MaxCap(sub); m < n) {
      m = n;
    }
  }
  return m;
}

// CapNames walks the regexp to find the names of capturing groups.
auto Regexp::CapNames(ptr<Regexp> re) -> slice<std::string> {
  auto names = eo::make_slice<std::string>(MaxCap(re) + 1);
  capNames(re, names);
  return names;
}

// Simplify returns a regexp equivalent to re but without counted repetitions and with various other
// simplifications, such as rewriting /(?:a+)+/ to /a+/.
auto Regexp::Simplify(ptr<Regexp> re) -> ptr<Regexp> {
  if (re == nullptr) {
    return nullptr;
  }
  auto o = re->Op;
  if (o == OpCapture || o == OpConcat || o == OpAlternate) {
    // Simplify children, building new Regexp if children change.
    auto nre = re;
    for (int64_t i = 0; i < eo::len(re->Sub); i++) {
      auto sub = eo::at(re->Sub, i);
      auto nsub = Simplify(sub);
      if (nre == re && nsub != sub) {
        // Start a copy.
        nre = New<Regexp>();
        *nre = *re;
        nre->Rune = nullptr;
        nre->Sub = eo::append_slice(local_storage<ptr<Regexp>>(0, 1), eo::subslice(re->Sub, 0, i));
      }
      if (nre != re) {
        nre->Sub = eo::append(nre->Sub, {nsub});
      }
    }
    return nre;
  }
  if (o == OpStar || o == OpPlus || o == OpQuest) {
    auto sub = Simplify(eo::at(re->Sub, 0));
    return simplify1(re->Op, re->Flags, sub, re);
  }
  if (o == OpRepeat) {
    // Special special case: x{0} matches the empty string and doesn't even need to consider x.
    if (re->Min == 0 && re->Max == 0) {
      return New<Regexp>(Regexp{.Op = OpEmptyMatch});
    }

    // The fun begins.
    auto sub = Simplify(eo::at(re->Sub, 0));

    // x{n,} means at least n matches of x.
    if (re->Max == -1) {
      // Special case: x{0,} is x*.
      if (re->Min == 0) {
        return simplify1(OpStar, re->Flags, sub, nullptr);
      }

      // Special case: x{1,} is x+.
      if (re->Min == 1) {
        return simplify1(OpPlus, re->Flags, sub, nullptr);
      }

      // General case: x{4,} is xxxx+.
      auto nre = New<Regexp>(Regexp{.Op = OpConcat});
      nre->Sub = local_storage<ptr<Regexp>>(0, 1);
      for (int64_t i = 0; i < re->Min - 1; i++) {
        nre->Sub = eo::append(nre->Sub, {sub});
      }
      nre->Sub = eo::append(nre->Sub, {simplify1(OpPlus, re->Flags, sub, nullptr)});
      return nre;
    }

    // Special case x{0} handled above.

    // Special case: x{1} is just x.
    if (re->Min == 1 && re->Max == 1) {
      return sub;
    }

    // General case: x{n,m} means n copies of x and m copies of x?. The machine will do less work if
    // we nest the final m copies, so that x{2,5} = xx(x(x(x)?)?)?

    // Build leading prefix: xx.
    ptr<Regexp> prefix;
    if (re->Min > 0) {
      prefix = New<Regexp>(Regexp{.Op = OpConcat});
      prefix->Sub = local_storage<ptr<Regexp>>(0, 1);
      for (int64_t i = 0; i < re->Min; i++) {
        prefix->Sub = eo::append(prefix->Sub, {sub});
      }
    }

    // Build and attach suffix: (x(x(x)?)?)?
    if (re->Max > re->Min) {
      auto suffix = simplify1(OpQuest, re->Flags, sub, nullptr);
      for (auto i = re->Min + 1; i < re->Max; i++) {
        auto nre2 = New<Regexp>(Regexp{.Op = OpConcat});
        nre2->Sub = eo::append(local_storage<ptr<Regexp>>(0, 1), {sub, suffix});
        suffix = simplify1(OpQuest, re->Flags, nre2, nullptr);
      }
      if (prefix == nullptr) {
        return suffix;
      }
      prefix->Sub = eo::append(prefix->Sub, {suffix});
    }
    if (prefix != nullptr) {
      return prefix;
    }

    // Some degenerate case like min > max or min < max < 0. Handle as impossible match.
    return New<Regexp>(Regexp{.Op = OpNoMatch});
  }

  return re;
}

auto Parse(std::string s, Flags flags) -> std::tuple<ptr<Regexp>, error> {
  try {
    return parse(s, flags);
  } catch (const limit_error& e) {
    // Go's parse recovers these two panics and returns them as errors with the whole expression.
    return {nullptr, make_error(e.code, s)};
  }
}

auto InstOp::String(InstOp i) -> std::string {
  if (static_cast<uint64_t>(i._eo_value) >= std::size(instOpNames)) {
    return "";
  }
  return instOpNames[i._eo_value];
}

auto Inst::MatchRune(ptr<Inst> i, int32_t r) -> bool {
  return MatchRunePos(i, r) != noMatch;
}

auto Inst::MatchRunePos(ptr<Inst> i, int32_t r) -> int64_t {
  return detail::match_rune_pos(*i, r);
}

auto Inst::MatchEmptyWidth(ptr<Inst> i, int32_t before, int32_t after) -> bool {
  auto op = EmptyOp(i->Arg);
  if (op == EmptyBeginLine) {
    return before == '\n' || before == -1;
  }
  if (op == EmptyEndLine) {
    return after == '\n' || after == -1;
  }
  if (op == EmptyBeginText) {
    return before == -1;
  }
  if (op == EmptyEndText) {
    return after == -1;
  }
  if (op == EmptyWordBoundary) {
    return IsWordChar(before) != IsWordChar(after);
  }
  if (op == EmptyNoWordBoundary) {
    return IsWordChar(before) == IsWordChar(after);
  }
  eo::panic(std::string{"unknown empty width arg"});
}

auto Inst::String(ptr<Inst> i) -> std::string {
  auto b = std::string{};
  dumpInst(b, *i);
  return b;
}

auto Prog::String(ptr<Prog> p) -> std::string {
  auto b = std::string{};
  dumpProg(b, *p);
  return b;
}

// Prefix returns a literal string that all matches for the regexp must start with. Complete is true
// if the prefix is the entire match.
auto Prog::Prefix(ptr<Prog> p) -> std::tuple<std::string, bool> {
  auto* i = skipNop(*p, static_cast<uint32_t>(p->Start));

  // Avoid allocation of buffer if prefix is empty.
  if (instOp(*i) != InstRune || eo::len(i->Rune) != 1) {
    return {"", i->Op == InstMatch};
  }

  // Have prefix; gather characters.
  auto buf = std::string{};
  while (instOp(*i) == InstRune && eo::len(i->Rune) == 1 && !has(Flags(i->Arg), FoldCase) &&
    eo::at(i->Rune, 0) != rune_error) {
    eo::detail::append_rune(buf, eo::at(i->Rune, 0));
    i = skipNop(*p, i->Out);
  }
  return {buf, i->Op == InstMatch};
}

// StartCond returns the leading empty-width conditions that must be true in any match. It returns
// ^EmptyOp(0) if no matches are possible.
auto Prog::StartCond(ptr<Prog> p) -> EmptyOp {
  EmptyOp flag{};
  auto pc = static_cast<uint32_t>(p->Start);
  auto* i = &eo::at(p->Inst, pc);
  for (;;) {
    if (i->Op == InstEmptyWidth) {
      flag = flag | EmptyOp(i->Arg);
    } else if (i->Op == InstFail) {
      return ~EmptyOp{0};
    } else if (i->Op == InstCapture || i->Op == InstNop) {
      // skip
    } else {
      break;
    }
    pc = i->Out;
    i = &eo::at(p->Inst, pc);
  }
  return flag;
}

auto Compile(ptr<Regexp> re) -> std::tuple<ptr<Prog>, error> {
  compiler c;
  c.init();
  auto f = c.compile(re);
  patch(f.out, *c.p, c.inst(InstMatch).i);
  c.p->Start = static_cast<int64_t>(f.i);
  return {c.p, nullptr};
}

namespace detail {

  // MatchRunePos checks whether the instruction matches (and consumes) r. If so, MatchRunePos returns
  // the index of the matching rune pair (or, when len(i.Rune) == 1, rune singleton). If not,
  // MatchRunePos returns -1.
  auto match_rune_pos(const Inst& i, int32_t r) -> int64_t {
    const auto* rune = i.Rune.data();
    auto n = i.Rune.size();

    switch (n) {
    case 0:
      return noMatch;

    case 1: {
      // Special case: single-rune slice is from literal string, not char class.
      auto r0 = rune[0];
      if (r == r0) {
        return 0;
      }
      if (has(Flags(i.Arg), FoldCase)) {
        for (auto r1 = simple_fold(r0); r1 != r0; r1 = simple_fold(r1)) {
          if (r == r1) {
            return 0;
          }
        }
      }
      return noMatch;
    }

    case 2:
      if (r >= rune[0] && r <= rune[1]) {
        return 0;
      }
      return noMatch;

    case 4:
    case 6:
    case 8:
      // Linear search for a few pairs. Should handle ASCII well.
      for (int64_t j = 0; j < n; j += 2) {
        if (r < rune[j]) {
          return noMatch;
        }
        if (r <= rune[j + 1]) {
          return j / 2;
        }
      }
      return noMatch;
    }

    // Otherwise binary search.
    int64_t lo = 0;
    auto hi = n / 2;
    while (lo < hi) {
      auto m = static_cast<int64_t>(static_cast<uint64_t>(lo + hi) >> 1);
      if (auto c = rune[2 * m]; c <= r) {
        if (r <= rune[2 * m + 1]) {
          return m;
        }
        lo = m + 1;
      } else {
        hi = m;
      }
    }
    return noMatch;
  }

} // namespace detail

} // namespace eo::syntax
