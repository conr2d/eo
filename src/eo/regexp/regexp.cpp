// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
// Go's regexp, ported from Go 1.26's regexp.go, exec.go, backtrack.go, and onepass.go. Copyright 2009
// The Go Authors; the Go source is under a BSD-style license.

#include <eo/regexp.h>

#include <eo/strconv.h>
#include <eo/unicode.h>
#include <eo/utf8.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace eo::regexp {

namespace {

  using ints = slice<int64_t>;
  using syntax::EmptyOp;
  using syntax::Inst;
  using syntax::InstOp;

  constexpr int32_t endOfText = -1;
  constexpr int32_t rune_error = 0xfffd;
  constexpr int32_t rune_self = 0x80;
  constexpr int32_t max_rune = 0x10ffff;

  // Go's utf8.DecodeRuneInString of s[pos:].
  inline auto decode_at(std::string_view s, int64_t pos) -> std::pair<int32_t, int64_t> {
    if (pos >= static_cast<int64_t>(s.size())) {
      return {rune_error, 0};
    }
    auto [r, n] = eo::detail::decode_rune(s, static_cast<std::size_t>(pos));
    return {static_cast<int32_t>(r), static_cast<int64_t>(n)};
  }

  // Go's utf8.DecodeLastRuneInString of s[:end].
  inline auto decode_last(std::string_view s, int64_t end) -> std::pair<int32_t, int64_t> {
    if (end == 0) {
      return {rune_error, 0};
    }
    auto start = end - 1;
    auto r = static_cast<uint8_t>(s[static_cast<std::size_t>(start)]);
    if (r < rune_self) {
      return {r, 1};
    }
    // guard against O(n^2) behavior when traversing backwards through strings with long sequences of
    // invalid UTF-8.
    auto lim = std::max<int64_t>(end - 4, 0);
    for (start--; start >= lim; start--) {
      if ((static_cast<uint8_t>(s[static_cast<std::size_t>(start)]) & 0xC0) != 0x80) {
        break;
      }
    }
    if (start < 0) {
      start = 0;
    }
    auto [d, size] = decode_at(s.substr(0, static_cast<std::size_t>(end)), start);
    if (start + size != end) {
      return {rune_error, 1};
    }
    return {d, size};
  }

  inline auto view(const slice<uint8_t>& b) -> std::string_view {
    return {reinterpret_cast<const char*>(b.data()), static_cast<std::size_t>(b.size())};
  }

  // append(dst, s...), for a []byte dst.
  inline auto append_bytes(slice<uint8_t> dst, std::string_view s) -> slice<uint8_t> {
    return eo::detail::append_n(std::move(dst), static_cast<int64_t>(s.size()), [&](uint8_t* out) {
      std::memcpy(out, s.data(), s.size());
    });
  }

  inline auto has(EmptyOp f, EmptyOp bit) -> bool {
    return (f & bit) != EmptyOp{0};
  }

  inline auto inst_rune0(const Inst& i) -> int32_t {
    return eo::at(i.Rune, 0);
  }

  // A lazyFlag is a lazily-evaluated syntax.EmptyOp, for checking zero-width flags like ^ $ \A \z \B
  // \b. It records the pair of relevant runes and does not determine the implied flags until
  // absolutely necessary (most of the time, that means never).
  using lazyFlag = uint64_t;

  inline auto newLazyFlag(int32_t r1, int32_t r2) -> lazyFlag {
    return static_cast<uint64_t>(static_cast<int64_t>(r1)) << 32 | static_cast<uint64_t>(static_cast<uint32_t>(r2));
  }

  // Go's lazyFlag.match.
  auto flagMatch(lazyFlag f, EmptyOp op) -> bool {
    if (op == EmptyOp{0}) {
      return true;
    }
    auto r1 = static_cast<int32_t>(f >> 32);
    if (has(op, syntax::EmptyBeginLine)) {
      if (r1 != '\n' && r1 >= 0) {
        return false;
      }
      op = op & ~syntax::EmptyBeginLine;
    }
    if (has(op, syntax::EmptyBeginText)) {
      if (r1 >= 0) {
        return false;
      }
      op = op & ~syntax::EmptyBeginText;
    }
    if (op == EmptyOp{0}) {
      return true;
    }
    auto r2 = static_cast<int32_t>(static_cast<uint32_t>(f));
    if (has(op, syntax::EmptyEndLine)) {
      if (r2 != '\n' && r2 >= 0) {
        return false;
      }
      op = op & ~syntax::EmptyEndLine;
    }
    if (has(op, syntax::EmptyEndText)) {
      if (r2 >= 0) {
        return false;
      }
      op = op & ~syntax::EmptyEndText;
    }
    if (op == EmptyOp{0}) {
      return true;
    }
    if (syntax::IsWordChar(r1) != syntax::IsWordChar(r2)) {
      op = op & ~syntax::EmptyWordBoundary;
    } else {
      op = op & ~syntax::EmptyNoWordBoundary;
    }
    return op == EmptyOp{0};
  }

  // input abstracts different representations of the input text. It provides one-character
  // lookahead.
  struct input {
    virtual ~input() = default;
    virtual auto step(int64_t pos) -> std::pair<int32_t, int64_t> = 0; // advance one rune
    virtual auto canCheckPrefix() -> bool = 0; // can we look ahead without losing info?
    virtual auto hasPrefix(const Regexp& re) -> bool = 0;
    virtual auto index(const Regexp& re, int64_t pos) -> int64_t = 0;
    virtual auto context(int64_t pos) -> lazyFlag = 0;
  };

  // inputString scans a string, and inputBytes a byte slice; Eo reads both through a view of their
  // bytes, so one type serves both.
  struct inputString final : input {
    std::string_view str;

    auto step(int64_t pos) -> std::pair<int32_t, int64_t> override {
      if (pos < static_cast<int64_t>(str.size())) {
        return decode_at(str, pos);
      }
      return {endOfText, 0};
    }

    auto canCheckPrefix() -> bool override {
      return true;
    }

    auto hasPrefix(const Regexp& re) -> bool override {
      return str.starts_with(re.prefix);
    }

    auto index(const Regexp& re, int64_t pos) -> int64_t override {
      auto i = str.substr(static_cast<std::size_t>(pos)).find(re.prefix);
      return i == std::string_view::npos ? -1 : static_cast<int64_t>(i);
    }

    auto context(int64_t pos) -> lazyFlag override {
      auto r1 = endOfText;
      auto r2 = endOfText;
      // 0 < pos && pos <= len(i.str)
      if (static_cast<uint64_t>(pos - 1) < static_cast<uint64_t>(str.size())) {
        r1 = decode_last(str, pos).first;
      }
      // 0 <= pos && pos < len(i.str)
      if (static_cast<uint64_t>(pos) < static_cast<uint64_t>(str.size())) {
        r2 = decode_at(str, pos).first;
      }
      return newLazyFlag(r1, r2);
    }
  };

  // inputReader scans a RuneReader.
  struct inputReader final : input {
    io::RuneReader r;
    bool atEOT = false;
    int64_t pos = 0;

    auto step(int64_t p) -> std::pair<int32_t, int64_t> override {
      if (!atEOT && p != pos) {
        return {endOfText, 0};
      }
      auto [c, w, err] = r.ReadRune();
      if (err != nullptr) {
        atEOT = true;
        return {endOfText, 0};
      }
      pos += w;
      return {c, w};
    }

    auto canCheckPrefix() -> bool override {
      return false;
    }

    auto hasPrefix(const Regexp&) -> bool override {
      return false;
    }

    auto index(const Regexp&, int64_t) -> int64_t override {
      return -1;
    }

    auto context(int64_t) -> lazyFlag override {
      return 0; // not used
    }
  };

  struct inputs {
    // cached inputs, to avoid allocation
    inputString string;
    inputReader reader;

    auto init(const io::RuneReader* r, std::string_view s) -> std::pair<input*, int64_t> {
      if (r != nullptr) {
        reader.r = *r;
        reader.atEOT = false;
        reader.pos = 0;
        return {&reader, 0};
      }
      string.str = s;
      return {&string, static_cast<int64_t>(s.size())};
    }

    void clear() {
      reader.r = nullptr;
      string.str = {};
    }
  };

  // A thread is the state of a single path through the machine: an instruction and a corresponding
  // capture array.
  struct thread {
    const Inst* inst = nullptr;
    std::vector<int64_t> cap;
  };

  // An entry is an entry on a queue. It holds both the instruction pc and the actual thread.
  struct entry {
    uint32_t pc = 0;
    thread* t = nullptr;
  };

  // A queue is a 'sparse array' holding pending threads of execution.
  struct queue {
    std::vector<uint32_t> sparse;
    std::vector<entry> dense;
  };

  // A machine holds all the state during an NFA simulation for p.
  struct machine {
    const Regexp* re = nullptr; // corresponding Regexp
    const syntax::Prog* p = nullptr; // compiled program
    queue q0, q1; // two queues for runq, nextq
    std::vector<thread*> pool; // pool of available threads
    std::vector<std::unique_ptr<thread>> threads; // every thread the machine owns
    bool matched = false; // whether a match was found
    std::vector<int64_t> matchcap; // capture information for the match

    inputs ins;

    void init(int64_t ncap) {
      for (auto* t : pool) {
        t->cap.resize(static_cast<std::size_t>(ncap));
      }
      matchcap.resize(static_cast<std::size_t>(ncap));
    }

    // alloc allocates a new thread with the given instruction. It uses the free pool if possible.
    auto alloc(const Inst* i) -> thread* {
      thread* t = nullptr;
      if (!pool.empty()) {
        t = pool.back();
        pool.pop_back();
      } else {
        threads.push_back(std::make_unique<thread>());
        t = threads.back().get();
        t->cap.reserve(matchcap.capacity());
        t->cap.resize(matchcap.size());
      }
      t->inst = i;
      return t;
    }

    auto match(input& i, int64_t pos) -> bool;
    void clear(queue& q);
    void step(queue& runq, queue& nextq, int64_t pos, int64_t nextPos, int32_t c, lazyFlag& nextCond);
    auto add(queue& q, uint32_t pc, int64_t pos, std::vector<int64_t>& cap, lazyFlag& cond, thread* t) -> thread*;
  };

  // A pool of machines, which stands for Go's sync.Pool.
  template<typename T>
  struct object_pool {
    std::mutex mu;
    std::vector<std::unique_ptr<T>> items;

