// Copyright (c) 2022 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#pragma once
#include <eo/core.h>
#include <eo/io.h>
#include <eo/io/fs.h>
#include <eo/slices.h>
#include <eo/syscall.h>

#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstdio>
#include <iterator>
#include <string>
#include <string_view>
#include <tuple>

namespace eo::os {

// Go's os.ErrInvalid, ErrPermission, ErrExist, ErrNotExist, and ErrClosed, which are variables that
// hold fs's errors, as in Go.
inline error ErrInvalid = fs::ErrInvalid;
inline error ErrPermission = fs::ErrPermission;
inline error ErrExist = fs::ErrExist;
inline error ErrNotExist = fs::ErrNotExist;
inline error ErrClosed = fs::ErrClosed;

// Go's os.SyscallError: an error from a system call, and the call's name.
struct SyscallError {
  static constexpr std::string_view _eo_name = "os.SyscallError";

  std::string Syscall{};
  error Err{};

  auto operator==(const SyscallError&) const -> bool = default;

  static auto Error(ptr<SyscallError> e) -> std::string {
    return e->Syscall + ": " + e->Err.Error();
  }

  static auto Unwrap(ptr<SyscallError> e) -> error {
    return e->Err;
  }

  // Timeout reports whether this error represents a timeout.
  static auto Timeout(ptr<SyscallError> e) -> bool {
    auto [t, ok] = eo::type_assert_ok<fs::detail::timeout>(e->Err);
    return ok && t.Timeout();
  }

  using _eo_methods = eo::methods<eo::method<&SyscallError::Error, "Error">,
    eo::method<&SyscallError::Timeout, "Timeout">,
    eo::method<&SyscallError::Unwrap, "Unwrap">>;
};

// Go's os.NewSyscallError: a *SyscallError with the call's name and err, or nil if err is nil.
inline auto NewSyscallError(std::string syscall, error err) -> error {
  if (err == nullptr) {
    return nullptr;
  }
  return New<SyscallError>(SyscallError{std::move(syscall), std::move(err)});
}

// Go's os.Getenv, LookupEnv, Setenv, and Unsetenv.
inline auto Getenv(const std::string& key) -> std::string {
  return std::get<0>(syscall::Getenv(key));
}

inline auto LookupEnv(const std::string& key) -> std::tuple<std::string, bool> {
  return syscall::Getenv(key);
}

inline auto Setenv(const std::string& key, const std::string& value) -> error {
  if (auto err = syscall::Setenv(key, value); err != nullptr) {
    return NewSyscallError("setenv", err);
  }
  return nullptr;
}

inline auto Unsetenv(const std::string& key) -> error {
  return syscall::Unsetenv(key);
}

// Go's os.Environ: a copy of the environment, as "key=value" strings.
inline auto Environ() -> slice<std::string> {
  return syscall::Environ();
}

auto ExpandEnv(const std::string& s) -> std::string;

// Go's os.Exit: ends the process at once with the given status, from any goroutine. Deferred calls
// do not run.
[[noreturn]] void Exit(int code);

namespace detail {

  // Go's poll.FD.Read on a blocking descriptor: no read for an empty b, at most 1 GiB at a time, a
  // retry on EINTR, the errno as a syscall.Errno, and io.EOF for a read of 0 bytes.
  inline auto readFD(int fd, slice<uint8_t> b) -> std::tuple<int64_t, error> {
    if (eo::len(b) == 0) {
      return {0, nullptr};
    }
    auto want = static_cast<std::size_t>(std::min<int64_t>(eo::len(b), int64_t{1} << 30));
    for (;;) {
      auto n = ::read(fd, b.data(), want);
      if (n < 0) {
        if (errno == EINTR) {
          continue;
        }
        return {0, syscall::Errno(static_cast<uint64_t>(errno))};
      }
      if (n == 0) {
        return {0, io::EOF_};
      }
      return {static_cast<int64_t>(n), nullptr};
    }
  }

