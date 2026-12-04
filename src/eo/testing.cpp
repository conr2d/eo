// Copyright (c) 2026 Jeeyong Um
// SPDX-License-Identifier: MIT
//
// Go's testing package, in part, ported from Go 1.26's testing.go, match.go, and benchmark.go.
// Parallel tests, parallel benchmarks, fuzzing, examples, the race detector, timeouts, and the flags
// other than -test.v, -test.run, -test.skip, -test.count, -test.bench, -test.benchmem, and
// -test.benchtime are left out.
#include <eo/errors.h>
#include <eo/os.h>
#include <eo/regexp.h>
#include <eo/runtime.h>
#include <eo/strconv.h>
#include <eo/strings.h>
#include <eo/sync.h>
#include <eo/testing.h>
#include <eo/unicode.h>
#include <eo/utf8.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <new>
#include <utility>

namespace eo::testing {

namespace detail {

  auto splitRegexp(std::string s) -> filterMatch;
  auto parseSubtestNumber(const std::string& s) -> std::pair<std::string, int32_t>;
  auto rewrite(const std::string& s) -> std::string;

} // namespace detail

namespace {

  // The flags of a test binary that Eo maps.
  struct flags {
    bool parsed = false;
    bool chatty = false; // -test.v: verbose: print additional output
    std::string match; // -test.run: run only tests matching regexp
    std::string skip; // -test.skip: do not list or run tests matching regexp
    uint64_t count = 1; // -test.count: run tests and benchmarks n times
    std::string matchBenchmarks; // -test.bench: run only benchmarks matching regexp
    bool benchmarkMemory = false; // -test.benchmem: print memory allocations for benchmarks
    // -test.benchtime: run each benchmark for duration d or N times if d is of the form Nx
    detail::durationOrCountFlag benchTime{.d = time::Second};
  };

  auto testFlags() -> flags& {
    static auto f = flags{};
    return f;
  }

  [[noreturn]] void usage(const std::string& message, int64_t code = 2) {
    std::fputs(message.c_str(), stderr);
    std::fputs("usage: test binary [-test.v] [-test.run regexp] [-test.skip regexp] [-test.count n] "
               "[-test.bench regexp] [-test.benchmem] [-test.benchtime d]\n",
      stderr);
    os::Exit(code);
  }

  // Go's flag.Parse of the flags that Eo maps, from os.Args: -name, --name, -name=value, and -name
  // value for a flag that is not boolean. Parsing stops before the first argument that is not a flag,
  // and after "--".
  void parseFlags() {
    auto& f = testFlags();
    f.parsed = true;
    auto args = os::Args;
    for (auto i = int64_t{1}; i < eo::len(args); i++) {
      auto s = eo::at(args, i);
      if (s.size() < 2 || s[0] != '-') {
        return;
      }
      auto numMinuses = 1;
      if (s[1] == '-') {
        numMinuses++;
        if (s.size() == 2) { // "--" terminates the flags
          return;
        }
      }
      auto name = s.substr(numMinuses);
      if (name.empty() || name[0] == '-' || name[0] == '=') {
        usage("bad flag syntax: " + s + "\n");
      }
      auto hasValue = false;
      auto value = std::string{};
      if (auto eq = name.find('='); eq != std::string::npos) {
        value = name.substr(eq + 1);
        hasValue = true;
        name = name.substr(0, eq);
      }
      if (name == "test.v" || name == "test.benchmem") {
        auto& flag = name == "test.v" ? f.chatty : f.benchmarkMemory;
        if (!hasValue) {
          flag = true;
          continue;
        }
        auto [v, err] = strconv::ParseBool(value);
        if (err != nullptr) {
          usage("invalid boolean value \"" + value + "\" for -" + name + ": parse error\n");
        }
        flag = v;
        continue;
      }
      // Go's flag package prints the usage for -h and -help, which are not defined, and exits with
      // status 0.
      if (name == "h" || name == "help") {
        usage(""s, 0);
      }
      if (name != "test.run" && name != "test.skip" && name != "test.count" && name != "test.bench" &&
        name != "test.benchtime") {
        usage("flag provided but not defined: -" + name + "\n");
      }
      if (!hasValue) {
        if (i + 1 >= eo::len(args)) {
          usage("flag needs an argument: -" + name + "\n");
        }
        value = eo::at(args, ++i);
      }
      auto invalid = [&](const std::string& err) {
        usage(fmt::Sprintf("invalid value %q for flag -%s: %s\n"s, value, name, err));
      };
      if (name == "test.count") {
        auto [n, err] = strconv::ParseUint(value, 0, 64);
        if (err != nullptr) {
          invalid(errors::Is(err, strconv::ErrRange) ? "value out of range"s : "parse error"s);
        }
        f.count = n;
      } else if (name == "test.benchtime") {
        if (auto err = f.benchTime.Set(value); err != nullptr) {
          invalid(err.Error());
        }
      } else {
        (name == "test.run" ? f.match : name == "test.skip" ? f.skip : f.matchBenchmarks) = value;
      }
    }
  }

  // testdeps.TestDeps.MatchString: a regexp match, with the last compiled pattern cached.
  auto defaultMatchString(std::string pat, std::string str) -> std::tuple<bool, error> {
    static auto matchMu = std::mutex{};
    static auto matchPat = std::string{};
    static auto matchRe = ptr<regexp::Regexp>{};
    auto lock = std::lock_guard{matchMu};
    if (matchRe == nullptr || matchPat != pat) {
      matchPat = pat;
      auto [re, err] = regexp::Compile(matchPat);
      matchRe = re;
      if (err != nullptr) {
        return {false, err};
      }
    }
    return {regexp::Regexp::MatchString(matchRe, str), nullptr};
  }

  const auto indent = std::string{"    "};

  auto highPrecisionTimeNow() -> detail::highPrecisionTime {
    return std::chrono::steady_clock::now();
  }

  auto highPrecisionTimeSince(detail::highPrecisionTime start) -> std::chrono::nanoseconds {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start);
  }

  // fmtDuration returns a string representing d in the form "87.00s".
  auto fmtDuration(std::chrono::nanoseconds d) -> std::string {
    return fmt::Sprintf("%.2fs"s, static_cast<double>(d.count()) / 1e9);
  }

  void writeStdout(const std::string& s) {
    os::File::WriteString(os::Stdout, s);
  }

  // indenter.Write: appends b to c.output, each line indented by 4 spaces, which neatly aligns the
  // dashes with the status indicator of the parent. It is the writer w of every T but the root,
  // whose w is os.Stdout.
  void indenterWrite(T& c, std::string_view b) {
    while (!b.empty()) {
      auto end = b.find('\n');
      end = end == std::string_view::npos ? b.size() : end + 1;
      c.output += indent;
      c.output += b.substr(0, end);
      b.remove_prefix(end);
    }
  }

  // Writes s to the writer w of c.
  void writeW(T& c, const std::string& s) {
    if (c.parent == nullptr) {
      writeStdout(s);
    } else {
      indenterWrite(c, s);
    }
  }

  // destination selects the test to which output should be appended. It returns the
  // test if it is incomplete. Otherwise, it finds its closest incomplete parent.
  auto destination(const ptr<T>& c) -> ptr<T> {
    {
      auto lock = std::lock_guard{c->mu};
      if (!c->done) {
        return c;
      }
    }
    for (auto parent = c->parent; parent != nullptr; parent = parent->parent) {
      auto lock = std::lock_guard{parent->mu};
      if (!parent->done) {
        return parent;
      }
    }
    return nullptr;
  }

  // callSite retrieves and formats the file and line of the call site. A translated program has
  // none, so it returns what Go's callSite does for a frame without a file and line.
  auto callSite() -> std::string {
    return "???:1: ";
  }

  // writeLine generates the output for a given line.
  void writeLine(T& c, const std::string& b) {
    if (!c.done && c.chatty != nullptr) {
      if (c.bench) {
        // Benchmarks don't print === CONT, so we should skip the test
        // printer and just print straight to stdout.
        writeStdout(indent + b);
      } else {
        c.chatty->Printf(c.name, indent + b);
      }
      return;
    }
    c.output += indent;
    c.output += b;
  }

  // outputWriter.Write writes a log message to the test's output stream, properly formatted and
  // indented. It may not be called after a test function and all its parents return.
  void outputWrite(const ptr<T>& c, const std::string& p) {
    if (destination(c) == nullptr) {
      eo::panic("Write called after " + c->name + " has completed");
    }

    auto lock = std::lock_guard{c->mu};

    // The last element is a partial line.
    auto rest = std::string_view{p};
    for (auto nl = rest.find('\n'); nl != std::string_view::npos; nl = rest.find('\n')) {
      auto line = std::string{rest.substr(0, nl + 1)};
      rest.remove_prefix(nl + 1);
      // Emit partial line from previous call.
      if (!c->partial.empty()) {
        line = c->partial + line;
        c->partial.clear();
      }
      writeLine(*c, line);
    }
    // Save partial line for next call.
    c->partial += rest;
  }