    auto get() -> std::unique_ptr<T> {
      {
        auto lock = std::lock_guard{mu};
        if (!items.empty()) {
          auto m = std::move(items.back());
          items.pop_back();
          return m;
        }
      }
      return std::make_unique<T>();
    }

    void put(std::unique_ptr<T> m) {
      auto lock = std::lock_guard{mu};
      items.push_back(std::move(m));
    }
  };

  // Pools of *machine for use during (*Regexp).doExecute, split up by the size of the execution
  // queues. matchPool[i] machines have queue size matchSize[i]. The final matchPool is a catch-all for
  // very large queues.
  constexpr std::array<int64_t, 5> matchSize = {128, 512, 2048, 16384, 0};

  auto matchPool() -> std::array<object_pool<machine>, 5>& {
    static auto* pools = new std::array<object_pool<machine>, 5>{};
    return *pools;
  }

  // get returns a machine to use for matching re.
  auto get(const Regexp& re) -> std::unique_ptr<machine> {
    auto m = matchPool()[static_cast<std::size_t>(re.mpool)].get();
    m->re = &re;
    m->p = re.prog.get();
    if (static_cast<int64_t>(m->matchcap.capacity()) < re.matchcap) {
      m->matchcap = std::vector<int64_t>(static_cast<std::size_t>(re.matchcap));
      for (auto* t : m->pool) {
        t->cap = std::vector<int64_t>(static_cast<std::size_t>(re.matchcap));
      }
    }

    // Allocate queues if needed. Or reallocate, for "large" match pool.
    auto n = matchSize[static_cast<std::size_t>(re.mpool)];
    if (n == 0) { // large pool
      n = eo::len(re.prog->Inst);
    }
    if (static_cast<int64_t>(m->q0.sparse.size()) < n) {
      for (auto* q : {&m->q0, &m->q1}) {
        q->sparse = std::vector<uint32_t>(static_cast<std::size_t>(n));
        q->dense = std::vector<entry>{};
        q->dense.reserve(static_cast<std::size_t>(n));
      }
    }
    return m;
  }

  // put returns a machine to the correct machine pool.
  void put(const Regexp& re, std::unique_ptr<machine> m) {
    m->re = nullptr;
    m->p = nullptr;
    m->ins.clear();
    matchPool()[static_cast<std::size_t>(re.mpool)].put(std::move(m));
  }

  // match runs the machine over the input starting at pos. It reports whether a match was found. If
  // so, m.matchcap holds the submatch information.
  auto machine::match(input& i, int64_t pos) -> bool {
    auto startCond = re->cond;
    if (startCond == ~EmptyOp{0}) { // impossible
      return false;
    }
    matched = false;
    for (auto& c : matchcap) {
      c = -1;
    }
    auto* runq = &q0;
    auto* nextq = &q1;
    auto r = endOfText;
    auto r1 = endOfText;
    int64_t width = 0, width1 = 0;
    std::tie(r, width) = i.step(pos);
    if (r != endOfText) {
      std::tie(r1, width1) = i.step(pos + width);
    }
    lazyFlag flag = 0;
    if (pos == 0) {
      flag = newLazyFlag(-1, r);
    } else {
      flag = i.context(pos);
    }
    for (;;) {
      if (runq->dense.empty()) {
        if (has(startCond, syntax::EmptyBeginText) && pos != 0) {
          // Anchored match, past beginning of text.
          break;
        }
        if (matched) {
          // Have match; finished exploring alternatives.
          break;
        }
        if (!re->prefix.empty() && r1 != re->prefixRune && i.canCheckPrefix()) {
          // Match requires literal prefix; fast search for it.
          auto advance = i.index(*re, pos);
          if (advance < 0) {
            break;
          }
          pos += advance;
          std::tie(r, width) = i.step(pos);
          std::tie(r1, width1) = i.step(pos + width);
        }
      }
      if (!matched) {
        if (!matchcap.empty()) {
          matchcap[0] = pos;
        }
        add(*runq, static_cast<uint32_t>(p->Start), pos, matchcap, flag, nullptr);
      }
      flag = newLazyFlag(r, r1);
      step(*runq, *nextq, pos, pos + width, r, flag);
      if (width == 0) {
        break;
      }
      if (matchcap.empty() && matched) {
        // Found a match and not paying attention to where it is, so any match will do.
        break;
      }
      pos += width;
      r = r1;
      width = width1;
      if (r != endOfText) {
        std::tie(r1, width1) = i.step(pos + width);
      }
      std::swap(runq, nextq);
    }
    clear(*nextq);
    return matched;
  }

  // clear frees all threads on the thread queue.
  void machine::clear(queue& q) {
    for (auto& d : q.dense) {
      if (d.t != nullptr) {
        pool.push_back(d.t);
      }
    }
    q.dense.clear();
  }

  // step executes one step of the machine, running each of the threads on runq and appending new
  // threads to nextq.
  void machine::step(queue& runq, queue& nextq, int64_t pos, int64_t nextPos, int32_t c, lazyFlag& nextCond) {
    auto longest = re->longest;
    for (std::size_t j = 0; j < runq.dense.size(); j++) {
      auto* d = &runq.dense[j];
      auto* t = d->t;
      if (t == nullptr) {
        continue;
      }
      if (longest && matched && !t->cap.empty() && matchcap[0] < t->cap[0]) {
        pool.push_back(t);
        continue;
      }
      const auto* i = t->inst;
      auto add = false;
      auto op = i->Op;
      if (op == syntax::InstMatch) {
        if (!t->cap.empty() && (!longest || !matched || matchcap[1] < pos)) {
          t->cap[1] = pos;
          std::copy_n(t->cap.begin(), std::min(matchcap.size(), t->cap.size()), matchcap.begin());
        }
        if (!longest) {
          // First-match mode: cut off all lower-priority threads.
          for (auto k = j + 1; k < runq.dense.size(); k++) {
            if (runq.dense[k].t != nullptr) {
              pool.push_back(runq.dense[k].t);
            }
          }
          runq.dense.clear();
        }
        matched = true;
      } else if (op == syntax::InstRune) {
        add = syntax::detail::match_rune_pos(*i, c) != -1;
      } else if (op == syntax::InstRune1) {
        add = c == inst_rune0(*i);
      } else if (op == syntax::InstRuneAny) {
        add = true;
      } else if (op == syntax::InstRuneAnyNotNL) {
        add = c != '\n';
      } else {
        eo::panic(std::string{"bad inst"});
      }
      if (add) {
        t = this->add(nextq, i->Out, nextPos, t->cap, nextCond, t);
      }
      if (t != nullptr) {
        pool.push_back(t);
      }
    }
    runq.dense.clear();
  }

  // add adds an entry to q for pc, unless the q already has such an entry. It also recursively adds an
  // entry for all instructions reachable from pc by following empty-width conditions satisfied by
  // cond. pos gives the current position in the input.
  auto machine::add(
    queue& q, uint32_t pc, int64_t pos, std::vector<int64_t>& cap, lazyFlag& cond, thread* t) -> thread* {
Again:
    if (pc == 0) {
      return t;
    }
    if (auto j = q.sparse[pc]; j < q.dense.size() && q.dense[j].pc == pc) {
      return t;
    }

    auto j = q.dense.size();
    q.dense.push_back(entry{pc, nullptr});
    q.sparse[pc] = static_cast<uint32_t>(j);

    const auto* i = &p->Inst.data()[pc];
    auto op = i->Op;
    if (op == syntax::InstFail) {
      // nothing
    } else if (op == syntax::InstAlt || op == syntax::InstAltMatch) {
      t = add(q, i->Out, pos, cap, cond, t);
      pc = i->Arg;
      goto Again;
    } else if (op == syntax::InstEmptyWidth) {
      if (flagMatch(cond, EmptyOp(i->Arg))) {
        pc = i->Out;
        goto Again;
      }
    } else if (op == syntax::InstNop) {
      pc = i->Out;
      goto Again;
    } else if (op == syntax::InstCapture) {
      if (static_cast<std::size_t>(i->Arg) < cap.size()) {
        auto opos = cap[i->Arg];
        cap[i->Arg] = pos;
        add(q, i->Out, pos, cap, cond, nullptr);
        cap[i->Arg] = opos;
      } else {
        pc = i->Out;
        goto Again;
      }
    } else if (op == syntax::InstMatch || op == syntax::InstRune || op == syntax::InstRune1 ||
      op == syntax::InstRuneAny || op == syntax::InstRuneAnyNotNL) {
      if (t == nullptr) {
        t = alloc(i);
      } else {
        t->inst = i;
      }
      if (!cap.empty() && t->cap.data() != cap.data()) {
        std::copy_n(cap.begin(), std::min(cap.size(), t->cap.size()), t->cap.begin());
      }
      q.dense[j].t = t;
      t = nullptr;
    } else {
      eo::panic(std::string{"unhandled"});
    }
    return t;
  }

  // backtrack.go

  // A job is an entry on the backtracker's job stack. It holds the instruction pc and the position in
  // the input.
  struct job {
    uint32_t pc;
    bool arg;
    int64_t pos;
  };

  constexpr int64_t visitedBits = 32;
  constexpr int64_t maxBacktrackProg = 500; // len(prog.Inst) <= max
  constexpr int64_t maxBacktrackVector = 256 * 1024; // bit vector size <= max (bits)

  // bitState holds state for the backtracker.
  struct bitState {
    int64_t end = 0;
    std::vector<int64_t> cap;
    std::vector<int64_t> matchcap;
    std::vector<job> jobs;
    std::vector<uint32_t> visited;

    inputs ins;

    // reset resets the state of the backtracker. end is the end position in the input. ncap is the
    // number of captures.
    void reset(const syntax::Prog& prog, int64_t e, int64_t ncap) {
      end = e;

      if (jobs.capacity() == 0) {
        jobs.reserve(256);
      }
      jobs.clear();

      auto visitedSize = (eo::len(prog.Inst) * (end + 1) + visitedBits - 1) / visitedBits;
      if (static_cast<int64_t>(visited.capacity()) < visitedSize) {
        visited = std::vector<uint32_t>(static_cast<std::size_t>(visitedSize));
        visited.reserve(static_cast<std::size_t>(maxBacktrackVector / visitedBits));
      } else {
        visited.assign(static_cast<std::size_t>(visitedSize), 0); // set to 0
      }

      cap.assign(static_cast<std::size_t>(ncap), -1);
      matchcap.assign(static_cast<std::size_t>(ncap), -1);
    }