  // Go's poll.FD.Write on a blocking descriptor: write(2) of at most 1 GiB at a time, retried on
  // EINTR, until every byte is written, so an empty b is written once. A failure returns the count
  // written before it, with the errno as a syscall.Errno, and a write of 0 bytes ends it with
  // io.ErrUnexpectedEOF.
  inline auto writeFD(int fd, slice<uint8_t> b) -> std::tuple<int64_t, error> {
    int64_t nn = 0;
    for (;;) {
      auto max = eo::len(b);
      if (max - nn > (int64_t{1} << 30)) {
        max = nn + (int64_t{1} << 30);
      }
      ssize_t n = 0;
      do {
        n = ::write(fd, b.data() + nn, static_cast<std::size_t>(max - nn));
      } while (n < 0 && errno == EINTR);
      error err{};
      if (n < 0) {
        err = syscall::Errno(static_cast<uint64_t>(errno));
      } else {
        nn += static_cast<int64_t>(n);
      }
      if (nn == eo::len(b)) {
        return {nn, err};
      }
      if (err != nullptr) {
        return {nn, err};
      }
      if (n == 0) {
        return {nn, io::ErrUnexpectedEOF};
      }
    }
  }

} // namespace detail

// Go's os.File, in part: the standard input, output, and error streams, and a file that CreateTemp
// opens. Output to descriptors 1 and 2 is written through the C library's stdout and stderr, so that
// its text and fmt's keep their order. Each Write writes its whole text and flushes it, as Go writes
// to the unbuffered file with one write. Other descriptors are read and written unbuffered, as in Go.
struct File {
  static constexpr std::string_view _eo_name = "os.File";

  // The file descriptor, the name, and whether Close has been called.
  uintptr_t fd{};
  std::string name{};
  bool closed{};

  auto operator==(const File&) const -> bool = default;

  // Go's File.Write. A nil *File returns ErrInvalid, as in Go. For Stdout and Stderr, an error in
  // writing, such as a closed pipe, is not reported, as for fmt's writes to a std::FILE*. Another
  // descriptor is written as Go's poll.FD.Write writes it: write(2) of at most 1 GiB at a time, retried on EINTR,
  // until every byte is written. Even an empty b is written once, so a descriptor open only for
  // reading fails with EBADF. A write of 0 bytes ends it with io.ErrUnexpectedEOF, and a failure is a
  // *fs.PathError whose Op is "write", with the count written before it.
  static auto Write(ptr<File> f, slice<uint8_t> b) -> std::tuple<int64_t, error> {
    if (f == nullptr) {
      return {0, fs::ErrInvalid};
    }
    if (f->closed) {
      return {0, New<fs::PathError>(fs::PathError{"write", f->name, fs::ErrClosed})};
    }
    if (f->fd != 1 && f->fd != 2) {
      auto [n, e] = detail::writeFD(static_cast<int>(f->fd), b);
      error err{};
      if (n != eo::len(b)) {
        err = io::ErrShortWrite;
      }
      if (e != nullptr) {
        err = New<fs::PathError>(fs::PathError{"write", f->name, e});
      }
      return {n, err};
    }
    auto* out = f->fd == 2 ? stderr : stdout;
    std::fwrite(b.data(), 1, static_cast<std::size_t>(eo::len(b)), out);
    std::fflush(out);
    return {eo::len(b), nullptr};
  }

  static auto WriteString(ptr<File> f, std::string s) -> std::tuple<int64_t, error> {
    return Write(f, eo::bytes_from_string(s));
  }

  // Go's File.Name.
  static auto Name(ptr<File> f) -> std::string {
    return f->name;
  }

  // Go's File.Read, from Go 1.26's file.go: one read(2) of at most len(b) bytes. A nil *File returns
  // ErrInvalid. End of file is io.EOF, with 0 bytes, and another failure is a *fs.PathError whose Op
  // is "read", wrapping the syscall.Errno. A read of an empty b reads nothing and returns 0 and nil.
  static auto Read(ptr<File> f, slice<uint8_t> b) -> std::tuple<int64_t, error> {
    if (f == nullptr) {
      return {0, fs::ErrInvalid};
    }
    if (f->closed) {
      return {0, New<fs::PathError>(fs::PathError{"read", f->name, fs::ErrClosed})};
    }
    auto [n, err] = detail::readFD(static_cast<int>(f->fd), b);
    if (err != nullptr && err != io::EOF_) {
      err = New<fs::PathError>(fs::PathError{"read", f->name, err});
    }
    return {n, err};
  }