  // flushPartial checks the buffer for partial logs and outputs them.
  void flushPartial(const ptr<T>& c) {
    auto partial = [&] {
      auto lock = std::lock_guard{c->mu};
      return !c->partial.empty();
    };
    if (partial()) {
      outputWrite(c, "\n");
    }
  }

  // flushToParent writes c.output to the parent after first writing the header text.
  void flushToParent(const ptr<T>& c, const std::string& testName, std::string text) {
    auto& p = *c->parent;
    auto plock = std::lock_guard{p.mu};
    auto clock = std::lock_guard{c->mu};

    if (!c->output.empty()) {
      // Add the current c.output to the print,
      // and then arrange for the print to replace c.output.
      // (This displays the logged output after the --- FAIL line.)
      text += c->output;
      c->output.clear();
    }

    if (c->chatty != nullptr && p.parent == nullptr) {
      // We're flushing to the actual output, so track that this output is
      // associated with a specific test (and, specifically, that the next output
      // is *not* associated with that test).
      c->chatty->Updatef(testName, text);
    } else {
      // We're flushing to the output buffer of the parent test, which will
      // itself follow a test-name header when it is finally flushed to stdout.
      writeW(p, text);
    }
  }

  void setRan(const ptr<T>& c) {
    if (c->parent != nullptr) {
      setRan(c->parent);
    }
    auto lock = std::lock_guard{c->mu};
    c->ran = true;
  }

  // The result of runCleanup: the panic or the Goexit of the last cleanup function that raised one,
  // which goes on in Go once the remaining cleanup functions have run. A later one replaces an earlier
  // one, as a panic or a Goexit raised in a deferred call does in Go.
  struct cleanupResult {
    std::exception_ptr exited;

    // The value that a recover() of the panic returns, or nil for a Goexit, which recover does not
    // stop.
    auto panic() const -> std::exception_ptr {
      return exited != nullptr && !eo::detail::is_goexit(exited) ? exited : std::exception_ptr{};
    }
  };

  // runCleanup is called at the end of the test. Every cleanup function runs, in last added, first
  // called order, even when one panics or calls Goexit.
  auto runCleanup(const ptr<T>& c) -> func<cleanupResult> {
    {
      auto lock = std::lock_guard{c->mu};
      c->cleanupStarted = true;
    }
    if (c->cancelCtx != nullptr) {
      c->cancelCtx();
    }
    auto result = cleanupResult{};
    for (;;) {
      auto cleanup = fn<func<>()>{};
      {
        auto lock = std::lock_guard{c->mu};
        if (!c->cleanups.empty()) {
          cleanup = std::move(c->cleanups.back());
          c->cleanups.pop_back();
        }
      }
      if (cleanup == nullptr) {
        break;
      }
      try {
        co_await cleanup();
      } catch (...) {
        result.exited = std::current_exception();
      }
    }
    {
      auto lock = std::lock_guard{c->mu};
      c->cleanupStarted = false;
    }
    co_return result;
  }

  void report(const ptr<T>& t) {
    if (t->parent == nullptr) {
      return;
    }
    auto dstr = fmtDuration(t->duration);
    if (T::Failed(t)) {
      flushToParent(t, t->name, fmt::Sprintf("--- %s: %s (%s)\n"s, "FAIL"s, t->name, dstr));
    } else if (t->chatty != nullptr) {
      if (T::Skipped(t)) {
        flushToParent(t, t->name, fmt::Sprintf("--- %s: %s (%s)\n"s, "SKIP"s, t->name, dstr));
      } else {
        flushToParent(t, t->name, fmt::Sprintf("--- %s: %s (%s)\n"s, "PASS"s, t->name, dstr));
      }
    }
  }

  const auto errNilPanicOrGoexit = errors::New("test executed panic(nil) or runtime.Goexit"s);

  [[noreturn]] void rethrow(std::exception_ptr err) {
    std::rethrow_exception(err);
  }

  auto tRunner(ptr<T> t, fn<func<>(ptr<T>)> fn) -> func<> {
    // The panic of the test function, or its Goexit, which ran the deferred calls of the test.
    auto exited = std::exception_ptr{};
    t->start = highPrecisionTimeNow();
    try {
      co_await fn(t);

      // code beyond here will not be executed when FailNow is invoked
      auto lock = std::lock_guard{t->mu};
      t->finished = true;
    } catch (...) {
      exited = std::current_exception();
    }

    // Go's second deferred call: the cleanup functions, whose panic or Goexit replaces the test's.
    auto cleaned = co_await runCleanup(t);
    if (cleaned.exited != nullptr) {
      exited = cleaned.exited;
    }

    // When this goroutine is done, either because fn(t)
    // returned normally or because a test failure triggered
    // a call to runtime.Goexit, record the duration and send
    // a signal saying that the test is done.

    // Check if the test panicked or Goexited inappropriately.
    //
    // If this happens in a normal test, print output but continue panicking.
    // tRunner is called in its own goroutine, so this terminates the process.
    auto err = exited != nullptr && !eo::detail::is_goexit(exited) ? exited : std::exception_ptr{};
    auto nilPanicOrGoexit = false;
    auto signal = true;

    auto finished = [&] {
      auto lock = std::lock_guard{t->mu};
      return t->finished;
    }();
    if (!finished && err == nullptr) {
      nilPanicOrGoexit = true;
      for (auto p = t->parent; p != nullptr; p = p->parent) {
        {
          auto lock = std::lock_guard{p->mu};
          finished = p->finished;
        }
        if (finished) {
          T::Errorf(t, "%v: subtest may have called FailNow on a parent test"s, slice<any>::of({errNilPanicOrGoexit}));
          nilPanicOrGoexit = false;
          signal = false;
          break;
        }
      }
    }

    if (err != nullptr || nilPanicOrGoexit) {
      // doPanic
      T::Fail(t);
      auto cleanedAgain = co_await runCleanup(t);
      if (cleanedAgain.panic() != nullptr) {
        T::Logf(t, "cleanup panicked with %v"s, slice<any>::of({eo::detail::panic_value(cleanedAgain.panic())}));
      }
      // Flush the output log up to the root before dying.
      for (auto root = t; root->parent != nullptr; root = root->parent) {
        auto d = [&] {
          auto lock = std::lock_guard{root->mu};
          root->duration += highPrecisionTimeSince(root->start);
          return root->duration;
        }();
        // Output buffered logs.
        flushPartial(root);
        flushToParent(root, root->name, fmt::Sprintf("--- FAIL: %s (%s)\n"s, root->name, fmtDuration(d)));
        auto parentCleaned = co_await runCleanup(root->parent);
        if (parentCleaned.panic() != nullptr) {
          writeW(*root->parent,
            fmt::Sprintf("cleanup panicked with %v"s, eo::detail::panic_value(parentCleaned.panic())));
        }
      }
      if (nilPanicOrGoexit) {
        eo::panic(errNilPanicOrGoexit);
      }
      rethrow(err);
    }

    t->duration += highPrecisionTimeSince(t->start);

    // Output buffered logs.
    for (auto root = t; root->parent != nullptr; root = root->parent) {
      flushPartial(root);
    }
    report(t); // Report after all subtests have finished.

    // Do not lock t.done to allow race detector to detect race in case
    // the user does not appropriately synchronize a goroutine.
    t->done = true;
    if (t->parent != nullptr && !t->hasSub) {
      setRan(t);
    }
    co_await (t->signal << signal);
  }

  // newMatcher returns the matcher of the patterns of the flag named flagName and of -test.skip, or
  // exits if one is not a valid regexp.
  auto newMatcher(matchStringFunc matchString,
    const std::string& patterns,
    const std::string& name,
    const std::string& skips) -> std::shared_ptr<detail::matcher> {
    auto m = std::make_shared<detail::matcher>();
    m->matchFunc = matchString;
    if (!patterns.empty()) {
      m->filter = detail::splitRegexp(patterns);
      if (auto err = m->filter.verify(name, matchString); err != nullptr) {
        std::fputs(fmt::Sprintf("testing: invalid regexp for %s\n"s, err).c_str(), stderr);
        os::Exit(1);
      }
    }
    if (!skips.empty()) {
      m->skip = detail::splitRegexp(skips);
      if (auto err = m->skip.verify("-test.skip", matchString); err != nullptr) {
        std::fputs(fmt::Sprintf("testing: invalid regexp for %v\n"s, err).c_str(), stderr);
        os::Exit(1);
      }
    } else {
      m->skip.alternation = true; // always false
    }
    return m;
  }