    // shouldVisit reports whether the combination of (pc, pos) has not been visited yet.
    auto shouldVisit(uint32_t pc, int64_t pos) -> bool {
      auto n = static_cast<uint64_t>(static_cast<int64_t>(pc) * (end + 1) + pos);
      if ((visited[n / visitedBits] & (uint32_t{1} << (n & (visitedBits - 1)))) != 0) {
        return false;
      }
      visited[n / visitedBits] |= uint32_t{1} << (n & (visitedBits - 1));
      return true;
    }

    // push pushes (pc, pos, arg) onto the job stack if it should be visited.
    void push(const Regexp& re, uint32_t pc, int64_t pos, bool arg) {
      // Only check shouldVisit when arg is false. When arg is true, we are continuing a previous visit.
      if (re.prog->Inst.data()[pc].Op != syntax::InstFail && (arg || shouldVisit(pc, pos))) {
        jobs.push_back(job{pc, arg, pos});
      }
    }
  };

  auto bitStatePool() -> object_pool<bitState>& {
    static auto* pool = new object_pool<bitState>{};
    return *pool;
  }

  void freeBitState(std::unique_ptr<bitState> b) {
    b->ins.clear();
    bitStatePool().put(std::move(b));
  }

  // shouldBacktrack reports whether the program is too long for the backtracker to run.
  auto shouldBacktrack(const syntax::Prog& prog) -> bool {
    return eo::len(prog.Inst) <= maxBacktrackProg;
  }

  // maxBitStateLen returns the maximum length of a string to search with the backtracker using prog.
  auto maxBitStateLen(const syntax::Prog& prog) -> int64_t {
    if (!shouldBacktrack(prog)) {
      return 0;
    }
    return maxBacktrackVector / eo::len(prog.Inst);
  }

  // tryBacktrack runs a backtracking search starting at pos.
  auto tryBacktrack(const Regexp& re, bitState& b, input& i, uint32_t pc0, int64_t pos0) -> bool {
    auto longest = re.longest;
    const auto* insts = re.prog->Inst.data();

    b.push(re, pc0, pos0, false);
    while (!b.jobs.empty()) {
      auto l = b.jobs.size() - 1;
      // Pop job off the stack.
      auto pc = b.jobs[l].pc;
      auto pos = b.jobs[l].pos;
      auto arg = b.jobs[l].arg;
      b.jobs.pop_back();

      // Optimization: rather than push and pop, code that is going to Push and continue the loop
      // simply updates ip, p, and arg and jumps to CheckAndLoop. We have to do the ShouldVisit check
      // that Push would have, but we avoid the stack manipulation.
      goto Skip;
CheckAndLoop:
      if (!b.shouldVisit(pc, pos)) {
        continue;
      }
Skip: {
  const auto& inst = insts[pc];
  auto op = inst.Op;

  if (op == syntax::InstFail) {
    eo::panic(std::string{"unexpected InstFail"});
  } else if (op == syntax::InstAlt) {
    // Cannot just push inst.Out and inst.Arg: if during the processing of inst.Out, we encounter
    // inst.Arg via another path, we want to process it then. Pushing it here will inhibit that.
    // Instead, re-push inst with arg==true as a reminder to push inst.Arg out later.
    if (arg) {
      // Finished inst.Out; try inst.Arg.
      arg = false;
      pc = inst.Arg;
      goto CheckAndLoop;
    } else {
      b.push(re, pc, pos, true);
      pc = inst.Out;
      goto CheckAndLoop;
    }
  } else if (op == syntax::InstAltMatch) {
    // One opcode consumes runes; the other leads to match.
    auto outOp = insts[inst.Out].Op;
    if (outOp == syntax::InstRune || outOp == syntax::InstRune1 || outOp == syntax::InstRuneAny ||
      outOp == syntax::InstRuneAnyNotNL) {
      // inst.Arg is the match.
      b.push(re, inst.Arg, pos, false);
      pc = inst.Arg;
      pos = b.end;
      goto CheckAndLoop;
    }
    // inst.Out is the match - non-greedy
    b.push(re, inst.Out, b.end, false);
    pc = inst.Out;
    goto CheckAndLoop;
  } else if (op == syntax::InstRune) {
    auto [r, width] = i.step(pos);
    if (syntax::detail::match_rune_pos(inst, r) == -1) {
      continue;
    }
    pos += width;
    pc = inst.Out;
    goto CheckAndLoop;
  } else if (op == syntax::InstRune1) {
    auto [r, width] = i.step(pos);
    if (r != inst_rune0(inst)) {
      continue;
    }
    pos += width;
    pc = inst.Out;
    goto CheckAndLoop;
  } else if (op == syntax::InstRuneAnyNotNL) {
    auto [r, width] = i.step(pos);
    if (r == '\n' || r == endOfText) {
      continue;
    }
    pos += width;
    pc = inst.Out;
    goto CheckAndLoop;
  } else if (op == syntax::InstRuneAny) {
    auto [r, width] = i.step(pos);
    if (r == endOfText) {
      continue;
    }
    pos += width;
    pc = inst.Out;
    goto CheckAndLoop;
  } else if (op == syntax::InstCapture) {
    if (arg) {
      // Finished inst.Out; restore the old value.
      b.cap[inst.Arg] = pos;
      continue;
    } else {
      if (inst.Arg < static_cast<uint32_t>(b.cap.size())) {
        // Capture pos to register, but save old value.
        b.push(re, pc, b.cap[inst.Arg], true); // come back when we're done.
        b.cap[inst.Arg] = pos;
      }
      pc = inst.Out;
      goto CheckAndLoop;
    }
  } else if (op == syntax::InstEmptyWidth) {
    auto flag = i.context(pos);
    if (!flagMatch(flag, EmptyOp(inst.Arg))) {
      continue;
    }
    pc = inst.Out;
    goto CheckAndLoop;
  } else if (op == syntax::InstNop) {
    pc = inst.Out;
    goto CheckAndLoop;
  } else if (op == syntax::InstMatch) {
    // We found a match. If the caller doesn't care where the match is, no point going further.
    if (b.cap.empty()) {
      return true;
    }

    // Record best match so far. Only need to check end point, because this entire call is only
    // considering one start position.
    if (b.cap.size() > 1) {
      b.cap[1] = pos;
    }
    if (auto old = b.matchcap[1]; old == -1 || (longest && pos > 0 && pos > old)) {
      std::copy_n(b.cap.begin(), std::min(b.cap.size(), b.matchcap.size()), b.matchcap.begin());
    }

    // If going for first match, we're done.
    if (!longest) {
      return true;
    }

    // If we used the entire text, no longer match is possible.
    if (pos == b.end) {
      return true;
    }

    // Otherwise, continue on in hope of a longer match.
    continue;
  } else {
    eo::panic(std::string{"bad inst"});
  }
}
    }

    return longest && b.matchcap.size() > 1 && b.matchcap[1] >= 0;
  }

  auto append_ints(ints dstCap, const std::vector<int64_t>& v) -> ints {
    return eo::detail::append_n(std::move(dstCap), static_cast<int64_t>(v.size()), [&](int64_t* out) {
      std::copy(v.begin(), v.end(), out);
    });
  }

  // backtrack runs a backtracking search of prog on the input starting at pos.
  auto backtrack(const Regexp& re, std::string_view is, int64_t pos, int64_t ncap, ints dstCap) -> ints {
    auto startCond = re.cond;
    if (startCond == ~EmptyOp{0}) { // impossible
      return nullptr;
    }
    if (has(startCond, syntax::EmptyBeginText) && pos != 0) {
      // Anchored match, past beginning of text.
      return nullptr;
    }

    auto b = bitStatePool().get();
    auto [i, end] = b->ins.init(nullptr, is);
    b->reset(*re.prog, end, ncap);

    // Anchored search must start at the beginning of the input
    if (has(startCond, syntax::EmptyBeginText)) {
      if (!b->cap.empty()) {
        b->cap[0] = pos;
      }
      if (!tryBacktrack(re, *b, *i, static_cast<uint32_t>(re.prog->Start), pos)) {
        freeBitState(std::move(b));
        return nullptr;
      }
    } else {
      // Unanchored search, starting from each possible text position. Notice that we have to try the
      // empty string at the end of the text, so the loop condition is pos <= end, not pos < end.
      int64_t width = -1;
      auto found = false;
      for (; pos <= end && width != 0; pos += width) {
        if (!re.prefix.empty()) {
          // Match requires literal prefix; fast search for it.
          auto advance = i->index(re, pos);
          if (advance < 0) {
            freeBitState(std::move(b));
            return nullptr;
          }
          pos += advance;
        }

        if (!b->cap.empty()) {
          b->cap[0] = pos;
        }
        if (tryBacktrack(re, *b, *i, static_cast<uint32_t>(re.prog->Start), pos)) {
          // Match must be leftmost; done.
          found = true;
          break;
        }
        width = i->step(pos).second;
      }
      if (!found) {
        freeBitState(std::move(b));
        return nullptr;
      }
    }

    // Match:
    dstCap = append_ints(std::move(dstCap), b->matchcap);
    freeBitState(std::move(b));
    return dstCap;
  }

  // onepass.go

  using onePassInst = detail::onePassInst;
  using onePassProg = detail::onePassProg;

  inline auto iop(const Inst& i) -> InstOp {
    auto op = i.Op;
    if (op == syntax::InstRune1 || op == syntax::InstRuneAny || op == syntax::InstRuneAnyNotNL) {
      op = syntax::InstRune;
    }
    return op;
  }

  inline auto isAlt(InstOp op) -> bool {
    return op == syntax::InstAlt || op == syntax::InstAltMatch;
  }

