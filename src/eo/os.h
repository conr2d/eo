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
#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>
#include <tuple>

namespace eo::os {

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

auto ExpandEnv(const std::string& s) -> std::string;

// Go's os.Exit: ends the process at once with the given status, from any goroutine. Deferred calls
// do not run.
[[noreturn]] void Exit(int code);

// Go's os.File, in part: the standard output and error streams, written through the C library's
// stdout and stderr, so that their text and fmt's keep their order. Each Write writes its whole text
// and flushes it, as Go writes to the unbuffered file with one write.
struct File {
  static constexpr std::string_view _eo_name = "os.File";

  // The file descriptor, 1 or 2, and the name.
  uintptr_t fd{};
  std::string name{};

  auto operator==(const File&) const -> bool = default;

  // Go's File.Write. A nil *File returns ErrInvalid, as in Go. An error in writing, such as a closed
  // pipe, is not reported, as for fmt's writes to a std::FILE*.
  static auto Write(ptr<File> f, slice<uint8_t> b) -> std::tuple<int64_t, error> {
    if (f == nullptr) {
      return {0, fs::ErrInvalid};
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

  using _eo_methods = eo::methods<eo::method<&File::Name, "Name">,
    eo::method<&File::Write, "Write">,
    eo::method<&File::WriteString, "WriteString">>;
};

// Go's os.Args: the command-line arguments, starting with the program name, which eo::main stores
// before the program's initialization runs.
inline slice<std::string> Args{};

// Go's os.Stdout and os.Stderr, which are variables, as in Go.
inline ptr<File> Stdout = New<File>(File{1, "/dev/stdout"});
inline ptr<File> Stderr = New<File>(File{2, "/dev/stderr"});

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

} // namespace detail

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

} // namespace eo::os