  // runTests runs the tests of the binary, in a root T, -test.count times.
  auto runTests(matchStringFunc matchString, slice<InternalTest> tests) -> func<std::tuple<bool, bool>> {
    auto ok = true;
    auto ran = false;
    auto& f = testFlags();
    for (auto i = uint64_t{0}; i < f.count; i++) {
      if (i > 0 && !ran) {
        // There were no tests to run on the first
        // iteration. This won't change, so no reason
        // to keep trying.
        break;
      }
      auto t = New<T>();
      t->signal = eo::make_chan<bool>(1);
      std::tie(t->ctx, t->cancelCtx) = context::WithCancel(context::Background());
      t->match = newMatcher(matchString, f.match, "-test.run", f.skip);
      if (Verbose()) {
        t->chatty = std::make_shared<detail::chattyPrinter>();
      }
      co_await tRunner(t, [tests](ptr<T> t) -> func<> {
        for (auto test : tests) {
          co_await T::Run(t, test.Name, test.F);
        }
      });
      auto [_, received] = co_await eo::recv_ok(t->signal);
      if (!received) {
        eo::panic("internal error: tRunner exited without sending on t.signal"s);
      }
      ok = ok && !T::Failed(t);
      ran = ran || t->ran;
      if (!ok) {
        break;
      }
    }
    co_return std::tuple<bool, bool>{ran, ok};
  }

} // namespace

namespace detail {

  // Updatef prints a message about the status of the named test to w.
  //
  // The formatted message must include the test name itself.
  void chattyPrinter::Updatef(const std::string& testName, const std::string& text) {
    auto lock = std::lock_guard{lastNameMu};

    // Since the message already implies an association with a specific new test,
    // we don't need to check what the old test name was or log an extra NAME line
    // for it. (We're updating it anyway, and the current message already includes
    // the test name.)
    lastName = testName;
    writeStdout(text);
  }

  // Printf prints a message, generated by the named test, that does not
  // necessarily mention that tests's name itself.
  void chattyPrinter::Printf(const std::string& testName, const std::string& text) {
    auto lock = std::lock_guard{lastNameMu};

    if (lastName.empty()) {
      lastName = testName;
    } else if (lastName != testName) {
      writeStdout(fmt::Sprintf("%s=== NAME  %s\n"s, ""s, testName));
      lastName = testName;
    }

    writeStdout(text);
  }

  // log generates the output. log inserts indentation and the final newline if necessary. It
  // prefixes the string with the file and line of the call site.
  void log(ptr<T> c, std::string s) {
    s = strings::TrimSuffix(s, "\n"s);

    // Second and subsequent lines are indented 4 spaces. This is in addition to
    // the indentation provided by outputWriter.
    s = strings::ReplaceAll(s, "\n"s, "\n"s + indent);
    s += "\n";

    auto n = destination(c);
    if (n == nullptr) {
      // The test and all its parents are done. The log cannot be output.
      eo::panic("Log in goroutine after " + c->name + " has completed: " + s);
    }

    // Prefix with the call site.
    s = callSite() + s;

    // Output buffered logs.
    flushPartial(n);

    outputWrite(n, s);
  }

  auto filterMatch::matches(const std::vector<std::string>& name,
    const matchStringFunc& matchString) const -> std::pair<bool, bool> {
    if (alternation) {
      for (const auto& m : alternatives) {
        if (auto [ok, partial] = m.matches(name, matchString); ok) {
          return {ok, partial};
        }
      }
      return {false, false};
    }
    for (std::size_t i = 0; i < name.size(); i++) {
      if (i >= simple.size()) {
        break;
      }
      if (auto [ok, _] = matchString(simple[i], name[i]); !ok) {
        return {false, false};
      }
    }
    return {true, name.size() < simple.size()};
  }

  auto filterMatch::verify(const std::string& name, const matchStringFunc& matchString) -> error {
    if (alternation) {
      for (std::size_t i = 0; i < alternatives.size(); i++) {
        if (auto err = alternatives[i].verify(name, matchString); err != nullptr) {
          return fmt::Errorf("alternation %d of %s"s, int64_t(i), err);
        }
      }
      return nullptr;
    }
    for (auto& s : simple) {
      s = rewrite(s);
    }
    // Verify filters before doing any processing.
    for (std::size_t i = 0; i < simple.size(); i++) {
      if (auto [_, err] = matchString(simple[i], "non-empty"); err != nullptr) {
        return fmt::Errorf("element %d of %s (%q): %s"s, int64_t(i), name, simple[i], err);
      }
    }
    return nullptr;
  }

  auto splitRegexp(std::string s) -> filterMatch {
    auto a = filterMatch{};
    auto b = filterMatch{.alternation = true};
    auto cs = 0;
    auto cp = 0;
    for (std::size_t i = 0; i < s.size();) {
      switch (s[i]) {
      case '[':
        cs++;
        break;
      case ']':
        if (--cs < 0) { // An unmatched ']' is legal.
          cs = 0;
        }
        break;
      case '(':
        if (cs == 0) {
          cp++;
        }
        break;
      case ')':
        if (cs == 0) {
          cp--;
        }
        break;
      case '\\':
        i++;
        break;
      case '/':
        if (cs == 0 && cp == 0) {
          a.simple.push_back(s.substr(0, i));
          s = s.substr(i + 1);
          i = 0;
          continue;
        }
        break;
      case '|':
        if (cs == 0 && cp == 0) {
          a.simple.push_back(s.substr(0, i));
          s = s.substr(i + 1);
          i = 0;
          b.alternatives.push_back(std::move(a));
          a = filterMatch{};
          continue;
        }
        break;
      }
      i++;
    }

    a.simple.push_back(s);
    if (b.alternatives.empty()) {
      return a;
    }
    b.alternatives.push_back(std::move(a));
    return b;
  }

  auto matcher::fullName(const ptr<T>& c, const std::string& subname) -> std::tuple<std::string, bool, bool> {
    auto name = subname;

    auto lock = std::lock_guard{mu};

    if (c != nullptr && c->level > 0) {
      name = unique(c->name, rewrite(subname));
    }

    // We check the full array of paths each time to allow for the case that a pattern contains a '/'.
    auto parts = strings::Split(name, "/"s);
    auto elem = std::vector<std::string>(parts.begin(), parts.end());

    // filter must match.
    // accept partial match that may produce full match later.
    auto [ok, partial] = filter.matches(elem, matchFunc);
    if (!ok) {
      return {name, false, false};
    }

    // skip must not match.
    // ignore partial match so we can get to more precise match later.
    auto [skipped, partialSkip] = skip.matches(elem, matchFunc);
    if (skipped && !partialSkip) {
      return {name, false, false};
    }

    return {name, ok, partial};
  }

  // unique creates a unique name for the given parent and subname by affixing it
  // with one or more counts, if necessary.
  auto matcher::unique(const std::string& parent, const std::string& subname) -> std::string {
    auto base = parent + "/" + subname;

    for (;;) {
      auto n = subNames[base];
      if (n < 0) {
        eo::panic("subtest count overflow"s);
      }
      subNames[base] = n + 1;

      if (n == 0 && !subname.empty()) {
        auto [prefix, nn] = parseSubtestNumber(base);
        if (prefix.size() < base.size() && nn < subNames[prefix]) {
          // This test is explicitly named like "parent/subname#NN",
          // and #NN was already used for the NNth occurrence of "parent/subname".
          // Loop to add a disambiguating suffix.
          continue;
        }
        return base;
      }

      auto name = fmt::Sprintf("%s#%02d"s, base, int64_t(n));
      if (subNames[name] != 0) {
        // This is the nth occurrence of base, but the name "parent/subname#NN"
        // collides with the first occurrence of a subtest *explicitly* named
        // "parent/subname#NN". Try the next number.
        continue;
      }

      return name;
    }
  }