  // onePassPrefix returns a literal string that all matches for the regexp must start with. Complete
  // is true if the prefix is the entire match. Pc is the index of the last rune instruction in the
  // string. The onePassPrefix skips over the mandatory EmptyBeginText.
  auto onePassPrefix(const syntax::Prog& p) -> std::tuple<std::string, bool, uint32_t> {
    const auto* insts = p.Inst.data();
    const auto* i = &insts[p.Start];
    if (i->Op != syntax::InstEmptyWidth || !has(EmptyOp(i->Arg), syntax::EmptyBeginText)) {
      return {"", i->Op == syntax::InstMatch, static_cast<uint32_t>(p.Start)};
    }
    auto pc = i->Out;
    i = &insts[pc];
    while (i->Op == syntax::InstNop) {
      pc = i->Out;
      i = &insts[pc];
    }
    // Avoid allocation of buffer if prefix is empty.
    if (iop(*i) != syntax::InstRune || eo::len(i->Rune) != 1) {
      return {"", i->Op == syntax::InstMatch, static_cast<uint32_t>(p.Start)};
    }

    // Have prefix; gather characters.
    auto buf = std::string{};
    while (iop(*i) == syntax::InstRune && eo::len(i->Rune) == 1 &&
      (syntax::Flags(i->Arg) & syntax::FoldCase) == syntax::Flags{0} && inst_rune0(*i) != rune_error) {
      eo::detail::append_rune(buf, inst_rune0(*i));
      pc = i->Out;
      i = &insts[i->Out];
    }
    auto complete = false;
    if (i->Op == syntax::InstEmptyWidth && has(EmptyOp(i->Arg), syntax::EmptyEndText) &&
      insts[i->Out].Op == syntax::InstMatch) {
      complete = true;
    }
    return {buf, complete, pc};
  }

  // onePassNext selects the next actionable state of the prog, based on the input character.
  inline auto onePassNext(const onePassInst& i, int32_t r) -> uint32_t {
    auto next = syntax::detail::match_rune_pos(i.Inst, r);
    if (next >= 0) {
      return eo::at(i.Next, next);
    }
    if (i.Inst.Op == syntax::InstAltMatch) {
      return i.Inst.Out;
    }
    return 0;
  }

  // Sparse Array implementation is used as a queueOnePass.
  struct queueOnePass {
    std::vector<uint32_t> sparse;
    std::vector<uint32_t> dense;
    uint32_t size = 0, nextIndex = 0;

    explicit queueOnePass(std::size_t n): sparse(n), dense(n) {}

    auto empty() const -> bool {
      return nextIndex >= size;
    }

    auto next() -> uint32_t {
      auto n = dense[nextIndex];
      nextIndex++;
      return n;
    }

    void clear() {
      size = 0;
      nextIndex = 0;
    }

    auto contains(uint32_t u) const -> bool {
      if (u >= sparse.size()) {
        return false;
      }
      return sparse[u] < size && dense[sparse[u]] == u;
    }

    void insert(uint32_t u) {
      if (!contains(u)) {
        insertNew(u);
      }
    }

    void insertNew(uint32_t u) {
      if (u >= sparse.size()) {
        return;
      }
      sparse[u] = size;
      dense[size] = u;
      size++;
    }
  };

  // mergeRuneSets merges two non-intersecting runesets, and returns the merged result, and a NextIp
  // array. If the input sets intersect, an empty runeset and a NextIp array with the single element
  // mergeFailed is returned.
  constexpr uint32_t mergeFailed = 0xffffffff;

  const auto noRune = slice<int32_t>::of({});
  const auto noNext = slice<uint32_t>::of({mergeFailed});

  auto mergeRuneSets(const slice<int32_t>& leftRunes,
    const slice<int32_t>& rightRunes,
    uint32_t leftPC,
    uint32_t rightPC) -> std::pair<slice<int32_t>, slice<uint32_t>> {
    auto leftLen = eo::len(leftRunes);
    auto rightLen = eo::len(rightRunes);
    if ((leftLen & 0x1) != 0 || (rightLen & 0x1) != 0) {
      eo::panic(std::string{"mergeRuneSets odd length []rune"});
    }
    int64_t lx = 0, rx = 0;
    auto merged = eo::make_slice<int32_t>(0);
    auto next = eo::make_slice<uint32_t>(0);
    auto ok = true;

    int64_t ix = -1;
    auto extend = [&](int64_t& newLow, const slice<int32_t>& newArray, uint32_t pc) -> bool {
      if (ix > 0 && eo::at(newArray, newLow) <= eo::at(merged, ix)) {
        return false;
      }
      merged = eo::append(merged, {eo::at(newArray, newLow), eo::at(newArray, newLow + 1)});
      newLow += 2;
      ix += 2;
      next = eo::append(next, {pc});
      return true;
    };

    while (lx < leftLen || rx < rightLen) {
      if (rx >= rightLen) {
        ok = extend(lx, leftRunes, leftPC);
      } else if (lx >= leftLen) {
        ok = extend(rx, rightRunes, rightPC);
      } else if (eo::at(rightRunes, rx) < eo::at(leftRunes, lx)) {
        ok = extend(rx, rightRunes, rightPC);
      } else {
        ok = extend(lx, leftRunes, leftPC);
      }
      if (!ok) {
        return {noRune, noNext};
      }
    }
    return {merged, next};
  }

  // cleanupOnePass drops working memory, and restores certain shortcut instructions.
  void cleanupOnePass(onePassProg& prog, const syntax::Prog& original) {
    for (int64_t ix = 0; ix < eo::len(original.Inst); ix++) {
      const auto& instOriginal = eo::at(original.Inst, ix);
      auto op = instOriginal.Op;
      if (op == syntax::InstAlt || op == syntax::InstAltMatch || op == syntax::InstRune) {
      } else if (op == syntax::InstCapture || op == syntax::InstEmptyWidth || op == syntax::InstNop ||
        op == syntax::InstMatch || op == syntax::InstFail) {
        eo::at(prog.Inst, ix).Next = nullptr;
      } else if (op == syntax::InstRune1 || op == syntax::InstRuneAny || op == syntax::InstRuneAnyNotNL) {
        eo::at(prog.Inst, ix).Next = nullptr;
        eo::at(prog.Inst, ix) = onePassInst{.Inst = instOriginal};
      }
    }
  }

  // onePassCopy creates a copy of the original Prog, as we'll be modifying it.
  auto onePassCopy(const syntax::Prog& prog) -> ptr<onePassProg> {
    auto p = New<onePassProg>(onePassProg{
      .Inst = eo::make_slice<onePassInst>(eo::len(prog.Inst)),
      .Start = prog.Start,
      .NumCap = prog.NumCap,
    });
    for (int64_t i = 0; i < eo::len(prog.Inst); i++) {
      eo::at(p->Inst, i) = onePassInst{.Inst = eo::at(prog.Inst, i)};
    }

    // rewrites one or more common Prog constructs that enable some otherwise non-onepass Progs to be
    // onepass. A:BD (for example) means an InstAlt at ip A, that points to ips B & C.
    // A:BC + B:DA => A:BC + B:CD
    // A:BC + B:DC => A:DC + B:DC
    for (int64_t pc = 0; pc < eo::len(p->Inst); pc++) {
      if (!isAlt(eo::at(p->Inst, pc).Inst.Op)) {
        continue;
      }
      // A:Bx + B:Ay
      auto* p_A_Other = &eo::at(p->Inst, pc).Inst.Out;
      auto* p_A_Alt = &eo::at(p->Inst, pc).Inst.Arg;
      // make sure a target is another Alt
      auto instAlt = eo::at(p->Inst, *p_A_Alt);
      if (!isAlt(instAlt.Inst.Op)) {
        std::swap(p_A_Alt, p_A_Other);
        instAlt = eo::at(p->Inst, *p_A_Alt);
        if (!isAlt(instAlt.Inst.Op)) {
          continue;
        }
      }
      auto instOther = eo::at(p->Inst, *p_A_Other);
      // Analyzing both legs pointing to Alts is for another day
      if (isAlt(instOther.Inst.Op)) {
        // too complicated
        continue;
      }
      // simple empty transition loop
      // A:BC + B:DA => A:BC + B:DC
      auto* p_B_Alt = &eo::at(p->Inst, *p_A_Alt).Inst.Out;
      auto* p_B_Other = &eo::at(p->Inst, *p_A_Alt).Inst.Arg;
      auto patch = false;
      if (instAlt.Inst.Out == static_cast<uint32_t>(pc)) {
        patch = true;
      } else if (instAlt.Inst.Arg == static_cast<uint32_t>(pc)) {
        patch = true;
        std::swap(p_B_Alt, p_B_Other);
      }
      if (patch) {
        *p_B_Alt = *p_A_Other;
      }

      // empty transition to common target
      // A:BC + B:DC => A:DC + B:DC
      if (*p_A_Other == *p_B_Alt) {
        *p_A_Alt = *p_B_Other;
      }
    }
    return p;
  }

  const auto anyRuneNotNL = slice<int32_t>::of({0, '\n' - 1, '\n' + 1, max_rune});
  const auto anyRune = slice<int32_t>::of({0, max_rune});

  // The state of makeOnePass, whose check is a recursive closure in Go.
  struct onePassChecker {
    onePassProg& p;
    queueOnePass& instQueue;
    queueOnePass& visitQueue;
    std::vector<slice<int32_t>>& onePassRunes;

    auto fill_next(onePassInst& inst, int64_t pc) {
      inst.Next = eo::make_slice<uint32_t>(eo::len(onePassRunes[static_cast<std::size_t>(pc)]) / 2 + 1);
      for (auto& n : inst.Next) {
        n = inst.Inst.Out;
      }
    }

    auto fold_runes(int32_t r0) -> slice<int32_t> {
      auto runes = eo::make_slice<int32_t>(0);
      runes = eo::append(runes, {r0, r0});
      for (auto r1 = eo::unicode::SimpleFold(r0); r1 != r0; r1 = eo::unicode::SimpleFold(r1)) {
        runes = eo::append(runes, {r1, r1});
      }
      std::sort(runes.begin(), runes.end());
      return runes;
    }