  // Go's File.Close, from Go 1.26's file_posix.go and file_unix.go: close(2) of the descriptor, once.
  // A nil *File returns ErrInvalid. A second Close returns a *fs.PathError whose Op is "close" and
  // whose Err is ErrClosed, and Read and Write after Close return one whose Op is theirs. A failure of
  // close(2) is a *fs.PathError wrapping the syscall.Errno; the descriptor is closed even then, as
  // Linux closes it. Closing Stdout or Stderr flushes the C library's stream first.
  static auto Close(ptr<File> f) -> error {
    if (f == nullptr) {
      return fs::ErrInvalid;
    }
    if (f->closed) {
      return New<fs::PathError>(fs::PathError{"close", f->name, fs::ErrClosed});
    }
    f->closed = true;
    if (f->fd == 1 || f->fd == 2) {
      std::fflush(f->fd == 2 ? stderr : stdout);
    }
    if (::close(static_cast<int>(f->fd)) != 0) {
      return New<fs::PathError>(fs::PathError{"close", f->name, syscall::Errno(static_cast<uint64_t>(errno))});
    }
    return nullptr;
  }

  using _eo_methods = eo::methods<eo::method<&File::Close, "Close">,
    eo::method<&File::Name, "Name">,
    eo::method<&File::Read, "Read">,
    eo::method<&File::Write, "Write">,
    eo::method<&File::WriteString, "WriteString">>;
};

// Go's os.Args: the command-line arguments, starting with the program name, which eo::main stores
// before the program's initialization runs.
inline slice<std::string> Args{};

// Go's os.Stdin, os.Stdout, and os.Stderr, which are variables, as in Go.
inline ptr<File> Stdin = New<File>(File{0, "/dev/stdin"});
inline ptr<File> Stdout = New<File>(File{1, "/dev/stdout"});
inline ptr<File> Stderr = New<File>(File{2, "/dev/stderr"});

// Go's os.ReadFile, from Go 1.26's file.go: the whole contents of the named file, read into a buffer
// of the size that fstat reports plus one byte, or 512 bytes when that is smaller. The buffer grows
// by 512 bytes when it fills, or, for a file whose reported size is 0, when less than 512 bytes are
// left, so the result has Go's capacity until it grows. A failure to open is a *fs.PathError with the
// op "open", and a failure to read is one with the op "read", wrapping the syscall.Errno; a name with
// a NUL byte fails to open with EINVAL. The file is opened with O_CLOEXEC, retrying on EINTR, as Go
// opens it.
inline auto ReadFile(std::string name) -> std::tuple<slice<uint8_t>, error> {
  // Go's syscall.BytePtrFromString rejects a name with a NUL byte, which open(2) would truncate.
  if (name.find('\0') != std::string::npos) {
    return {nullptr, error(New<fs::PathError>(fs::PathError{"open", name, syscall::Errno(uint64_t{EINVAL})}))};
  }
  int fd = -1;
  for (;;) {
    fd = ::open(name.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd >= 0 || errno != EINTR) {
      break;
    }
  }
  if (fd < 0) {
    auto e = syscall::Errno(static_cast<uint64_t>(errno));
    return {nullptr, error(New<fs::PathError>(fs::PathError{"open", name, e}))};
  }
  struct closer {
    int fd;
    ~closer() {
      ::close(fd);
    }
  } closeFile{fd};

  // Go's statOrZero.
  int64_t statSize = 0;
  // Go's poll.FD.Fstat retries on EINTR.
  struct stat st {};
  auto rc = 0;
  do {
    rc = ::fstat(fd, &st);
  } while (rc != 0 && errno == EINTR);
  if (rc == 0) {
    statSize = static_cast<int64_t>(st.st_size);
  }

  // Go's readFileContents.
  auto zeroSize = statSize == 0;
  auto size = statSize;
  // one byte for final read at EOF, wrapping as Go's int does for a size of MaxInt64
  size = static_cast<int64_t>(static_cast<uint64_t>(size) + 1);
  constexpr int64_t minBuf = 512;
  if (size < minBuf) {
    size = minBuf;
  }
  auto data = eo::make_slice<uint8_t>(0, size);
  for (;;) {
    auto [n, err] = detail::readFD(fd, eo::subslice(data, eo::len(data), eo::cap(data)));
    data = eo::subslice(data, 0, eo::len(data) + n);
    if (err != nullptr) {
      if (err == io::EOF_) {
        err = nullptr;
      } else {
        err = error(New<fs::PathError>(fs::PathError{"read", name, err}));
      }
      return {data, err};
    }
    auto capRemain = eo::cap(data) - eo::len(data);
    if (capRemain == 0 || (zeroSize && capRemain < minBuf)) {
      data = slices::Grow(data, minBuf);
    }
  }
}

namespace detail {

