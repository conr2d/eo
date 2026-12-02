// Copyright (c) 2022 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#pragma once
#include <eo/core.h>
#include <eo/io/fs.h>
#include <eo/syscall.h>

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

// Go's os.Stdout and os.Stderr, which are variables, as in Go.
inline ptr<File> Stdout = New<File>(File{1, "/dev/stdout"});
inline ptr<File> Stderr = New<File>(File{2, "/dev/stderr"});

} // namespace eo::os
