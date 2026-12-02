// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
// Go's log package, ported from Go 1.26's log/log.go and log/internal/internal.go. Go's int is
// int64_t, and each function keeps Go's name and order of operations. The Logger's mutex is locked
// with BlockingLock: its critical sections only assign the writer or call its Write, which is not a
// coroutine, so they never suspend (see "Locks that never suspend" in docs/TRANSLATION_RULES.md).
#include <eo/fmt.h>
#include <eo/log.h>
#include <eo/os.h>
#include <eo/runtime/callers.h>
#include <eo/time.h>

#include <array>
#include <utility>

namespace eo::log {

namespace {

  // Runs f when the scope ends, also by a panic, as a Go deferred call does.
  template<typename F>
  struct scope_exit {
    F f;

    ~scope_exit() {
      f();
    }
  };

  template<typename F>
  scope_exit(F) -> scope_exit<F>;

  // Go's std, the standard logger, which C++ cannot name std. It is made on first use, after every
  // static initializer has run, as Go makes it in the package's initialization.
  auto stdLogger() -> const ptr<Logger>& {
    static const auto l = New(io::Writer(os::Stderr), "", LstdFlags);
    return l;
  }

  // Cheap integer to fixed-width decimal ASCII. Give a negative width to avoid zero-padding.
  void itoa(slice<uint8_t>& buf, int64_t i, int64_t wid) {
    // Assemble decimal in reverse order.
    auto b = std::array<uint8_t, 20>{};
    auto bp = int64_t{19};
    while (i >= 10 || wid > 1) {
      wid--;
      auto q = i / 10;
      eo::at(b, bp) = uint8_t('0' + i - q * 10);
      bp--;
      i = q;
    }
    // i < 10
    eo::at(b, bp) = uint8_t('0' + i);
    for (auto k = bp; k < 20; k++) {
      buf = eo::append(buf, {eo::at(b, k)});
    }
  }

  // formatHeader writes log header to buf in following order:
  //   - l.prefix (if it's not blank and Lmsgprefix is unset),
  //   - date and/or time (if corresponding flags are provided),
  //   - file and line number (if corresponding flags are provided),
  //   - l.prefix (if it's not blank and Lmsgprefix is set).
  void formatHeader(
    slice<uint8_t>& buf, time::Time t, const std::string& prefix, int64_t flag, std::string file, int64_t line) {
    if ((flag & Lmsgprefix) == 0) {
      buf = eo::append_slice(buf, prefix);
    }
    if ((flag & (Ldate | Ltime | Lmicroseconds)) != 0) {
      if ((flag & LUTC) != 0) {
        t = time::Time::UTC(t);
      }
      if ((flag & Ldate) != 0) {
        auto [year, month, day] = time::Time::Date(t);
        itoa(buf, year, 4);
        buf = eo::append(buf, {'/'});
        itoa(buf, int64_t(month), 2);
        buf = eo::append(buf, {'/'});
        itoa(buf, day, 2);
        buf = eo::append(buf, {' '});
      }
      if ((flag & (Ltime | Lmicroseconds)) != 0) {
        auto [hour, min, sec] = time::Time::Clock(t);
        itoa(buf, hour, 2);
        buf = eo::append(buf, {':'});
        itoa(buf, min, 2);
        buf = eo::append(buf, {':'});
        itoa(buf, sec, 2);
        if ((flag & Lmicroseconds) != 0) {
          buf = eo::append(buf, {'.'});
          itoa(buf, time::Time::Nanosecond(t) / 1000, 6);
        }
        buf = eo::append(buf, {' '});
      }
    }
    if ((flag & (Lshortfile | Llongfile)) != 0) {
      if ((flag & Lshortfile) != 0) {
        auto short_ = file;
        for (auto i = eo::len(file) - 1; i > 0; i--) {
          if (eo::at(file, i) == '/') {
            short_ = eo::substr(file, i + 1);
            break;
          }
        }
        file = short_;
      }
      buf = eo::append_slice(buf, file);
      buf = eo::append(buf, {':'});
      itoa(buf, line, -1);
      buf = eo::append_slice(buf, std::string{": "});
    }
    if ((flag & Lmsgprefix) != 0) {
      buf = eo::append_slice(buf, prefix);
    }
  }