  // Go's syscall.Signal.String on Linux: the name in Go's table for amd64, or "signal N".
  inline auto signalString(int s) -> std::string {
    static constexpr std::string_view signals[] = {"",
      "hangup",
      "interrupt",
      "quit",
      "illegal instruction",
      "trace/breakpoint trap",
      "aborted",
      "bus error",
      "floating point exception",
      "killed",
      "user defined signal 1",
      "segmentation fault",
      "user defined signal 2",
      "broken pipe",
      "alarm clock",
      "terminated",
      "stack fault",
      "child exited",
      "continued",
      "stopped (signal)",
      "stopped",
      "stopped (tty input)",
      "stopped (tty output)",
      "urgent I/O condition",
      "CPU time limit exceeded",
      "file size limit exceeded",
      "virtual timer expired",
      "profiling timer expired",
      "window changed",
      "I/O possible",
      "power failure",
      "bad system call"};
    if (s >= 0 && s < static_cast<int>(std::size(signals)) && !signals[s].empty()) {
      return std::string{signals[s]};
    }
    return "signal " + std::to_string(s);
  }

} // namespace detail

// Go's os.ProcessState on Linux, in part: the process ID and the wait status, decoded as Go's
// syscall.WaitStatus decodes it. UserTime, SystemTime, Sys, and SysUsage are not mapped.
struct ProcessState {
  static constexpr std::string_view _eo_name = "os.ProcessState";

  int64_t pid{};
  uint32_t status{};

  auto operator==(const ProcessState&) const -> bool = default;

  // Go's syscall.WaitStatus methods, from Go 1.26's syscall_linux.go.
  auto exited() const -> bool {
    return (status & 0x7F) == 0;
  }
  auto signaled() const -> bool {
    return (status & 0x7F) != 0x7F && (status & 0x7F) != 0;
  }
  auto stopped() const -> bool {
    return (status & 0xFF) == 0x7F;
  }
  auto continued() const -> bool {
    return status == 0xFFFF;
  }
  auto coreDump() const -> bool {
    return signaled() && (status & 0x80) != 0;
  }
  auto exitStatus() const -> int64_t {
    if (!exited()) {
      return -1;
    }
    return (status >> 8) & 0xFF;
  }
  auto signal() const -> int {
    if (!signaled()) {
      return -1;
    }
    return static_cast<int>(status & 0x7F);
  }
  auto stopSignal() const -> int {
    if (!stopped()) {
      return -1;
    }
    return static_cast<int>((status >> 8) & 0xFF);
  }
  auto trapCause() const -> int64_t {
    if (stopSignal() != SIGTRAP) {
      return -1;
    }
    return static_cast<int64_t>(status >> 16);
  }

  // Go's ProcessState.ExitCode: the exit status, or -1 for a nil *ProcessState or a process that a
  // signal ended.
  static auto ExitCode(ptr<ProcessState> p) -> int64_t {
    if (p == nullptr) {
      return -1;
    }
    return p->exitStatus();
  }

  static auto Exited(ptr<ProcessState> p) -> bool {
    return p->exited();
  }

  static auto Pid(ptr<ProcessState> p) -> int64_t {
    return p->pid;
  }

  // Go's ProcessState.String, from Go 1.26's exec_posix.go.
  static auto String(ptr<ProcessState> p) -> std::string {
    if (p == nullptr) {
      return "<nil>";
    }
    std::string res;
    if (p->exited()) {
      res = "exit status " + std::to_string(p->exitStatus());
    } else if (p->signaled()) {
      res = "signal: " + detail::signalString(p->signal());
    } else if (p->stopped()) {
      res = "stop signal: " + detail::signalString(p->stopSignal());
      if (p->stopSignal() == SIGTRAP && p->trapCause() != 0) {
        res += " (trap " + std::to_string(p->trapCause()) + ")";
      }
    } else if (p->continued()) {
      res = "continued";
    }
    if (p->coreDump()) {
      res += " (core dumped)";
    }
    return res;
  }

  static auto Success(ptr<ProcessState> p) -> bool {
    return p->exitStatus() == 0;
  }