  // parseSubtestNumber splits a subtest name into a "#%02d"-formatted int32
  // suffix (if present), and a prefix preceding that suffix (always).
  auto parseSubtestNumber(const std::string& s) -> std::pair<std::string, int32_t> {
    auto i = strings::LastIndex(s, "#"s);
    if (i < 0) {
      return {s, 0};
    }

    auto prefix = s.substr(0, i);
    auto suffix = s.substr(i + 1);
    if (suffix.size() < 2 || (suffix.size() > 2 && suffix[0] == '0')) {
      // Even if suffix is numeric, it is not a possible output of a "%02" format
      // string: it has either too few digits or too many leading zeroes.
      return {s, 0};
    }
    if (suffix == "00") {
      if (!strings::HasSuffix(prefix, "/"s)) {
        // We only use "#00" as a suffix for subtests named with the empty
        // string — it isn't a valid suffix if the subtest name is non-empty.
        return {s, 0};
      }
    }

    auto [n, err] = strconv::ParseInt(suffix, 10, 32);
    if (err != nullptr || n < 0) {
      return {s, 0};
    }
    return {prefix, int32_t(n)};
  }

  auto isSpace(int32_t r) -> bool {
    if (r < 0x2000) {
      switch (r) {
      // Note: not the same as Unicode Z class.
      case '\t':
      case '\n':
      case '\v':
      case '\f':
      case '\r':
      case ' ':
      case 0x85:
      case 0xA0:
      case 0x1680:
        return true;
      }
    } else {
      if (r <= 0x200a) {
        return true;
      }
      switch (r) {
      case 0x2028:
      case 0x2029:
      case 0x202f:
      case 0x205f:
      case 0x3000:
        return true;
      }
    }
    return false;
  }

  // rewrite rewrites a subname to having only printable characters and no white
  // space.
  auto rewrite(const std::string& s) -> std::string {
    auto b = std::string{};
    for (auto [_eo_range_key, r] : eo::range(s)) {
      if (isSpace(r)) {
        b += '_';
      } else if (!strconv::IsPrint(r)) {
        auto q = strconv::QuoteRune(r);
        b += q.substr(1, q.size() - 2);
      } else {
        b += eo::string_from_rune(r);
      }
    }
    return b;
  }

} // namespace detail

// Name returns the name of the running (sub-) test.
//
// The name will include the name of the test along with the names of
// any nested sub-tests. If two sibling sub-tests have the same name,
// Name will append a suffix to guarantee the returned name is unique.
auto T::Name(ptr<T> c) -> std::string {
  return c->name;
}

// Fail marks the function as having failed but continues execution.
void T::Fail(ptr<T> c) {
  if (c->parent != nullptr) {
    Fail(c->parent);
  }
  auto lock = std::lock_guard{c->mu};
  // c.done needs to be locked to synchronize checks to c.done in parent tests.
  if (c->done) {
    eo::panic("Fail in goroutine after " + c->name + " has completed");
  }
  c->failed = true;
}

// Failed reports whether the function has failed.
auto T::Failed(ptr<T> c) -> bool {
  auto lock = std::lock_guard{c->mu};
  return c->failed;
}

// FailNow marks the function as having failed and stops its execution
// by calling runtime.Goexit (which then runs all deferred calls in the
// current goroutine).
// Execution will continue at the next test.
// FailNow must be called from the goroutine running the
// test function, not from other goroutines
// created during the test. Calling FailNow does not stop
// those other goroutines.
void T::FailNow(ptr<T> c) {
  Fail(c);
  {
    auto lock = std::lock_guard{c->mu};
    c->finished = true;
  }
  runtime::Goexit();
}

// SkipNow marks the test as having been skipped and stops its execution
// by calling runtime.Goexit.
// If a test fails (see Error, Errorf, Fail) and is then skipped,
// it is still considered to have failed.
// Execution will continue at the next test. See also FailNow.
// SkipNow must be called from the goroutine running the test, not from
// other goroutines created during the test. Calling SkipNow does not stop
// those other goroutines.
void T::SkipNow(ptr<T> c) {
  {
    auto lock = std::lock_guard{c->mu};
    c->skipped = true;
    c->finished = true;
  }
  runtime::Goexit();
}

// Skipped reports whether the test was skipped.
auto T::Skipped(ptr<T> c) -> bool {
  auto lock = std::lock_guard{c->mu};
  return c->skipped;
}

// Helper marks the calling function as a test helper function. A translated program has no call
// sites to skip, so it does nothing.
void T::Helper(ptr<T>) {}

// Cleanup registers a function to be called when the test (or subtest) and all its
// subtests complete. Cleanup functions will be called in last added,
// first called order.
void T::Cleanup(ptr<T> c, fn<func<>()> f) {
  auto lock = std::lock_guard{c->mu};
  c->cleanups.push_back(std::move(f));
}

// Run runs f as a subtest of t called name. It runs f in a separate goroutine
// and blocks until f returns.
// Run reports whether f succeeded.
//
// Run may be called simultaneously from multiple goroutines, but all such calls
// must return before the outer test function for t returns.
auto T::Run(ptr<T> t, std::string name, fn<func<>(ptr<T>)> f) -> func<bool> {
  {
    auto lock = std::lock_guard{t->mu};
    if (t->cleanupStarted) {
      eo::panic("testing: t.Run called during t.Cleanup"s);
    }
    t->hasSub = true;
  }
  auto [testName, ok, _] = t->match->fullName(t, name);
  if (!ok) {
    co_return true;
  }

  auto parent = t;
  // There's no reason to inherit this context from parent. The user's code can't observe the
  // difference between the background context and the one from the parent test.
  t = New<T>();
  t->signal = eo::make_chan<bool>(1);
  std::tie(t->ctx, t->cancelCtx) = context::WithCancel(context::Background());
  t->name = testName;
  t->parent = parent;
  t->level = parent->level + 1;
  t->chatty = parent->chatty;
  t->match = parent->match;

  if (t->chatty != nullptr) {
    t->chatty->Updatef(t->name, fmt::Sprintf("=== RUN   %s\n"s, t->name));
  }

  go([t, f]() -> func<> { co_await tRunner(t, f); });

  if (!co_await *t->signal) {
    // At this point, it is likely that FailNow was called on one of the
    // parent tests by one of the subtests. Continue aborting up the chain.
    runtime::Goexit();
  }

  co_return !t->failed;
}

// The benchmarks, ported from Go 1.26's benchmark.go.

namespace {

  // Go's runtime.MemStats, with the two fields that a benchmark reads: the cumulative count of heap
  // objects allocated, and the cumulative bytes allocated for them. Eo counts the calls of the global
  // operator new and the bytes they request.
  struct memStats {
    uint64_t Mallocs = 0;
    uint64_t TotalAlloc = 0;
  };

  auto readMemStats() -> memStats;

  // benchmarkLock is used to ensure that only one benchmark runs at a time, as Go's does. It is held
  // across the calls of a benchmark function, which may wait, so it is a goroutine's Mutex.
  auto benchmarkLock = sync::Mutex{};

  // The high bits of B.loop.i that poison the fast path of B.Loop.
  constexpr auto loopPoisonTimer = uint64_t{1} << 63;
  constexpr auto loopPoisonMask = uint64_t{1} << 63;