    // check that paths from Alt instructions are unambiguous, and rebuild the new program as a onepass
    // program
    auto check(uint32_t pc, std::vector<bool>& m) -> bool {
      auto ok = true;
      auto& inst = eo::at(p.Inst, pc);
      if (visitQueue.contains(pc)) {
        return ok;
      }
      visitQueue.insert(pc);
      auto op = inst.Inst.Op;
      auto& runesPC = onePassRunes[pc];
      if (op == syntax::InstAlt || op == syntax::InstAltMatch) {
        ok = check(inst.Inst.Out, m) && check(inst.Inst.Arg, m);
        // check no-input paths to InstMatch
        bool matchOut = m[inst.Inst.Out];
        bool matchArg = m[inst.Inst.Arg];
        if (matchOut && matchArg) {
          ok = false;
          return ok;
        }
        // Match on empty goes in inst.Out
        if (matchArg) {
          std::swap(inst.Inst.Out, inst.Inst.Arg);
          std::swap(matchOut, matchArg);
        }
        if (matchOut) {
          m[pc] = true;
          inst.Inst.Op = syntax::InstAltMatch;
        }

        // build a dispatch operator from the two legs of the alt.
        std::tie(runesPC, inst.Next) =
          mergeRuneSets(onePassRunes[inst.Inst.Out], onePassRunes[inst.Inst.Arg], inst.Inst.Out, inst.Inst.Arg);
        if (eo::len(inst.Next) > 0 && eo::at(inst.Next, 0) == mergeFailed) {
          ok = false;
          return ok;
        }
      } else if (op == syntax::InstCapture || op == syntax::InstNop) {
        ok = check(inst.Inst.Out, m);
        m[pc] = m[inst.Inst.Out];
        // pass matching runes back through these no-ops.
        runesPC = eo::append_slice(slice<int32_t>::of({}), onePassRunes[inst.Inst.Out]);
        fill_next(inst, pc);
      } else if (op == syntax::InstEmptyWidth) {
        ok = check(inst.Inst.Out, m);
        m[pc] = m[inst.Inst.Out];
        runesPC = eo::append_slice(slice<int32_t>::of({}), onePassRunes[inst.Inst.Out]);
        fill_next(inst, pc);
      } else if (op == syntax::InstMatch || op == syntax::InstFail) {
        m[pc] = op == syntax::InstMatch;
      } else if (op == syntax::InstRune) {
        m[pc] = false;
        if (eo::len(inst.Next) > 0) {
          return ok;
        }
        instQueue.insert(inst.Inst.Out);
        if (eo::len(inst.Inst.Rune) == 0) {
          runesPC = slice<int32_t>::of({});
          inst.Next = slice<uint32_t>::of({inst.Inst.Out});
          return ok;
        }
        auto runes = eo::make_slice<int32_t>(0);
        if (eo::len(inst.Inst.Rune) == 1 && (syntax::Flags(inst.Inst.Arg) & syntax::FoldCase) != syntax::Flags{0}) {
          runes = fold_runes(eo::at(inst.Inst.Rune, 0));
        } else {
          runes = eo::append_slice(runes, inst.Inst.Rune);
        }
        runesPC = runes;
        fill_next(inst, pc);
        inst.Inst.Op = syntax::InstRune;
      } else if (op == syntax::InstRune1) {
        m[pc] = false;
        if (eo::len(inst.Next) > 0) {
          return ok;
        }
        instQueue.insert(inst.Inst.Out);
        auto runes = slice<int32_t>::of({});
        // expand case-folded runes
        if ((syntax::Flags(inst.Inst.Arg) & syntax::FoldCase) != syntax::Flags{0}) {
          runes = fold_runes(eo::at(inst.Inst.Rune, 0));
        } else {
          runes = eo::append(runes, {eo::at(inst.Inst.Rune, 0), eo::at(inst.Inst.Rune, 0)});
        }
        runesPC = runes;
        fill_next(inst, pc);
        inst.Inst.Op = syntax::InstRune;
      } else if (op == syntax::InstRuneAny) {
        m[pc] = false;
        if (eo::len(inst.Next) > 0) {
          return ok;
        }
        instQueue.insert(inst.Inst.Out);
        runesPC = eo::append_slice(slice<int32_t>::of({}), anyRune);
        inst.Next = slice<uint32_t>::of({inst.Inst.Out});
      } else if (op == syntax::InstRuneAnyNotNL) {
        m[pc] = false;
        if (eo::len(inst.Next) > 0) {
          return ok;
        }
        instQueue.insert(inst.Inst.Out);
        runesPC = eo::append_slice(slice<int32_t>::of({}), anyRuneNotNL);
        fill_next(inst, pc);
      }
      return ok;
    }
  };

  // makeOnePass creates a onepass Prog, if possible. It is possible if at any alt, the match engine
  // can always tell which branch to take.
  auto makeOnePass(ptr<onePassProg> p) -> ptr<onePassProg> {
    // If the machine is very long, it's not worth the time to check if we can use one pass.
    if (eo::len(p->Inst) >= 1000) {
      return nullptr;
    }

    auto n = static_cast<std::size_t>(eo::len(p->Inst));
    auto instQueue = queueOnePass(n);
    auto visitQueue = queueOnePass(n);
    auto onePassRunes = std::vector<slice<int32_t>>(n);
    auto checker = onePassChecker{*p, instQueue, visitQueue, onePassRunes};

    instQueue.clear();
    instQueue.insert(static_cast<uint32_t>(p->Start));
    auto m = std::vector<bool>(n);
    while (!instQueue.empty()) {
      visitQueue.clear();
      auto pc = instQueue.next();
      if (!checker.check(pc, m)) {
        p = nullptr;
        break;
      }
    }
    if (p != nullptr) {
      for (std::size_t i = 0; i < n; i++) {
        eo::at(p->Inst, i).Inst.Rune = onePassRunes[i];
      }
    }
    return p;
  }

  // compileOnePass returns a new *syntax.Prog suitable for onePass execution if the original Prog can
  // be recharacterized as a one-pass regexp program, or nil if the Prog cannot be converted.
  auto compileOnePass(const syntax::Prog& prog) -> ptr<onePassProg> {
    if (prog.Start == 0) {
      return nullptr;
    }
    const auto* insts = prog.Inst.data();
    // onepass regexp is anchored
    if (insts[prog.Start].Op != syntax::InstEmptyWidth ||
      (EmptyOp(insts[prog.Start].Arg) & syntax::EmptyBeginText) != syntax::EmptyBeginText) {
      return nullptr;
    }
    auto hasAlt = false;
    for (const auto& inst : prog.Inst) {
      if (isAlt(inst.Op)) {
        hasAlt = true;
        break;
      }
    }
    // If we have alternates, every instruction leading to InstMatch must be EmptyEndText. Also, any
    // match on empty text must be $.
    for (const auto& inst : prog.Inst) {
      auto opOut = eo::at(prog.Inst, inst.Out).Op;
      if (isAlt(inst.Op)) {
        if (opOut == syntax::InstMatch || eo::at(prog.Inst, inst.Arg).Op == syntax::InstMatch) {
          return nullptr;
        }
      } else if (inst.Op == syntax::InstEmptyWidth) {
        if (opOut == syntax::InstMatch) {
          if ((EmptyOp(inst.Arg) & syntax::EmptyEndText) == syntax::EmptyEndText) {
            continue;
          }
          return nullptr;
        }
      } else {
        if (opOut == syntax::InstMatch && hasAlt) {
          return nullptr;
        }
      }
    }
    // Creates a slightly optimized copy of the original Prog that cleans up some Prog idioms that
    // block valid onepass programs
    auto p = onePassCopy(prog);

    // checkAmbiguity on InstAlts, build onepass Prog if possible
    p = makeOnePass(p);

    if (p != nullptr) {
      cleanupOnePass(*p, prog);
    }
    return p;
  }

  struct onePassMachine {
    inputs ins;
    std::vector<int64_t> matchcap;
  };

  auto onePassPool() -> object_pool<onePassMachine>& {
    static auto* pool = new object_pool<onePassMachine>{};
    return *pool;
  }

  void freeOnePassMachine(std::unique_ptr<onePassMachine> m) {
    m->ins.clear();
    onePassPool().put(std::move(m));
  }

  // doOnePass implements r.doExecute using the one-pass execution engine.
  auto doOnePass(
    const Regexp& re, const io::RuneReader* ir, std::string_view is, int64_t pos, int64_t ncap, ints dstCap) -> ints {
    auto startCond = re.cond;
    if (startCond == ~EmptyOp{0}) { // impossible
      return nullptr;
    }

    auto m = onePassPool().get();
    m->matchcap.resize(static_cast<std::size_t>(ncap));

    auto matched = false;
    for (auto& c : m->matchcap) {
      c = -1;
    }

    auto* i = m->ins.init(ir, is).first;

    auto r = endOfText;
    auto r1 = endOfText;
    int64_t width = 0, width1 = 0;
    std::tie(r, width) = i->step(pos);
    if (r != endOfText) {
      std::tie(r1, width1) = i->step(pos + width);
    }
    lazyFlag flag = 0;
    if (pos == 0) {
      flag = newLazyFlag(-1, r);
    } else {
      flag = i->context(pos);
    }
    const auto* insts = re.onepass->Inst.data();
    auto pc = re.onepass->Start;
    const onePassInst* inst = &insts[pc];
    // If there is a simple literal prefix, skip over it.
    if (pos == 0 && flagMatch(flag, EmptyOp(inst->Inst.Arg)) && !re.prefix.empty() && i->canCheckPrefix()) {
      // Match requires literal prefix; fast search for it.
      if (!i->hasPrefix(re)) {
        goto Return;
      }
      pos += static_cast<int64_t>(re.prefix.size());
      std::tie(r, width) = i->step(pos);
      std::tie(r1, width1) = i->step(pos + width);
      flag = i->context(pos);
      pc = static_cast<int64_t>(re.prefixEnd);
    }
    for (;;) {
      inst = &insts[pc];
      pc = static_cast<int64_t>(inst->Inst.Out);
      auto op = inst->Inst.Op;
      if (op == syntax::InstMatch) {
        matched = true;
        if (!m->matchcap.empty()) {
          m->matchcap[0] = 0;
          m->matchcap[1] = pos;
        }
        goto Return;
      } else if (op == syntax::InstRune) {
        if (syntax::detail::match_rune_pos(inst->Inst, r) == -1) {
          goto Return;
        }
      } else if (op == syntax::InstRune1) {
        if (r != inst_rune0(inst->Inst)) {
          goto Return;
        }
      } else if (op == syntax::InstRuneAny) {
        // Nothing
      } else if (op == syntax::InstRuneAnyNotNL) {
        if (r == '\n') {
          goto Return;
        }
      } else if (op == syntax::InstAlt || op == syntax::InstAltMatch) {
        // peek at the input rune to see which branch of the Alt to take
        pc = static_cast<int64_t>(onePassNext(*inst, r));
        continue;
      } else if (op == syntax::InstFail) {
        goto Return;
      } else if (op == syntax::InstNop) {
        continue;
      } else if (op == syntax::InstEmptyWidth) {
        if (!flagMatch(flag, EmptyOp(inst->Inst.Arg))) {
          goto Return;
        }
        continue;
      } else if (op == syntax::InstCapture) {
        if (static_cast<std::size_t>(inst->Inst.Arg) < m->matchcap.size()) {
          m->matchcap[inst->Inst.Arg] = pos;
        }
        continue;
      } else {
        eo::panic(std::string{"bad inst"});
      }
      if (width == 0) {
        break;
      }
      flag = newLazyFlag(r, r1);
      pos += width;
      r = r1;
      width = width1;
      if (r != endOfText) {
        std::tie(r1, width1) = i->step(pos + width);
      }
    }

Return:
    if (!matched) {
      freeOnePassMachine(std::move(m));
      return nullptr;
    }

    dstCap = append_ints(std::move(dstCap), m->matchcap);
    freeOnePassMachine(std::move(m));
    return dstCap;
  }