  using _eo_methods = eo::methods<eo::method<&ProcessState::ExitCode, "ExitCode">,
    eo::method<&ProcessState::Exited, "Exited">,
    eo::method<&ProcessState::Pid, "Pid">,
    eo::method<&ProcessState::String, "String">,
    eo::method<&ProcessState::Success, "Success">>;
};

// Go's os.DevNull.
inline constexpr std::string_view DevNull = "/dev/null";

// Go's os.TempDir, from Go 1.26's file_unix.go: $TMPDIR, or /tmp when it is empty.
inline auto TempDir() -> std::string {
  auto dir = Getenv("TMPDIR");
  if (dir.empty()) {
    dir = "/tmp";
  }
  return dir;
}

// Go's os.Remove, from Go 1.26's file_unix.go: unlink(2), and rmdir(2) when that fails, each retried
// on EINTR. When both fail, the error is rmdir's unless it is ENOTDIR, wrapped in a *fs.PathError
// whose Op is "remove".
inline auto Remove(std::string name) -> error {
  auto ignoringEINTR = [](auto call) -> int {
    for (;;) {
      if (call() == 0) {
        return 0;
      }
      if (errno != EINTR) {
        return errno;
      }
    }
  };
  // Go's syscall.BytePtrFromString rejects a name with a NUL byte.
  if (name.find('\0') != std::string::npos) {
    return New<fs::PathError>(fs::PathError{"remove", name, syscall::Errno(uint64_t{EINVAL})});
  }
  auto e = ignoringEINTR([&] { return ::unlink(name.c_str()); });
  if (e == 0) {
    return nullptr;
  }
  auto e1 = ignoringEINTR([&] { return ::rmdir(name.c_str()); });
  if (e1 == 0) {
    return nullptr;
  }
  if (e1 != ENOTDIR) {
    e = e1;
  }
  return New<fs::PathError>(fs::PathError{"remove", name, syscall::Errno(static_cast<uint64_t>(e))});
}

namespace detail {

  // Go's os.errPatternHasSeparator.
  inline error errPatternHasSeparator = errors::New("pattern contains path separator");

  // Go's os.prefixAndSuffix: the pattern split at its last '*', which must not hold a '/'.
  inline auto prefixAndSuffix(const std::string& pattern) -> std::tuple<std::string, std::string, error> {
    if (pattern.find('/') != std::string::npos) {
      return {"", "", errPatternHasSeparator};
    }
    if (auto pos = pattern.rfind('*'); pos != std::string::npos) {
      return {pattern.substr(0, pos), pattern.substr(pos + 1), nullptr};
    }
    return {pattern, "", nullptr};
  }

  // Go's os.joinPath on Unix.
  inline auto joinPath(const std::string& dir, const std::string& name) -> std::string {
    if (!dir.empty() && dir.back() == '/') {
      return dir + name;
    }
    return dir + "/" + name;
  }

  // Go's os.nextRandom: a random uint32 in decimal.
  auto nextRandom() -> std::string;

  // Go's os.OpenFile with Go's openFileNolog on Unix: open(2) with O_CLOEXEC added, retried on EINTR.
  // A failure is a *fs.PathError whose Op is "open".
  inline auto openFile(const std::string& name, int flag, ::mode_t perm) -> std::tuple<ptr<File>, error> {
    if (name.find('\0') != std::string::npos) {
      return {nullptr, New<fs::PathError>(fs::PathError{"open", name, syscall::Errno(uint64_t{EINVAL})})};
    }
    int fd = -1;
    do {
      fd = ::open(name.c_str(), flag | O_CLOEXEC, perm);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0) {
      return {nullptr, New<fs::PathError>(fs::PathError{"open", name, syscall::Errno(static_cast<uint64_t>(errno))})};
    }
    return {New<File>(File{static_cast<uintptr_t>(fd), name}), nullptr};
  }

} // namespace detail

// Go's os.CreateTemp, from Go 1.26's tempfile.go: a new file, opened for reading and writing with
// O_CREATE|O_EXCL and mode 0600, in dir, or in TempDir when dir is empty. Its name is the pattern
// with its last '*' replaced by a random decimal number, or the pattern followed by one. A name that
// exists is tried again with another number, up to 10000 times. A pattern with a '/' fails with a
// *fs.PathError whose Op is "createtemp".
inline auto CreateTemp(std::string dir, std::string pattern) -> std::tuple<ptr<File>, error> {
  if (dir.empty()) {
    dir = TempDir();
  }
  auto [prefix, suffix, err] = detail::prefixAndSuffix(pattern);
  if (err != nullptr) {
    return {nullptr, New<fs::PathError>(fs::PathError{"createtemp", pattern, err})};
  }
  prefix = detail::joinPath(dir, prefix);
  auto try_ = 0;
  for (;;) {
    auto name = prefix + detail::nextRandom() + suffix;
    auto [f, err] = detail::openFile(name, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (errors::Is(err, fs::ErrExist)) {
      if (++try_ < 10000) {
        continue;
      }
      return {nullptr, New<fs::PathError>(fs::PathError{"createtemp", prefix + "*" + suffix, fs::ErrExist})};
    }
    return {f, err};
  }
}

} // namespace eo::os