  // maxBenchPredictIters is the maximum iteration count predictN will return.
  constexpr auto maxBenchPredictIters = int64_t{1'000'000'000};

  auto durationOf(std::chrono::nanoseconds d) -> time::Duration {
    return time::Duration{d.count()};
  }

  auto nanoseconds(time::Duration d) -> int64_t {
    return time::Duration::Nanoseconds(d);
  }

  // predictN predicts the number of iterations needed to reach goalns, based on prevIters and prevns,
  // between last+1 and 100*last.
  auto predictN(int64_t goalns, int64_t prevIters, int64_t prevns, int64_t last) -> int64_t {
    if (prevns == 0) {
      // Round up to dodge divide by zero. See https://go.dev/issue/70709.
      prevns = 1;
    }

    // Order of operations matters.
    // For very fast benchmarks, prevIters ~= prevns.
    // If you divide first, you get 0 or 1,
    // which can hide an order of magnitude in execution time.
    // So multiply first, then divide.
    auto n = goalns * prevIters / prevns;
    // Run more iterations than we think we'll need (1.2x).
    n += n / 5;
    // Don't grow too fast in case we had timing errors previously.
    n = std::min(n, 100 * last);
    // Be sure to run at least one more than last time.
    n = std::max(n, last + 1);
    // Don't run more than 1e9 times. (This also keeps n in int range on 32 bit platforms.)
    n = std::min(n, maxBenchPredictIters);
    return n;
  }

  // runN runs a single benchmark for the specified number of iterations.
  auto runN(ptr<B> b, int64_t n) -> func<> {
    co_await benchmarkLock.Lock();
    // The panic or the Goexit of the benchmark function, which goes on once the cleanup functions
    // have run, as Go's deferred call does.
    auto exited = std::exception_ptr{};
    try {
      auto [ctx, cancelCtx] = context::WithCancel(context::Background());
      // Go collects garbage here, so that a benchmark does not pay for the previous one's. Eo has no
      // collector.
      b->N = n;
      b->loop.n = 0;
      b->loop.i = 0;
      b->loop.done = false;
      b->common->ctx = ctx;
      b->common->cancelCtx = cancelCtx;

      b->parallelism = 1;
      B::ResetTimer(b);
      B::StartTimer(b);
      co_await b->benchFunc(b);
      B::StopTimer(b);
      b->previousN = n;
      b->previousDuration = durationOf(b->common->duration);

      if (b->loop.n > 0 && !b->loop.done && !b->common->failed) {
        B::Error(b,
          slice<any>::of({"benchmark function returned without B.Loop() == false (break or return in loop?)"s}));
      }
    } catch (...) {
      exited = std::current_exception();
    }
    auto cleaned = co_await runCleanup(b->common);
    if (cleaned.exited != nullptr) {
      exited = cleaned.exited;
    }
    benchmarkLock.Unlock();
    if (exited != nullptr) {
      rethrow(exited);
    }
  }

  // trimOutput shortens the output from a benchmark, which can be very long.
  void trimOutput(ptr<B> b) {
    // The output is likely to appear multiple times because the benchmark
    // is run multiple times, but at least it will be seen. This is not a big deal
    // because benchmarks rarely print, but just in case, we trim it if it's too long.
    constexpr auto maxNewlines = 10;
    auto& output = b->common->output;
    for (std::size_t nlCount = 0, j = 0; j < output.size(); j++) {
      if (output[j] == '\n') {
        nlCount++;
        if (nlCount >= maxNewlines) {
          output = output.substr(0, j) + "\n\t... [output truncated]\n";
          break;
        }
      }
    }
  }

  // run1 runs the first iteration of benchFunc. It reports whether more
  // iterations of this benchmarks should be run.
  auto run1(ptr<B> b) -> func<bool> {
    if (auto bstate = b->bstate; bstate != nullptr) {
      // Extend maxLen, if needed.
      if (auto n = static_cast<int64_t>(b->common->name.size()) + bstate->extLen + 1; n > bstate->maxLen) {
        bstate->maxLen = n + 8; // Add additional slack to avoid too many jumps in size.
      }
    }
    go([b]() -> func<> {
      // Signal that we're done whether we return normally
      // or by FailNow's runtime.Goexit.
      auto exited = std::exception_ptr{};
      try {
        co_await runN(b, 1);
      } catch (...) {
        exited = std::current_exception();
      }
      co_await (b->common->signal << true);
      if (exited != nullptr) {
        rethrow(exited);
      }
    });
    co_await *b->common->signal;
    auto& c = *b->common;
    if (c.failed) {
      writeStdout(fmt::Sprintf("%s--- FAIL: %s\n%s"s, ""s, c.name, c.output));
      co_return false;
    }
    // Only print the output if we know we are not going to proceed.
    // Otherwise it is printed in processBench.
    auto [finished, hasSub] = [&] {
      auto lock = std::lock_guard{c.mu};
      return std::pair{c.finished, c.hasSub};
    }();
    if (hasSub || finished) {
      auto tag = "BENCH"s;
      if (c.skipped) {
        tag = "SKIP";
      }
      if (c.chatty != nullptr && (!c.output.empty() || finished)) {
        trimOutput(b);
        writeStdout(fmt::Sprintf("%s--- %s: %s\n%s"s, ""s, tag, c.name, c.output));
      }
      co_return false;
    }
    co_return true;
  }

  auto labelsOnce = std::once_flag{};

  // sysinfo.CPUName: the model name of the CPU, from /proc/cpuinfo, or "" if it has none.
  auto cpuName() -> std::string {
    auto [data, err] = os::ReadFile("/proc/cpuinfo"s);
    if (err != nullptr) {
      return ""s;
    }
    for (const auto& line : strings::Split(std::string(data.begin(), data.end()), "\n"s)) {
      auto [key, value, found] = strings::Cut(line, ":"s);
      if (found && strings::TrimSpace(key) == "model name") {
        return strings::TrimSpace(value);
      }
    }
    return ""s;
  }

  // The labels that a benchmark run prints once, before its first benchmark.
  void printLabels(const std::string& importPath) {
#if defined(__linux__)
    writeStdout("goos: linux\n"s);
#elif defined(__APPLE__)
    writeStdout("goos: darwin\n"s);
#endif
#if defined(__x86_64__)
    writeStdout("goarch: amd64\n"s);
#elif defined(__aarch64__)
    writeStdout("goarch: arm64\n"s);
#endif
    if (!importPath.empty()) {
      writeStdout(fmt::Sprintf("pkg: %s\n"s, importPath));
    }
    if (auto cpu = cpuName(); !cpu.empty()) {
      writeStdout(fmt::Sprintf("cpu: %s\n"s, cpu));
    }
  }

  // launch launches the benchmark function. It gradually increases the number
  // of benchmark iterations until the benchmark runs for the requested benchtime.
  // launch is run by the doBench function as a separate goroutine.
  // run1 must have been called on b.
  auto launch(ptr<B> b) -> func<> {
    // Signal that we're done whether we return normally
    // or by FailNow's runtime.Goexit.
    auto exited = std::exception_ptr{};
    try {
      // b.Loop does its own ramp-up logic so we just need to run it once.
      // If b.loop.n is non zero, it means b.Loop has already run.
      if (b->loop.n == 0) {
        // Run the benchmark for at least the specified amount of time.
        if (b->benchTime.n > 0) {
          // We already ran a single iteration in run1.
          // If -benchtime=1x was requested, use that result.
          // See https://golang.org/issue/32051.
          if (b->benchTime.n > 1) {
            co_await runN(b, b->benchTime.n);
          }
        } else {
          auto d = b->benchTime.d;
          for (auto n = int64_t{1}; !b->common->failed && durationOf(b->common->duration) < d && n < 1'000'000'000;) {
            auto last = n;
            // Predict required iterations.
            auto goalns = nanoseconds(d);
            auto prevIters = b->N;
            n = predictN(goalns, prevIters, b->common->duration.count(), last);
            co_await runN(b, n);
          }
        }
      }
      b->result = BenchmarkResult{.N = b->N,
        .T = durationOf(b->common->duration),
        .Bytes = b->bytes,
        .MemAllocs = b->netAllocs,
        .MemBytes = b->netBytes,
        .Extra = b->extra};
    } catch (...) {
      exited = std::current_exception();
    }
    co_await (b->common->signal << true);
    if (exited != nullptr) {
      rethrow(exited);
    }
  }

  auto doBench(ptr<B> b) -> func<BenchmarkResult> {
    go([b]() -> func<> { co_await launch(b); });
    co_await *b->common->signal;
    co_return b->result;
  }

  // run executes the benchmark in a separate goroutine, including all of its
  // subbenchmarks. b must not have subbenchmarks.
  auto run(ptr<B> b) -> func<> {
    std::call_once(labelsOnce, [&] { printLabels(b->importPath); });
    if (b->bstate != nullptr) {
      // Running go test --test.bench
      co_await b->bstate->processBench(b); // Must call doBench.
    } else {
      // Running func Benchmark.
      co_await doBench(b);
    }
  }

  auto mbPerSec(const BenchmarkResult& r) -> double {
    if (auto [v, ok] = eo::map_get_ok(r.Extra, "MB/s"s); ok) {
      return v;
    }
    if (r.Bytes <= 0 || nanoseconds(r.T) <= 0 || r.N <= 0) {
      return 0;
    }
    return (static_cast<double>(r.Bytes) * static_cast<double>(r.N) / 1e6) / time::Duration::Seconds(r.T);
  }

  // prettyPrint formats x with 3 significant figures, after the decimal point if it is below 1000,
  // and the unit.
  auto prettyPrint(double x, const std::string& unit) -> std::string {
    // Print all numbers with 10 places before the decimal point
    // and small numbers with four or five significant figures.
    auto format = std::string{};
    switch (auto y = std::abs(x); 0) {
    default:
      if (y == 0 || y >= 999.95) {
        format = "%10.0f %s";
      } else if (y >= 99.995) {
        format = "%12.1f %s";
      } else if (y >= 9.9995) {
        format = "%13.2f %s";
      } else if (y >= 0.99995) {
        format = "%14.3f %s";
      } else if (y >= 0.099995) {
        format = "%15.4f %s";
      } else if (y >= 0.0099995) {
        format = "%16.5f %s";
      } else if (y >= 0.00099995) {
        format = "%17.6f %s";
      } else {
        format = "%18.7f %s";
      }
    }
    return fmt::Sprintf(format, x, unit);
  }

  auto benchmarkName(const std::string& name, int64_t n) -> std::string {
    if (n != 1) {
      return fmt::Sprintf("%s-%d"s, name, n);
    }
    return name;
  }

  // add simulates running benchmarks in sequence in a single iteration. It is
  // used to give some meaningful results in case func Benchmark is used in
  // combination with Run.
  void add(ptr<B> b, const BenchmarkResult& other) {
    auto& r = b->result;
    // The aggregated BenchmarkResults resemble running all subbenchmarks as
    // in sequence in a single benchmark.
    r.N = 1;
    r.T = time::Duration{nanoseconds(r.T) + BenchmarkResult::NsPerOp(other)};
    if (other.Bytes == 0) {
      // Summing Bytes is meaningless in aggregate if not all subbenchmarks
      // set it.
      b->missingBytes = true;
      r.Bytes = 0;
    }
    if (!b->missingBytes) {
      r.Bytes += other.Bytes;
    }
    r.MemAllocs += static_cast<uint64_t>(BenchmarkResult::AllocsPerOp(other));
    r.MemBytes += static_cast<uint64_t>(BenchmarkResult::AllocedBytesPerOp(other));
  }

  // runBenchmarks runs the benchmarks that match -test.bench, -test.count times each.
  auto runBenchmarks(
    std::string importPath, matchStringFunc matchString, slice<InternalBenchmark> benchmarks) -> func<bool> {
    auto& f = testFlags();
    // If no flag was specified, don't run benchmarks.
    if (f.matchBenchmarks.empty()) {
      co_return true;
    }
    // Eo has no -test.cpu, so the list of GOMAXPROCS values has the one it runs with.
    auto maxprocs = runtime::maxprocs();
    auto bstate = std::make_shared<detail::benchState>();
    bstate->match = newMatcher(matchString, f.matchBenchmarks, "-test.bench", f.skip);
    bstate->extLen = static_cast<int64_t>(benchmarkName(""s, maxprocs).size());
    auto bs = slice<InternalBenchmark>{};
    for (auto Benchmark : benchmarks) {
      if (auto [_eo_name, matched, _eo_partial] = bstate->match->fullName(nullptr, Benchmark.Name); matched) {
        bs = eo::append(bs, {Benchmark});
        auto benchName = benchmarkName(Benchmark.Name, maxprocs);
        if (auto l = static_cast<int64_t>(benchName.size()) + bstate->extLen + 1; l > bstate->maxLen) {
          bstate->maxLen = l;
        }
      }
    }
    auto main = New<B>();
    main->common = New<T>();
    main->common->name = "Main";
    main->common->bench = true;
    main->importPath = importPath;
    main->benchFunc = [bs](ptr<B> b) -> func<> {
      for (auto Benchmark : bs) {
        co_await B::Run(b, Benchmark.Name, Benchmark.F);
      }
    };
    main->benchTime = f.benchTime;
    main->bstate = bstate;
    if (Verbose()) {
      main->common->chatty = std::make_shared<detail::chattyPrinter>();
    }
    co_await runN(main, 1);
    co_return !main->common->failed;
  }

} // namespace

namespace detail {