  // doExecute finds the leftmost match in the input, appends the position of its subexpressions to
  // dstCap and returns dstCap. nil is returned if no matches are found and non-nil if matches are
  // found. The input is r when r is not nil, and s otherwise, which is the text of a string or of a
  // []byte.
  auto doExecute(
    const Regexp& re, const io::RuneReader* r, std::string_view s, int64_t pos, int64_t ncap, ints dstCap) -> ints {
    if (dstCap == nullptr) {
      // Make sure 'return dstCap' is non-nil.
      dstCap = eo::make_slice<int64_t>(0);
    }

    if (r == nullptr && static_cast<int64_t>(s.size()) < re.minInputLen) {
      return nullptr;
    }

    if (re.onepass != nullptr) {
      return doOnePass(re, r, s, pos, ncap, dstCap);
    }
    if (r == nullptr && static_cast<int64_t>(s.size()) < re.maxBitStateLen) {
      return backtrack(re, s, pos, ncap, dstCap);
    }

    auto m = get(re);
    auto* i = m->ins.init(r, s).first;

    m->init(ncap);
    if (!m->match(*i, pos)) {
      put(re, std::move(m));
      return nullptr;
    }

    dstCap = append_ints(std::move(dstCap), m->matchcap);
    put(re, std::move(m));
    return dstCap;
  }

  // doMatch reports whether either r or s match the regexp.
  auto doMatch(const Regexp& re, const io::RuneReader* r, std::string_view s) -> bool {
    return doExecute(re, r, s, 0, 0, nullptr) != nullptr;
  }

  // regexp.go

  // minInputLen walks the regexp to find the minimum length of any matchable input.
  auto minInputLen(const ptr<syntax::Regexp>& re) -> int64_t {
    auto o = re->Op;
    if (o == syntax::OpAnyChar || o == syntax::OpAnyCharNotNL || o == syntax::OpCharClass) {
      return 1;
    }
    if (o == syntax::OpLiteral) {
      int64_t l = 0;
      for (auto r : re->Rune) {
        if (r == rune_error) {
          l++;
        } else {
          auto s = std::string{};
          eo::detail::append_rune(s, r);
          l += (r < 0 || r > max_rune || (0xd800 <= r && r <= 0xdfff)) ? -1 : static_cast<int64_t>(s.size());
        }
      }
      return l;
    }
    if (o == syntax::OpCapture || o == syntax::OpPlus) {
      return minInputLen(eo::at(re->Sub, 0));
    }
    if (o == syntax::OpRepeat) {
      return re->Min * minInputLen(eo::at(re->Sub, 0));
    }
    if (o == syntax::OpConcat) {
      int64_t l = 0;
      for (auto& sub : re->Sub) {
        l += minInputLen(sub);
      }
      return l;
    }
    if (o == syntax::OpAlternate) {
      auto l = minInputLen(eo::at(re->Sub, 0));
      for (int64_t k = 1; k < eo::len(re->Sub); k++) {
        auto lnext = minInputLen(eo::at(re->Sub, k));
        if (lnext < l) {
          l = lnext;
        }
      }
      return l;
    }
    return 0;
  }

  auto compile(std::string expr, syntax::Flags mode, bool longest) -> std::tuple<ptr<Regexp>, error> {
    auto [re, err] = syntax::Parse(expr, mode);
    if (err != nullptr) {
      return {nullptr, err};
    }
    auto maxCap = syntax::Regexp::MaxCap(re);
    auto capNames = syntax::Regexp::CapNames(re);

    re = syntax::Regexp::Simplify(re);
    auto [prog, cerr] = syntax::Compile(re);
    if (cerr != nullptr) {
      return {nullptr, cerr};
    }
    auto matchcap = prog->NumCap;
    if (matchcap < 2) {
      matchcap = 2;
    }
    auto regexp = New<Regexp>(Regexp{
      .expr = expr,
      .prog = prog,
      .onepass = compileOnePass(*prog),
      .numSubexp = maxCap,
      .subexpNames = capNames,
      .matchcap = matchcap,
      .cond = syntax::Prog::StartCond(prog),
      .minInputLen = minInputLen(re),
      .longest = longest,
    });
    if (regexp->onepass == nullptr) {
      std::tie(regexp->prefix, regexp->prefixComplete) = syntax::Prog::Prefix(prog);
      regexp->maxBitStateLen = maxBitStateLen(*prog);
    } else {
      std::tie(regexp->prefix, regexp->prefixComplete, regexp->prefixEnd) = onePassPrefix(*prog);
    }
    if (!regexp->prefix.empty()) {
      regexp->prefixBytes = eo::bytes_from_string(regexp->prefix);
      regexp->prefixRune = decode_at(regexp->prefix, 0).first;
    }

    auto n = eo::len(prog->Inst);
    std::size_t i = 0;
    while (matchSize[i] != 0 && matchSize[i] < n) {
      i++;
    }
    regexp->mpool = static_cast<int64_t>(i);

    return {regexp, nullptr};
  }

  auto quote(const std::string& s) -> std::string {
    if (eo::strconv::CanBackquote(s)) {
      return "`" + s + "`";
    }
    return eo::strconv::Quote(s);
  }

  // special reports whether byte b needs to be escaped by QuoteMeta.
  auto special(uint8_t b) -> bool {
    static constexpr std::string_view specials = R"(\.+*?()|[]{}^$)";
    return b < rune_self && specials.find(static_cast<char>(b)) != std::string_view::npos;
  }

  // The number of capture values in the program may correspond to fewer capturing expressions than
  // are in the regexp. Pad appends -1s to the slice a as needed.
  auto pad(const Regexp& re, ints a) -> ints {
    if (a == nullptr) {
      // No match.
      return nullptr;
    }
    auto n = (1 + re.numSubexp) * 2;
    while (eo::len(a) < n) {
      a = eo::append(a, {-1});
    }
    return a;
  }

  // allMatches calls deliver at most n times with the location of successive matches in the input
  // text s.
  template<typename F>
  void allMatches(const Regexp& re, std::string_view s, int64_t n, F deliver) {
    auto end = static_cast<int64_t>(s.size());

    int64_t pos = 0, i = 0, prevMatchEnd = -1;
    while (i < n && pos <= end) {
      auto matches = doExecute(re, nullptr, s, pos, re.prog->NumCap, nullptr);
      if (eo::len(matches) == 0) {
        break;
      }

      auto accept = true;
      if (eo::at(matches, 1) == pos) {
        // We've found an empty match.
        if (eo::at(matches, 0) == prevMatchEnd) {
          // We don't allow an empty match right after a previous match, so ignore it.
          accept = false;
        }
        auto is = inputString{};
        is.str = s;
        auto width = is.step(pos).second;
        if (width > 0) {
          pos += width;
        } else {
          pos = end + 1;
        }
      } else {
        pos = eo::at(matches, 1);
      }
      prevMatchEnd = eo::at(matches, 1);

      if (accept) {
        deliver(pad(re, matches));
        i++;
      }
    }
  }

  // replaceAll replaces the matches in src, the text of a string or a []byte.
  template<typename F>
  auto replaceAll(const Regexp& re, std::string_view src, int64_t nmatch, F repl) -> slice<uint8_t> {
    int64_t lastMatchEnd = 0; // end position of the most recent match
    int64_t searchPos = 0; // position where we next look for a match
    slice<uint8_t> buf;
    auto endPos = static_cast<int64_t>(src.size());
    if (nmatch > re.prog->NumCap) {
      nmatch = re.prog->NumCap;
    }

    while (searchPos <= endPos) {
      auto a = doExecute(re, nullptr, src, searchPos, nmatch, nullptr);
      if (eo::len(a) == 0) {
        break; // no more matches
      }

      // Copy the unmatched characters before this match.
      buf = append_bytes(buf,
        src.substr(static_cast<std::size_t>(lastMatchEnd), static_cast<std::size_t>(eo::at(a, 0) - lastMatchEnd)));

      // Now insert a copy of the replacement string, but not for a match of the empty string
      // immediately after another match.
      if (eo::at(a, 1) > lastMatchEnd || eo::at(a, 0) == 0) {
        buf = repl(buf, a);
      }
      lastMatchEnd = eo::at(a, 1);

      // Advance past this match; always advance at least one character.
      auto width = decode_at(src, searchPos).second;
      if (searchPos + width > eo::at(a, 1)) {
        searchPos += width;
      } else if (searchPos + 1 > eo::at(a, 1)) {
        // This clause is only needed at the end of the input string. In that case,
        // DecodeRuneInString returns width=0.
        searchPos++;
      } else {
        searchPos = eo::at(a, 1);
      }
    }

    // Copy the unmatched characters after the last match.
    buf = append_bytes(buf, src.substr(static_cast<std::size_t>(lastMatchEnd)));

    return buf;
  }

  // extract returns the name from a leading "name" or "{name}" in str. (The $ has already been
  // removed by the caller.) If it is a number, extract returns num set to that number; otherwise
  // num = -1.
  auto extract(std::string_view str, std::string_view& name, int64_t& num, std::string_view& rest) -> bool {
    name = {};
    num = 0;
    rest = {};
    if (str.empty()) {
      return false;
    }
    auto brace = false;
    if (str[0] == '{') {
      brace = true;
      str = str.substr(1);
    }
    std::size_t i = 0;
    while (i < str.size()) {
      auto [rune, size] = decode_at(str, static_cast<int64_t>(i));
      if (!eo::unicode::IsLetter(rune) && !eo::unicode::IsDigit(rune) && rune != '_') {
        break;
      }
      i += static_cast<std::size_t>(size);
    }
    if (i == 0) {
      // empty name is not okay
      return false;
    }
    name = str.substr(0, i);
    if (brace) {
      if (i >= str.size() || str[i] != '}') {
        // missing closing brace
        num = 0;
        return false;
      }
      i++;
    }

    // Parse number.
    num = 0;
    for (std::size_t k = 0; k < name.size(); k++) {
      if (name[k] < '0' || '9' < name[k] || num >= 100000000) {
        num = -1;
        break;
      }
      num = num * 10 + static_cast<int64_t>(name[k]) - '0';
    }
    // Disallow leading zeros.
    if (name[0] == '0' && name.size() > 1) {
      num = -1;
    }

    rest = str.substr(i);
    return true;
  }