  // Go's bufferPool, of *[]byte.
  auto bufferPool() -> sync::Pool& {
    static auto pool = sync::Pool{.New = []() -> any { return eo::New<slice<uint8_t>>(); }};
    return pool;
  }

  auto getBuffer() -> ptr<slice<uint8_t>> {
    auto p = eo::type_assert<ptr<slice<uint8_t>>>(bufferPool().Get());
    *p = eo::subslice(*p, 0, 0);
    return p;
  }

  void putBuffer(ptr<slice<uint8_t>> p) {
    // Proper usage of a sync.Pool requires each entry to have approximately
    // the same memory cost. To obtain this property when the stored type
    // contains a variably-sized buffer, we add a hard limit on the maximum buffer
    // to place back in the pool.
    //
    // See https://go.dev/issue/23199
    if (eo::cap(*p) > (64 << 10)) {
      *p = nullptr;
    }
    bufferPool().Put(p);
  }

  auto appendString(std::string s) -> fn<slice<uint8_t>(slice<uint8_t>)> {
    return [s = std::move(s)](slice<uint8_t> b) -> slice<uint8_t> { return eo::append_slice(b, s); };
  }

  auto appendPrint(slice<any> v) -> fn<slice<uint8_t>(slice<uint8_t>)> {
    return [v = std::move(v)](
             slice<uint8_t> b) -> slice<uint8_t> { return eo::append_slice(b, eo::detail::sprint_slice(false, v)); };
  }

  auto appendPrintf(std::string format, slice<any> v) -> fn<slice<uint8_t>(slice<uint8_t>)> {
    return [format = std::move(format), v = std::move(v)](
             slice<uint8_t> b) -> slice<uint8_t> { return eo::append_slice(b, eo::detail::sprintf_slice(format, v)); };
  }