  auto durationOrCountFlag::String() const -> std::string {
    if (n > 0) {
      return fmt::Sprintf("%dx"s, n);
    }
    return time::Duration::String(d);
  }

  auto durationOrCountFlag::Set(const std::string& s) -> error {
    if (strings::HasSuffix(s, "x"s)) {
      auto [n, err] = strconv::ParseInt(s.substr(0, s.size() - 1), 10, 0);
      if (err != nullptr || n < 0 || (!allowZero && n == 0)) {
        return errors::New("invalid count"s);
      }
      *this = durationOrCountFlag{.n = n};
      return nullptr;
    }
    auto [d, err] = time::ParseDuration(s);
    if (err != nullptr || d < time::Duration{0} || (!allowZero && d == time::Duration{0})) {
      return errors::New("invalid duration"s);
    }
    *this = durationOrCountFlag{.d = d};
    return nullptr;
  }

  // processBench runs bench b for the configured CPU counts and prints the results.
  auto benchState::processBench(ptr<B> b) -> func<> {
    auto& f = testFlags();
    auto procs = runtime::maxprocs();
    for (auto j = uint64_t{0}; j < f.count; j++) {
      auto benchName = benchmarkName(b->common->name, procs);
      auto padded = fmt::Sprintf("%-" + strconv::Itoa(maxLen) + "s\t", benchName);

      // If it's chatty, we've already printed this information.
      if (b->common->chatty == nullptr) {
        writeStdout(padded);
      }
      // Recompute the running time for all but the first iteration.
      if (j > 0) {
        auto next = New<B>();
        next->common = New<T>();
        next->common->signal = eo::make_chan<bool>();
        next->common->name = b->common->name;
        next->common->chatty = b->common->chatty;
        next->common->bench = true;
        next->benchFunc = b->benchFunc;
        next->benchTime = b->benchTime;
        b = next;
        co_await run1(b);
      }
      auto r = co_await doBench(b);
      if (b->common->failed) {
        // The output could be very long here, but probably isn't.
        // We print it all, regardless, because we don't want to trim the reason
        // the benchmark failed.
        writeStdout(fmt::Sprintf("%s--- FAIL: %s\n%s"s, ""s, benchName, b->common->output));
        continue;
      }
      auto results = BenchmarkResult::String(r);
      if (b->common->chatty != nullptr) {
        writeStdout(padded);
      }
      if (f.benchmarkMemory || b->showAllocResult) {
        results += "\t" + BenchmarkResult::MemString(r);
      }
      writeStdout(results + "\n");
      // Unlike with tests, we ignore the -chatty flag and always print output for
      // benchmarks since the output generation time will skew the results.
      if (!b->common->output.empty()) {
        trimOutput(b);
        writeStdout(fmt::Sprintf("%s--- BENCH: %s\n%s"s, ""s, benchName, b->common->output));
      }
    }
  }

} // namespace detail

// StartTimer starts timing a test. This function is called automatically
// before a benchmark starts, but it can also be used to resume timing after
// a call to [B.StopTimer].
void B::StartTimer(ptr<B> b) {
  if (!b->timerOn) {
    auto ms = readMemStats();
    b->startAllocs = ms.Mallocs;
    b->startBytes = ms.TotalAlloc;
    b->common->start = highPrecisionTimeNow();
    b->timerOn = true;
    b->loop.i &= ~loopPoisonTimer;
  }
}

// StopTimer stops timing a test. This can be used to pause the timer
// while performing steps that you don't want to measure.
void B::StopTimer(ptr<B> b) {
  if (b->timerOn) {
    b->common->duration += highPrecisionTimeSince(b->common->start);
    auto ms = readMemStats();
    b->netAllocs += ms.Mallocs - b->startAllocs;
    b->netBytes += ms.TotalAlloc - b->startBytes;
    b->timerOn = false;
    // If we hit B.Loop with the timer stopped, fail.
    b->loop.i |= loopPoisonTimer;
  }
}

// ResetTimer zeroes the elapsed benchmark time and memory allocation counters
// and deletes user-reported metrics.
// It does not affect whether the timer is running.
void B::ResetTimer(ptr<B> b) {
  if (b->extra == nullptr) {
    // Allocate the extra map before reading memory stats.
    // Pre-size it to make more allocation unlikely.
    b->extra = eo::make_map<std::string, double>(16);
  } else {
    eo::clear(b->extra);
  }
  if (b->timerOn) {
    auto ms = readMemStats();
    b->startAllocs = ms.Mallocs;
    b->startBytes = ms.TotalAlloc;
    b->common->start = highPrecisionTimeNow();
  }
  b->common->duration = {};
  b->netAllocs = 0;
  b->netBytes = 0;
}

// SetBytes records the number of bytes processed in a single operation.
// If this is called, the benchmark will report ns/op and MB/s.
void B::SetBytes(ptr<B> b, int64_t n) {
  b->bytes = n;
}

// ReportAllocs enables malloc statistics for this benchmark.
// It is equivalent to setting -test.benchmem, but it only affects the
// benchmark function that calls ReportAllocs.
void B::ReportAllocs(ptr<B> b) {
  b->showAllocResult = true;
}

// Elapsed returns the measured elapsed time of the benchmark.
// The duration reported by Elapsed matches the one measured by
// [B.StartTimer], [B.StopTimer], and [B.ResetTimer].
auto B::Elapsed(ptr<B> b) -> time::Duration {
  auto d = b->common->duration;
  if (b->timerOn) {
    d += highPrecisionTimeSince(b->common->start);
  }
  return durationOf(d);
}

// ReportMetric adds "n unit" to the reported benchmark results.
// If the metric is per-iteration, the caller should divide by b.N,
// and by convention units should end in "/op".
// ReportMetric overrides any previously reported value for the same unit.
// ReportMetric panics if unit is the empty string or if unit contains
// any whitespace.
// If unit is a unit normally reported by the benchmark framework itself
// (such as "allocs/op"), ReportMetric will override that metric.
// Setting "ns/op" to 0 will suppress that built-in metric.
void B::ReportMetric(ptr<B> b, double n, std::string unit) {
  if (unit.empty()) {
    eo::panic("metric unit must not be empty"s);
  }
  for (auto [_eo_range_key, r] : eo::range(unit)) {
    if (unicode::IsSpace(r)) {
      eo::panic("metric unit must not contain whitespace"s);
    }
  }
  eo::map_entry(b->extra, unit) = n;
}

namespace {