  // expand appends tmpl to dst, replacing its variables with the submatches of match in the input:
  // bsrc when it is a non-nil []byte, and the string src otherwise, as Go's expand does.
  auto expand(const Regexp& re,
    slice<uint8_t> dst,
    std::string_view tmpl,
    const slice<uint8_t>* bsrc,
    std::string_view src,
    const ints& match) -> slice<uint8_t> {
    // Go appends bsrc[lo:hi] or src[lo:hi], which panic as Go's slice expressions do for a match that
    // is out of range.
    auto sub = [&](int64_t idx) {
      auto lo = eo::at(match, 2 * idx);
      auto hi = eo::at(match, 2 * idx + 1);
      if (bsrc != nullptr && *bsrc != nullptr) {
        dst = eo::append_slice(dst, eo::subslice(*bsrc, lo, hi));
        return;
      }
      if (lo > hi || hi > static_cast<int64_t>(src.size())) {
        eo::substr(std::string{src}, lo, hi);
      }
      dst = append_bytes(dst, src.substr(static_cast<std::size_t>(lo), static_cast<std::size_t>(hi - lo)));
    };
    while (!tmpl.empty()) {
      auto k = tmpl.find('$');
      if (k == std::string_view::npos) {
        break;
      }
      auto before = tmpl.substr(0, k);
      auto after = tmpl.substr(k + 1);
      dst = append_bytes(dst, before);
      tmpl = after;
      if (!tmpl.empty() && tmpl[0] == '$') {
        // Treat $$ as $.
        dst = eo::append(dst, {'$'});
        tmpl = tmpl.substr(1);
        continue;
      }
      std::string_view name, rest;
      int64_t num = 0;
      if (!extract(tmpl, name, num, rest)) {
        // Malformed; treat $ as raw text.
        dst = eo::append(dst, {'$'});
        continue;
      }
      tmpl = rest;
      if (num >= 0) {
        if (2 * num + 1 < eo::len(match) && eo::at(match, 2 * num) >= 0) {
          sub(num);
        }
      } else {
        for (int64_t i = 0; i < eo::len(re.subexpNames); i++) {
          if (name == eo::at(re.subexpNames, i) && 2 * i + 1 < eo::len(match) && eo::at(match, 2 * i) >= 0) {
            sub(i);
            break;
          }
        }
      }
    }
    dst = append_bytes(dst, tmpl);
    return dst;
  }

  constexpr int64_t startSize = 10; // The size at which to start a slice in the 'All' routines.

} // namespace

auto Regexp::String(ptr<Regexp> re) -> std::string {
  return re->expr;
}

auto Regexp::Copy(ptr<Regexp> re) -> ptr<Regexp> {
  auto re2 = *re;
  return New<Regexp>(std::move(re2));
}

auto Compile(std::string expr) -> std::tuple<ptr<Regexp>, error> {
  return compile(std::move(expr), syntax::Perl, false);
}

auto CompilePOSIX(std::string expr) -> std::tuple<ptr<Regexp>, error> {
  return compile(std::move(expr), syntax::POSIX, true);
}

void Regexp::Longest(ptr<Regexp> re) {
  re->longest = true;
}

auto MustCompile(std::string str) -> ptr<Regexp> {
  auto [regexp, err] = Compile(str);
  if (err != nullptr) {
    eo::panic("regexp: Compile(" + quote(str) + "): " + err.Error());
  }
  return regexp;
}

auto MustCompilePOSIX(std::string str) -> ptr<Regexp> {
  auto [regexp, err] = CompilePOSIX(str);
  if (err != nullptr) {
    eo::panic("regexp: CompilePOSIX(" + quote(str) + "): " + err.Error());
  }
  return regexp;
}

auto Regexp::NumSubexp(ptr<Regexp> re) -> int64_t {
  return re->numSubexp;
}

auto Regexp::SubexpNames(ptr<Regexp> re) -> slice<std::string> {
  return re->subexpNames;
}

auto Regexp::SubexpIndex(ptr<Regexp> re, std::string name) -> int64_t {
  if (!name.empty()) {
    for (int64_t i = 0; i < eo::len(re->subexpNames); i++) {
      if (name == eo::at(re->subexpNames, i)) {
        return i;
      }
    }
  }
  return -1;
}

auto Regexp::LiteralPrefix(ptr<Regexp> re) -> std::tuple<std::string, bool> {
  return {re->prefix, re->prefixComplete};
}

auto Regexp::MatchReader(ptr<Regexp> re, io::RuneReader r) -> bool {
  auto& regexp = *re;
  return doMatch(regexp, &r, {});
}

auto Regexp::MatchString(ptr<Regexp> re, std::string s) -> bool {
  auto& regexp = *re;
  return doMatch(regexp, nullptr, s);
}

auto Regexp::Match(ptr<Regexp> re, slice<uint8_t> b) -> bool {
  auto& regexp = *re;
  return doMatch(regexp, nullptr, view(b));
}

auto MatchReader(std::string pattern, io::RuneReader r) -> std::tuple<bool, error> {
  auto [re, err] = Compile(std::move(pattern));
  if (err != nullptr) {
    return {false, err};
  }
  return {Regexp::MatchReader(re, r), nullptr};
}

auto MatchString(std::string pattern, std::string s) -> std::tuple<bool, error> {
  auto [re, err] = Compile(std::move(pattern));
  if (err != nullptr) {
    return {false, err};
  }
  return {Regexp::MatchString(re, std::move(s)), nullptr};
}

auto Match(std::string pattern, slice<uint8_t> b) -> std::tuple<bool, error> {
  auto [re, err] = Compile(std::move(pattern));
  if (err != nullptr) {
    return {false, err};
  }
  return {Regexp::Match(re, b), nullptr};
}

auto Regexp::ReplaceAllString(ptr<Regexp> re, std::string src, std::string repl) -> std::string {
  auto& regexp = *re;
  int64_t n = 2;
  if (repl.find('$') != std::string::npos) {
    n = 2 * (regexp.numSubexp + 1);
  }
  auto b = replaceAll(regexp, src, n, [&](slice<uint8_t> dst, const ints& match) {
    return expand(regexp, dst, repl, nullptr, src, match);
  });
  return eo::string_from_bytes(b);
}

auto Regexp::ReplaceAllLiteralString(ptr<Regexp> re, std::string src, std::string repl) -> std::string {
  auto& regexp = *re;
  return eo::string_from_bytes(
    replaceAll(regexp, src, 2, [&](slice<uint8_t> dst, const ints&) { return append_bytes(dst, repl); }));
}

auto Regexp::ReplaceAllStringFunc(ptr<Regexp> re, std::string src, fn<std::string(std::string)> repl) -> std::string {
  auto& regexp = *re;
  auto b = replaceAll(regexp, src, 2, [&](slice<uint8_t> dst, const ints& match) {
    return append_bytes(dst, repl(eo::substr(src, eo::at(match, 0), eo::at(match, 1))));
  });
  return eo::string_from_bytes(b);
}

auto Regexp::ReplaceAll(ptr<Regexp> re, slice<uint8_t> src, slice<uint8_t> repl) -> slice<uint8_t> {
  auto& regexp = *re;
  int64_t n = 2;
  if (std::find(repl.begin(), repl.end(), '$') != repl.end()) {
    n = 2 * (regexp.numSubexp + 1);
  }
  auto srepl = std::string{};
  auto b = replaceAll(regexp, view(src), n, [&](slice<uint8_t> dst, const ints& match) {
    if (static_cast<int64_t>(srepl.size()) != eo::len(repl)) {
      srepl = eo::string_from_bytes(repl);
    }
    return expand(regexp, dst, srepl, &src, view(src), match);
  });
  return b;
}

auto Regexp::ReplaceAllLiteral(ptr<Regexp> re, slice<uint8_t> src, slice<uint8_t> repl) -> slice<uint8_t> {
  auto& regexp = *re;
  return replaceAll(regexp, view(src), 2, [&](slice<uint8_t> dst, const ints&) { return eo::append_slice(dst, repl); });
}

auto Regexp::ReplaceAllFunc(
  ptr<Regexp> re, slice<uint8_t> src, fn<slice<uint8_t>(slice<uint8_t>)> repl) -> slice<uint8_t> {
  auto& regexp = *re;
  return replaceAll(regexp, view(src), 2, [&](slice<uint8_t> dst, const ints& match) {
    return eo::append_slice(dst, repl(eo::subslice(src, eo::at(match, 0), eo::at(match, 1))));
  });
}

auto QuoteMeta(std::string s) -> std::string {
  // A byte loop is correct because all metacharacters are ASCII.
  std::size_t i = 0;
  for (i = 0; i < s.size(); i++) {
    if (special(static_cast<uint8_t>(s[i]))) {
      break;
    }
  }
  // No meta characters found, so return original string.
  if (i >= s.size()) {
    return s;
  }

  auto b = std::string(s, 0, i);
  b.reserve(2 * s.size() - i);
  for (; i < s.size(); i++) {
    if (special(static_cast<uint8_t>(s[i]))) {
      b += '\\';
    }
    b += s[i];
  }
  return b;
}

auto Regexp::Find(ptr<Regexp> re, slice<uint8_t> b) -> slice<uint8_t> {
  auto& regexp = *re;
  auto a = doExecute(regexp, nullptr, view(b), 0, 2, nullptr);
  if (a == nullptr) {
    return nullptr;
  }
  return eo::subslice(b, eo::at(a, 0), eo::at(a, 1), eo::at(a, 1));
}

auto Regexp::FindIndex(ptr<Regexp> re, slice<uint8_t> b) -> slice<int64_t> {
  auto& regexp = *re;
  auto a = doExecute(regexp, nullptr, view(b), 0, 2, nullptr);
  if (a == nullptr) {
    return nullptr;
  }
  return eo::subslice(a, 0, 2);
}

auto Regexp::FindString(ptr<Regexp> re, std::string s) -> std::string {
  auto& regexp = *re;
  auto a = doExecute(regexp, nullptr, s, 0, 2, nullptr);
  if (a == nullptr) {
    return "";
  }
  return eo::substr(s, eo::at(a, 0), eo::at(a, 1));
}

