// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
// Go's testing package, in part, ported from Go 1.26's testing.go and match.go. Parallel tests,
// benchmarks, fuzzing, examples, the race detector, timeouts, and the flags other than -test.v,
// -test.run, and -test.skip are left out.
#include <eo/errors.h>
#include <eo/os.h>
#include <eo/regexp.h>
#include <eo/strconv.h>
#include <eo/strings.h>
#include <eo/testing.h>
#include <eo/utf8.h>

#include <cstdio>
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
  };

  auto testFlags() -> flags& {
    static auto f = flags{};
    return f;
  }

  [[noreturn]] void usage(const std::string& message, int64_t code = 2) {
    std::fputs(message.c_str(), stderr);
    std::fputs("usage: test binary [-test.v] [-test.run regexp] [-test.skip regexp]\n", stderr);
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
      if (name == "test.v") {
        if (!hasValue) {
          f.chatty = true;
          continue;
        }
        auto [v, err] = strconv::ParseBool(value);
        if (err != nullptr) {
          usage("invalid boolean value \"" + value + "\" for -" + name + ": parse error\n");
        }
        f.chatty = v;
        continue;
      }
      // Go's flag package prints the usage for -h and -help, which are not defined, and exits with
      // status 0.
      if (name == "h" || name == "help") {
        usage(""s, 0);
      }
      if (name != "test.run" && name != "test.skip") {
        usage("flag provided but not defined: -" + name + "\n");
      }
      if (!hasValue) {
        if (i + 1 >= eo::len(args)) {
          usage("flag needs an argument: -" + name + "\n");
        }
        value = eo::at(args, ++i);
      }
      (name == "test.run" ? f.match : f.skip) = value;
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
      c.chatty->Printf(c.name, indent + b);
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

  // runTests runs the tests of the binary, in a root T.
  auto runTests(matchStringFunc matchString, slice<InternalTest> tests) -> func<std::tuple<bool, bool>> {
    auto ok = true;
    auto t = New<T>();
    t->signal = eo::make_chan<bool>(1);
    std::tie(t->ctx, t->cancelCtx) = context::WithCancel(context::Background());
    t->match = std::make_shared<detail::matcher>();
    t->match->matchFunc = matchString;
    auto& f = testFlags();
    if (!f.match.empty()) {
      t->match->filter = detail::splitRegexp(f.match);
      if (auto err = t->match->filter.verify("-test.run", matchString); err != nullptr) {
        std::fputs(fmt::Sprintf("testing: invalid regexp for %s\n"s, err).c_str(), stderr);
        os::Exit(1);
      }
    }
    if (!f.skip.empty()) {
      t->match->skip = detail::splitRegexp(f.skip);
      if (auto err = t->match->skip.verify("-test.skip", matchString); err != nullptr) {
        std::fputs(fmt::Sprintf("testing: invalid regexp for %v\n"s, err).c_str(), stderr);
        os::Exit(1);
      }
    } else {
      t->match->skip.alternation = true; // always false
    }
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
    co_return std::tuple<bool, bool>{t->ran, ok};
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

// MainStart is meant for use by tests generated by 'go test'.
auto MainStart(slice<InternalTest> tests) -> ptr<M> {
  return New<M>(M{.matchString = defaultMatchString, .tests = tests});
}

// Main is an internal function, part of the implementation of the "go test" command.
auto Main(matchStringFunc matchString, slice<InternalTest> tests, std::nullptr_t, std::nullptr_t) -> func<> {
  auto m = New<M>(M{.matchString = matchString, .tests = tests});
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
  if (!testRan) {
    std::fputs("testing: warning: no tests to run\n", stderr);
  }
  if (!testOk) {
    writeStdout("FAIL\n");
    m->exitCode = 1;
    co_return m->exitCode;
  }

  m->exitCode = 0;
  writeStdout("PASS\n");
  co_return m->exitCode;
}

} // namespace eo::testing