  // stopOrScaleBLoop checks the elapsed time against the target, and scales b.loop.n up.
  auto stopOrScaleBLoop(ptr<B> b) -> bool {
    auto t = B::Elapsed(b);
    if (t >= b->benchTime.d) {
      // We've reached the target
      return false;
    }
    // Loop scaling
    auto goalns = nanoseconds(b->benchTime.d);
    auto prevIters = static_cast<int64_t>(b->loop.n);
    b->loop.n = static_cast<uint64_t>(predictN(goalns, prevIters, nanoseconds(t), prevIters));
    if ((b->loop.n & loopPoisonMask) != 0) {
      // The iteration count should never get this high, but if it did we'd be
      // in big trouble.
      eo::panic("loop iteration target overflow"s);
    }
    // predictN may have capped the number of iterations; make sure to
    // terminate if we've already hit that cap.
    return static_cast<uint64_t>(prevIters) < b->loop.n;
  }

  auto loopSlowPath(ptr<B> b) -> bool {
    // Consistency checks
    if (!b->timerOn) {
      // Make sure B.Loop is called with the timer on.
      B::Fatal(b, slice<any>::of({"B.Loop called with timer stopped"s}));
    }
    if ((b->loop.i & loopPoisonMask) != 0) {
      eo::panic(fmt::Sprintf("unknown loop stop condition: %#x"s, b->loop.i));
    }

    if (b->loop.n == 0) {
      // It's the first call to b.Loop() in the benchmark function.
      if (b->benchTime.n > 0) {
        // Fixed iteration count.
        b->loop.n = static_cast<uint64_t>(b->benchTime.n);
      } else {
        // Initialize target to 1 to kick start loop scaling.
        b->loop.n = 1;
      }
      // Within a b.Loop loop, we don't use b.N (to avoid confusion).
      b->N = 0;
      B::ResetTimer(b);

      // Start the next iteration.
      b->loop.i++;
      return true;
    }

    // Should we keep iterating?
    auto more = false;
    if (b->benchTime.n > 0) {
      // The iteration count is fixed, so we should have run this many and now
      // be done.
      if (b->loop.i != static_cast<uint64_t>(b->benchTime.n)) {
        // We shouldn't be able to reach the slow path in this case.
        eo::panic(fmt::Sprintf("iteration count %d < fixed target %d"s, b->loop.i, b->benchTime.n));
      }
      more = false;
    } else {
      // Handle fixed time case
      more = stopOrScaleBLoop(b);
    }
    if (!more) {
      B::StopTimer(b);
      // Commit iteration count
      b->N = static_cast<int64_t>(b->loop.n);
      b->loop.done = true;
      return false;
    }
    // Start the next iteration.
    b->loop.i++;
    return true;
  }

} // namespace

// Loop returns true as long as the benchmark should continue running.
//
// A typical benchmark is structured like:
//
//	func Benchmark(b *testing.B) {
//		... setup ...
//		for b.Loop() {
//			... code to measure ...
//		}
//		... cleanup ...
//	}
//
// Loop resets the benchmark timer the first time it is called in a benchmark,
// so any setup performed prior to starting the benchmark loop does not count
// toward the benchmark measurement. Likewise, when it returns false, it stops
// the timer so cleanup code is not measured.
//
// Go keeps the arguments and results of the calls in the loop alive, so that the compiler cannot
// optimize them away. Eo does not.
auto B::Loop(ptr<B> b) -> bool {
  // This is written such that the fast path is as fast as possible and can be
  // inlined.
  if (b->loop.i < b->loop.n) {
    b->loop.i++;
    return true;
  }
  return loopSlowPath(b);
}

// Run benchmarks f as a subbenchmark with the given name. It reports
// whether there were any failures.
//
// A subbenchmark is like any other benchmark. A benchmark that calls Run at
// least once will not be measured itself and will be called once with N=1.
auto B::Run(ptr<B> b, std::string name, fn<func<>(ptr<B>)> f) -> func<bool> {
  // Since b has subbenchmarks, we will no longer run it as a benchmark itself.
  // Release the lock and acquire it on exit to ensure locks stay paired.
  {
    auto lock = std::lock_guard{b->common->mu};
    b->common->hasSub = true;
  }
  benchmarkLock.Unlock();

  auto benchName = b->common->name;
  auto ok = true;
  auto partial = false;
  if (b->bstate != nullptr) {
    std::tie(benchName, ok, partial) = b->bstate->match->fullName(b->common, name);
  }
  if (!ok) {
    co_await benchmarkLock.Lock();
    co_return true;
  }
  auto sub = New<B>();
  sub->common = New<T>();
  sub->common->signal = eo::make_chan<bool>();
  sub->common->name = benchName;
  sub->common->parent = b->common;
  sub->common->level = b->common->level + 1;
  sub->common->chatty = b->common->chatty;
  sub->common->bench = true;
  sub->importPath = b->importPath;
  sub->benchFunc = f;
  sub->benchTime = b->benchTime;
  sub->bstate = b->bstate;
  if (partial) {
    // Partial name match, like -bench=X/Y matching BenchmarkX.
    // Only process sub-benchmarks, if any.
    sub->common->hasSub = true;
  }

  if (b->common->chatty != nullptr) {
    std::call_once(labelsOnce, [&] { printLabels(b->importPath); });
    writeStdout(benchName + "\n");
  }

  if (co_await run1(sub)) {
    co_await run(sub);
  }
  add(b, sub->result);
  co_await benchmarkLock.Lock();
  co_return !sub->common->failed;
}

// NsPerOp returns the "ns/op" metric.
auto BenchmarkResult::NsPerOp(BenchmarkResult r) -> int64_t {
  if (auto [v, ok] = eo::map_get_ok(r.Extra, "ns/op"s); ok) {
    return static_cast<int64_t>(v);
  }
  if (r.N <= 0) {
    return 0;
  }
  return nanoseconds(r.T) / r.N;
}

// AllocsPerOp returns the "allocs/op" metric,
// which is calculated as r.MemAllocs / r.N.
auto BenchmarkResult::AllocsPerOp(BenchmarkResult r) -> int64_t {
  if (auto [v, ok] = eo::map_get_ok(r.Extra, "allocs/op"s); ok) {
    return static_cast<int64_t>(v);
  }
  if (r.N <= 0) {
    return 0;
  }
  return static_cast<int64_t>(r.MemAllocs) / r.N;
}

// AllocedBytesPerOp returns the "B/op" metric,
// which is calculated as r.MemBytes / r.N.
auto BenchmarkResult::AllocedBytesPerOp(BenchmarkResult r) -> int64_t {
  if (auto [v, ok] = eo::map_get_ok(r.Extra, "B/op"s); ok) {
    return static_cast<int64_t>(v);
  }
  if (r.N <= 0) {
    return 0;
  }
  return static_cast<int64_t>(r.MemBytes) / r.N;
}

// String returns a summary of the benchmark results.
// It follows the benchmark result line format from
// https://golang.org/design/14313-benchmark-format, not including the
// benchmark name.
// Extra metrics override built-in metrics of the same name.
// String does not include allocs/op or B/op, since those are reported
// by [BenchmarkResult.MemString].
auto BenchmarkResult::String(BenchmarkResult r) -> std::string {
  auto buf = fmt::Sprintf("%8d"s, r.N);

  // Get ns/op as a float.
  auto [ns, ok] = eo::map_get_ok(r.Extra, "ns/op"s);
  if (!ok) {
    ns = static_cast<double>(nanoseconds(r.T)) / static_cast<double>(r.N);
  }
  if (ns != 0) {
    buf += '\t';
    buf += prettyPrint(ns, "ns/op"s);
  }

  if (auto mbs = mbPerSec(r); mbs != 0) {
    buf += fmt::Sprintf("\t%7.2f MB/s"s, mbs);
  }

  // Print extra metrics that aren't represented in the standard
  // metrics.
  auto extraKeys = std::vector<std::string>{};
  for (auto [k, _eo_range_value] : eo::range(r.Extra)) {
    if (k == "ns/op" || k == "MB/s" || k == "B/op" || k == "allocs/op") {
      // Built-in metrics reported elsewhere.
      continue;
    }
    extraKeys.push_back(k);
  }
  std::sort(extraKeys.begin(), extraKeys.end());
  for (const auto& k : extraKeys) {
    buf += '\t';
    buf += prettyPrint(eo::map_get(r.Extra, k), k);
  }
  return buf;
}

// MemString returns r.AllocedBytesPerOp and r.AllocsPerOp in the same format as 'go test'.
auto BenchmarkResult::MemString(BenchmarkResult r) -> std::string {
  return fmt::Sprintf("%8d B/op\t%8d allocs/op"s, AllocedBytesPerOp(r), AllocsPerOp(r));
}

// MainStart is meant for use by tests generated by 'go test'.
auto MainStart(slice<InternalTest> tests, slice<InternalBenchmark> benchmarks) -> ptr<M> {
  return New<M>(M{.matchString = defaultMatchString, .tests = tests, .benchmarks = benchmarks});
}

// Main is an internal function, part of the implementation of the "go test" command.
auto Main(matchStringFunc matchString,
  slice<InternalTest> tests,
  slice<InternalBenchmark> benchmarks,
  std::nullptr_t) -> func<> {
  auto m = New<M>(M{.matchString = matchString, .tests = tests, .benchmarks = benchmarks});
  os::Exit(int(co_await M::Run(m)));
}

// Verbose reports whether the -test.v flag is set.
auto Verbose() -> bool {
  if (!testFlags().parsed) {
    eo::panic("testing: Verbose called before Parse"s);
  }
  return testFlags().chatty;
}

// Run runs the tests. It returns an exit code to pass to os.Exit.
// The exit code is zero when all tests pass, and non-zero for any kind
// of failure.
auto M::Run(ptr<M> m) -> func<int64_t> {
  // Count the number of calls to m.Run.
  m->numRun++;

  if (!testFlags().parsed) {
    parseFlags();
  }

  auto [testRan, testOk] = co_await runTests(m->matchString, m->tests);
  if (!testRan && testFlags().matchBenchmarks.empty()) {
    std::fputs("testing: warning: no tests to run\n", stderr);
  }
  auto anyFailed = !testOk;
  if (!anyFailed) {
    anyFailed = !co_await runBenchmarks(testdeps::ImportPath, m->matchString, m->benchmarks);
  }
  if (anyFailed) {
    writeStdout("FAIL\n");
    m->exitCode = 1;
    co_return m->exitCode;
  }

  m->exitCode = 0;
  writeStdout("PASS\n");
  co_return m->exitCode;
}

} // namespace eo::testing