auto Regexp::FindStringIndex(ptr<Regexp> re, std::string s) -> slice<int64_t> {
  auto& regexp = *re;
  auto a = doExecute(regexp, nullptr, s, 0, 2, nullptr);
  if (a == nullptr) {
    return nullptr;
  }
  return eo::subslice(a, 0, 2);
}

auto Regexp::FindReaderIndex(ptr<Regexp> re, io::RuneReader r) -> slice<int64_t> {
  auto& regexp = *re;
  auto a = doExecute(regexp, &r, {}, 0, 2, nullptr);
  if (a == nullptr) {
    return nullptr;
  }
  return eo::subslice(a, 0, 2);
}

auto Regexp::FindSubmatch(ptr<Regexp> re, slice<uint8_t> b) -> slice<slice<uint8_t>> {
  auto& regexp = *re;
  auto a = doExecute(regexp, nullptr, view(b), 0, regexp.prog->NumCap, nullptr);
  if (a == nullptr) {
    return nullptr;
  }
  auto ret = eo::make_slice<slice<uint8_t>>(1 + regexp.numSubexp);
  for (int64_t i = 0; i < eo::len(ret); i++) {
    if (2 * i < eo::len(a) && eo::at(a, 2 * i) >= 0) {
      eo::at(ret, i) = eo::subslice(b, eo::at(a, 2 * i), eo::at(a, 2 * i + 1), eo::at(a, 2 * i + 1));
    }
  }
  return ret;
}

auto Regexp::Expand(
  ptr<Regexp> re, slice<uint8_t> dst, slice<uint8_t> tmpl, slice<uint8_t> src, slice<int64_t> match) -> slice<uint8_t> {
  auto& regexp = *re;
  auto t = eo::string_from_bytes(tmpl);
  return expand(regexp, dst, t, &src, view(src), match);
}

auto Regexp::ExpandString(
  ptr<Regexp> re, slice<uint8_t> dst, std::string tmpl, std::string src, slice<int64_t> match) -> slice<uint8_t> {
  auto& regexp = *re;
  return expand(regexp, dst, tmpl, nullptr, src, match);
}

auto Regexp::FindSubmatchIndex(ptr<Regexp> re, slice<uint8_t> b) -> slice<int64_t> {
  auto& regexp = *re;
  return pad(regexp, doExecute(regexp, nullptr, view(b), 0, regexp.prog->NumCap, nullptr));
}

auto Regexp::FindStringSubmatch(ptr<Regexp> re, std::string s) -> slice<std::string> {
  auto& regexp = *re;
  auto a = doExecute(regexp, nullptr, s, 0, regexp.prog->NumCap, nullptr);
  if (a == nullptr) {
    return nullptr;
  }
  auto ret = eo::make_slice<std::string>(1 + regexp.numSubexp);
  for (int64_t i = 0; i < eo::len(ret); i++) {
    if (2 * i < eo::len(a) && eo::at(a, 2 * i) >= 0) {
      eo::at(ret, i) = eo::substr(s, eo::at(a, 2 * i), eo::at(a, 2 * i + 1));
    }
  }
  return ret;
}

auto Regexp::FindStringSubmatchIndex(ptr<Regexp> re, std::string s) -> slice<int64_t> {
  auto& regexp = *re;
  return pad(regexp, doExecute(regexp, nullptr, s, 0, regexp.prog->NumCap, nullptr));
}

auto Regexp::FindReaderSubmatchIndex(ptr<Regexp> re, io::RuneReader r) -> slice<int64_t> {
  auto& regexp = *re;
  return pad(regexp, doExecute(regexp, &r, {}, 0, regexp.prog->NumCap, nullptr));
}

auto Regexp::FindAll(ptr<Regexp> re, slice<uint8_t> b, int64_t n) -> slice<slice<uint8_t>> {
  auto& regexp = *re;
  if (n < 0) {
    n = eo::len(b) + 1;
  }
  slice<slice<uint8_t>> result;
  allMatches(regexp, view(b), n, [&](const ints& match) {
    if (result == nullptr) {
      result = eo::make_slice<slice<uint8_t>>(0, startSize);
    }
    result = eo::append(result, {eo::subslice(b, eo::at(match, 0), eo::at(match, 1), eo::at(match, 1))});
  });
  return result;
}

auto Regexp::FindAllIndex(ptr<Regexp> re, slice<uint8_t> b, int64_t n) -> slice<slice<int64_t>> {
  auto& regexp = *re;
  if (n < 0) {
    n = eo::len(b) + 1;
  }
  slice<slice<int64_t>> result;
  allMatches(regexp, view(b), n, [&](const ints& match) {
    if (result == nullptr) {
      result = eo::make_slice<slice<int64_t>>(0, startSize);
    }
    result = eo::append(result, {eo::subslice(match, 0, 2)});
  });
  return result;
}

auto Regexp::FindAllString(ptr<Regexp> re, std::string s, int64_t n) -> slice<std::string> {
  auto& regexp = *re;
  if (n < 0) {
    n = static_cast<int64_t>(s.size()) + 1;
  }
  slice<std::string> result;
  allMatches(regexp, s, n, [&](const ints& match) {
    if (result == nullptr) {
      result = eo::make_slice<std::string>(0, startSize);
    }
    result = eo::append(result, {eo::substr(s, eo::at(match, 0), eo::at(match, 1))});
  });
  return result;
}

auto Regexp::FindAllStringIndex(ptr<Regexp> re, std::string s, int64_t n) -> slice<slice<int64_t>> {
  auto& regexp = *re;
  if (n < 0) {
    n = static_cast<int64_t>(s.size()) + 1;
  }
  slice<slice<int64_t>> result;
  allMatches(regexp, s, n, [&](const ints& match) {
    if (result == nullptr) {
      result = eo::make_slice<slice<int64_t>>(0, startSize);
    }
    result = eo::append(result, {eo::subslice(match, 0, 2)});
  });
  return result;
}

auto Regexp::FindAllSubmatch(ptr<Regexp> re, slice<uint8_t> b, int64_t n) -> slice<slice<slice<uint8_t>>> {
  auto& regexp = *re;
  if (n < 0) {
    n = eo::len(b) + 1;
  }
  slice<slice<slice<uint8_t>>> result;
  allMatches(regexp, view(b), n, [&](const ints& match) {
    if (result == nullptr) {
      result = eo::make_slice<slice<slice<uint8_t>>>(0, startSize);
    }
    auto s = eo::make_slice<slice<uint8_t>>(eo::len(match) / 2);
    for (int64_t j = 0; j < eo::len(s); j++) {
      if (eo::at(match, 2 * j) >= 0) {
        eo::at(s, j) = eo::subslice(b, eo::at(match, 2 * j), eo::at(match, 2 * j + 1), eo::at(match, 2 * j + 1));
      }
    }
    result = eo::append(result, {s});
  });
  return result;
}

auto Regexp::FindAllSubmatchIndex(ptr<Regexp> re, slice<uint8_t> b, int64_t n) -> slice<slice<int64_t>> {
  auto& regexp = *re;
  if (n < 0) {
    n = eo::len(b) + 1;
  }
  slice<slice<int64_t>> result;
  allMatches(regexp, view(b), n, [&](const ints& match) {
    if (result == nullptr) {
      result = eo::make_slice<slice<int64_t>>(0, startSize);
    }
    result = eo::append(result, {match});
  });
  return result;
}

auto Regexp::FindAllStringSubmatch(ptr<Regexp> re, std::string s, int64_t n) -> slice<slice<std::string>> {
  auto& regexp = *re;
  if (n < 0) {
    n = static_cast<int64_t>(s.size()) + 1;
  }
  slice<slice<std::string>> result;
  allMatches(regexp, s, n, [&](const ints& match) {
    if (result == nullptr) {
      result = eo::make_slice<slice<std::string>>(0, startSize);
    }
    auto sl = eo::make_slice<std::string>(eo::len(match) / 2);
    for (int64_t j = 0; j < eo::len(sl); j++) {
      if (eo::at(match, 2 * j) >= 0) {
        eo::at(sl, j) = eo::substr(s, eo::at(match, 2 * j), eo::at(match, 2 * j + 1));
      }
    }
    result = eo::append(result, {sl});
  });
  return result;
}

auto Regexp::FindAllStringSubmatchIndex(ptr<Regexp> re, std::string s, int64_t n) -> slice<slice<int64_t>> {
  auto& regexp = *re;
  if (n < 0) {
    n = static_cast<int64_t>(s.size()) + 1;
  }
  slice<slice<int64_t>> result;
  allMatches(regexp, s, n, [&](const ints& match) {
    if (result == nullptr) {
      result = eo::make_slice<slice<int64_t>>(0, startSize);
    }
    result = eo::append(result, {match});
  });
  return result;
}

auto Regexp::Split(ptr<Regexp> re, std::string s, int64_t n) -> slice<std::string> {
  if (n == 0) {
    return nullptr;
  }

  if (!re->expr.empty() && s.empty()) {
    return slice<std::string>::of({""});
  }

  auto matches = FindAllStringIndex(re, s, n);
  auto strings = eo::make_slice<std::string>(0, eo::len(matches));

  int64_t beg = 0;
  int64_t end = 0;
  for (auto [_k, match] : eo::range(matches)) {
    if (n > 0 && eo::len(strings) >= n - 1) {
      break;
    }

    end = eo::at(match, 0);
    if (eo::at(match, 1) != 0) {
      strings = eo::append(strings, {eo::substr(s, beg, end)});
    }
    beg = eo::at(match, 1);
  }

  if (end != static_cast<int64_t>(s.size())) {
    strings = eo::append(strings, {eo::substr(s, beg)});
  }

  return strings;
}

auto Regexp::AppendText(ptr<Regexp> re, slice<uint8_t> b) -> std::tuple<slice<uint8_t>, error> {
  return {eo::append_slice(b, String(re)), nullptr};
}

auto Regexp::MarshalText(ptr<Regexp> re) -> std::tuple<slice<uint8_t>, error> {
  return AppendText(re, nullptr);
}

auto Regexp::UnmarshalText(ptr<Regexp> re, slice<uint8_t> text) -> error {
  auto [newRE, err] = Compile(eo::string_from_bytes(text));
  if (err != nullptr) {
    return err;
  }
  *re = *newRE;
  return nullptr;
}

} // namespace eo::regexp