  auto appendPrintln(slice<any> v) -> fn<slice<uint8_t>(slice<uint8_t>)> {
    return [v = std::move(v)](
             slice<uint8_t> b) -> slice<uint8_t> { return eo::append_slice(b, eo::detail::sprint_slice(true, v)); };
  }

} // namespace

// New creates a new Logger. The out variable sets the destination to which log data will be
// written. The prefix appears at the beginning of each generated log line, or after the log header
// if the Lmsgprefix flag is provided. The flag argument defines the logging properties.
auto New(io::Writer out, std::string prefix, int64_t flag) -> ptr<Logger> {
  auto l = eo::New<Logger>();
  Logger::SetOutput(l, std::move(out));
  Logger::SetPrefix(l, std::move(prefix));
  Logger::SetFlags(l, flag);
  return l;
}

// SetOutput sets the output destination for the logger.
void Logger::SetOutput(ptr<Logger> l, io::Writer w) {
  l->outMu.BlockingLock();
  auto unlock = scope_exit{[&] { l->outMu.Unlock(); }};
  l->out = w;
  l->isDiscard.Store(w == io::Discard);
}

// Default returns the standard logger used by the package-level output functions.
auto Default() -> ptr<Logger> {
  return stdLogger();
}

// Output writes the output for a logging event. The string s contains the text to print after the
// prefix specified by the flags of the Logger. A newline is appended if the last character of s is
// not already a newline. Calldepth is used to recover the PC and is provided for generality,
// although at the moment on all pre-defined paths it will be 2.
auto Logger::Output(ptr<Logger> l, int64_t calldepth, std::string s) -> error {
  return Logger::output(l, 0, calldepth + 1, appendString(std::move(s))); // +1 for this frame.
}

// output can take either a calldepth or a pc to get source line information. It uses the pc if it
// is non-zero.
auto Logger::output(
  ptr<Logger> l, uintptr_t pc, int64_t calldepth, fn<slice<uint8_t>(slice<uint8_t>)> appendOutput) -> error {
  if (l->isDiscard.Load()) {
    return nullptr;
  }

  auto now = time::Now(); // get this early.

  // Load prefix and flag once so that their value is consistent within
  // this call regardless of any concurrent changes to their value.
  auto prefix = Logger::Prefix(l);
  auto flag = Logger::Flags(l);

  std::string file{};
  int64_t line{};
  if ((flag & (Lshortfile | Llongfile)) != 0) {
    if (pc == 0) {
      bool ok{};
      std::tie(std::ignore, file, line, ok) = runtime::Caller(calldepth);
      if (!ok) {
        file = "???";
        line = 0;
      }
    } else {
      auto fs = runtime::CallersFrames(slice<uintptr_t>::of({pc}));
      auto f = std::get<0>(runtime::Frames::Next(fs));
      file = f.File;
      if (file == "") {
        file = "???";
      }
      line = f.Line;
    }
  }

  auto buf = getBuffer();
  auto put = scope_exit{[&] { putBuffer(buf); }};
  formatHeader(*buf, now, prefix, flag, file, line);
  *buf = appendOutput(*buf);
  if (eo::len(*buf) == 0 || eo::at(*buf, eo::len(*buf) - 1) != '\n') {
    *buf = eo::append(*buf, {'\n'});
  }

  l->outMu.BlockingLock();
  auto unlock = scope_exit{[&] { l->outMu.Unlock(); }};
  auto err = std::get<1>(l->out.Write(*buf));
  return err;
}

// Print calls l.Output to print to the logger. Arguments are handled in the manner of fmt.Print.
void Logger::Print(ptr<Logger> l, slice<any> v) {
  Logger::output(l, 0, 2, appendPrint(std::move(v)));
}

// Printf calls l.Output to print to the logger. Arguments are handled in the manner of fmt.Printf.
void Logger::Printf(ptr<Logger> l, std::string format, slice<any> v) {
  Logger::output(l, 0, 2, appendPrintf(std::move(format), std::move(v)));
}

// Println calls l.Output to print to the logger. Arguments are handled in the manner of
// fmt.Println.
void Logger::Println(ptr<Logger> l, slice<any> v) {
  Logger::output(l, 0, 2, appendPrintln(std::move(v)));
}

// Fatal is equivalent to l.Print() followed by a call to os.Exit(1).
void Logger::Fatal(ptr<Logger> l, slice<any> v) {
  Logger::output(l, 0, 2, appendPrint(std::move(v)));
  os::Exit(1);
}

// Fatalf is equivalent to l.Printf() followed by a call to os.Exit(1).
void Logger::Fatalf(ptr<Logger> l, std::string format, slice<any> v) {
  Logger::output(l, 0, 2, appendPrintf(std::move(format), std::move(v)));
  os::Exit(1);
}

// Fatalln is equivalent to l.Println() followed by a call to os.Exit(1).
void Logger::Fatalln(ptr<Logger> l, slice<any> v) {
  Logger::output(l, 0, 2, appendPrintln(std::move(v)));
  os::Exit(1);
}

// Panic is equivalent to l.Print() followed by a call to panic().
void Logger::Panic(ptr<Logger> l, slice<any> v) {
  auto s = eo::detail::sprint_slice(false, v);
  Logger::output(l, 0, 2, appendString(s));
  panic(s);
}

// Panicf is equivalent to l.Printf() followed by a call to panic().
void Logger::Panicf(ptr<Logger> l, std::string format, slice<any> v) {
  auto s = eo::detail::sprintf_slice(format, v);
  Logger::output(l, 0, 2, appendString(s));
  panic(s);
}

// Panicln is equivalent to l.Println() followed by a call to panic().
void Logger::Panicln(ptr<Logger> l, slice<any> v) {
  auto s = eo::detail::sprint_slice(true, v);
  Logger::output(l, 0, 2, appendString(s));
  panic(s);
}

// Flags returns the output flags for the logger. The flag bits are Ldate, Ltime, and so on.
auto Logger::Flags(ptr<Logger> l) -> int64_t {
  return int64_t(l->flag.Load());
}

// SetFlags sets the output flags for the logger. The flag bits are Ldate, Ltime, and so on.
void Logger::SetFlags(ptr<Logger> l, int64_t flag) {
  l->flag.Store(int32_t(flag));
}

// Prefix returns the output prefix for the logger.
auto Logger::Prefix(ptr<Logger> l) -> std::string {
  if (auto p = l->prefix.Load(); p != nullptr) {
    return *p;
  }
  return "";
}

// SetPrefix sets the output prefix for the logger.
void Logger::SetPrefix(ptr<Logger> l, std::string prefix) {
  l->prefix.Store(eo::New<std::string>(std::move(prefix)));
}

// Writer returns the output destination for the logger.
auto Logger::Writer(ptr<Logger> l) -> io::Writer {
  l->outMu.BlockingLock();
  auto unlock = scope_exit{[&] { l->outMu.Unlock(); }};
  return l->out;
}

// SetOutput sets the output destination for the standard logger.
void SetOutput(io::Writer w) {
  Logger::SetOutput(stdLogger(), std::move(w));
}

// Flags returns the output flags for the standard logger.
auto Flags() -> int64_t {
  return Logger::Flags(stdLogger());
}

// SetFlags sets the output flags for the standard logger.
void SetFlags(int64_t flag) {
  Logger::SetFlags(stdLogger(), flag);
}

// Prefix returns the output prefix for the standard logger.
auto Prefix() -> std::string {
  return Logger::Prefix(stdLogger());
}

// SetPrefix sets the output prefix for the standard logger.
void SetPrefix(std::string prefix) {
  Logger::SetPrefix(stdLogger(), std::move(prefix));
}

// Writer returns the output destination for the standard logger.
auto Writer() -> io::Writer {
  return Logger::Writer(stdLogger());
}

// These functions write to the standard logger.

void Print(slice<any> v) {
  Logger::output(stdLogger(), 0, 2, appendPrint(std::move(v)));
}

void Printf(std::string format, slice<any> v) {
  Logger::output(stdLogger(), 0, 2, appendPrintf(std::move(format), std::move(v)));
}

void Println(slice<any> v) {
  Logger::output(stdLogger(), 0, 2, appendPrintln(std::move(v)));
}

void Fatal(slice<any> v) {
  Logger::output(stdLogger(), 0, 2, appendPrint(std::move(v)));
  os::Exit(1);
}

void Fatalf(std::string format, slice<any> v) {
  Logger::output(stdLogger(), 0, 2, appendPrintf(std::move(format), std::move(v)));
  os::Exit(1);
}

void Fatalln(slice<any> v) {
  Logger::output(stdLogger(), 0, 2, appendPrintln(std::move(v)));
  os::Exit(1);
}

void Panic(slice<any> v) {
  auto s = eo::detail::sprint_slice(false, v);
  Logger::output(stdLogger(), 0, 2, appendString(s));
  panic(s);
}

void Panicf(std::string format, slice<any> v) {
  auto s = eo::detail::sprintf_slice(format, v);
  Logger::output(stdLogger(), 0, 2, appendString(s));
  panic(s);
}

void Panicln(slice<any> v) {
  auto s = eo::detail::sprint_slice(true, v);
  Logger::output(stdLogger(), 0, 2, appendString(s));
  panic(s);
}

// Output writes the output for a logging event. The string s contains the text to print after the
// prefix specified by the flags of the Logger. A newline is appended if the last character of s is
// not already a newline. Calldepth is the count of the number of frames to skip when computing the
// file name and line number if Llongfile or Lshortfile is set; a value of 1 will print the details
// for the caller of Output.
auto Output(int64_t calldepth, std::string s) -> error {
  return Logger::output(stdLogger(), 0, calldepth + 1, appendString(std::move(s))); // +1 for this frame.
}

namespace internal {

  // Go sets internal.DefaultOutput in log's init function.
  auto DefaultOutput() -> fn<error(uintptr_t, slice<uint8_t>)> {
    return [](uintptr_t pc, slice<uint8_t> data) -> error {
      return Logger::output(stdLogger(), pc, 0, [data](slice<uint8_t> buf) -> slice<uint8_t> {
        return eo::append_slice(buf, data);
      });
    };
  }

} // namespace internal

} // namespace eo::log