// The memory statistics of the benchmarks: the global operator new, replaced so that it counts its
// calls and the bytes they request, in shards that keep the threads of goroutines from contending
// for one counter. A sanitizer replaces operator new itself, so a build with one keeps the
// sanitizer's and counts with its allocation hook instead, which also sees malloc.
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#  define EO_TESTING_COUNT_ALLOCS 0
#elif defined(__has_feature)
#  if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer) || __has_feature(memory_sanitizer)
#    define EO_TESTING_COUNT_ALLOCS 0
#  endif
#endif
#ifndef EO_TESTING_COUNT_ALLOCS
#  define EO_TESTING_COUNT_ALLOCS 1
#endif

namespace {

struct alignas(64) allocShard {
  std::atomic<uint64_t> mallocs{0};
  std::atomic<uint64_t> bytes{0};
};

constexpr auto allocShardCount = 64U;
constinit allocShard allocShards[allocShardCount];
constinit std::atomic<uint32_t> nextAllocShard{0};
constinit thread_local uint32_t allocShardIndex = allocShardCount;

[[maybe_unused]] void countAlloc(std::size_t size) noexcept {
  if (allocShardIndex == allocShardCount) {
    allocShardIndex = nextAllocShard.fetch_add(1, std::memory_order_relaxed) % allocShardCount;
  }
  auto& shard = allocShards[allocShardIndex];
  shard.mallocs.fetch_add(1, std::memory_order_relaxed);
  shard.bytes.fetch_add(size, std::memory_order_relaxed);
}

} // namespace

namespace eo::testing {
namespace {

  auto readMemStats() -> memStats {
    auto ms = memStats{};
    for (auto& shard : allocShards) {
      ms.Mallocs += shard.mallocs.load(std::memory_order_relaxed);
      ms.TotalAlloc += shard.bytes.load(std::memory_order_relaxed);
    }
    return ms;
  }

} // namespace
} // namespace eo::testing

#if !EO_TESTING_COUNT_ALLOCS

extern "C" auto __sanitizer_install_malloc_and_free_hooks(void (*malloc_hook)(const volatile void*, std::size_t),
  void (*free_hook)(const volatile void*)) -> int;

namespace {

[[maybe_unused]] const auto installedAllocHook = __sanitizer_install_malloc_and_free_hooks(
  [](const volatile void*, std::size_t size) { countAlloc(size); }, [](const volatile void*) {});

} // namespace

#else

namespace {

auto allocate(std::size_t size) -> void* {
  if (size == 0) {
    size = 1;
  }
  for (;;) {
    if (auto* p = std::malloc(size)) {
      countAlloc(size);
      return p;
    }
    auto handler = std::get_new_handler();
    if (handler == nullptr) {
      throw std::bad_alloc{};
    }
    handler();
  }
}

auto allocateAligned(std::size_t size, std::align_val_t align) -> void* {
  auto alignment = std::max(static_cast<std::size_t>(align), sizeof(void*));
  if (size == 0) {
    size = 1;
  }
  for (;;) {
    void* p = nullptr;
    if (posix_memalign(&p, alignment, size) == 0) {
      countAlloc(size);
      return p;
    }
    auto handler = std::get_new_handler();
    if (handler == nullptr) {
      throw std::bad_alloc{};
    }
    handler();
  }
}

} // namespace

auto operator new(std::size_t size) -> void* {
  return allocate(size);
}

auto operator new[](std::size_t size) -> void* {
  return allocate(size);
}

auto operator new(std::size_t size, const std::nothrow_t&) noexcept -> void* {
  try {
    return allocate(size);
  } catch (...) {
    return nullptr;
  }
}

auto operator new[](std::size_t size, const std::nothrow_t&) noexcept -> void* {
  try {
    return allocate(size);
  } catch (...) {
    return nullptr;
  }
}

auto operator new(std::size_t size, std::align_val_t align) -> void* {
  return allocateAligned(size, align);
}

auto operator new[](std::size_t size, std::align_val_t align) -> void* {
  return allocateAligned(size, align);
}

auto operator new(std::size_t size, std::align_val_t align, const std::nothrow_t&) noexcept -> void* {
  try {
    return allocateAligned(size, align);
  } catch (...) {
    return nullptr;
  }
}

auto operator new[](std::size_t size, std::align_val_t align, const std::nothrow_t&) noexcept -> void* {
  try {
    return allocateAligned(size, align);
  } catch (...) {
    return nullptr;
  }
}

void operator delete(void* p) noexcept {
  std::free(p);
}

void operator delete[](void* p) noexcept {
  std::free(p);
}

void operator delete(void* p, std::size_t) noexcept {
  std::free(p);
}

void operator delete[](void* p, std::size_t) noexcept {
  std::free(p);
}

void operator delete(void* p, std::align_val_t) noexcept {
  std::free(p);
}

void operator delete[](void* p, std::align_val_t) noexcept {
  std::free(p);
}

void operator delete(void* p, std::size_t, std::align_val_t) noexcept {
  std::free(p);
}

void operator delete[](void* p, std::size_t, std::align_val_t) noexcept {
  std::free(p);
}

void operator delete(void* p, const std::nothrow_t&) noexcept {
  std::free(p);
}

void operator delete[](void* p, const std::nothrow_t&) noexcept {
  std::free(p);
}

void operator delete(void* p, std::align_val_t, const std::nothrow_t&) noexcept {
  std::free(p);
}

void operator delete[](void* p, std::align_val_t, const std::nothrow_t&) noexcept {
  std::free(p);
}

#endif
