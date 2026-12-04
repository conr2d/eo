// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#pragma once

#include <eo/core.h>
#include <eo/errors.h>
#include <eo/io.h>
#include <eo/os.h>

#include <string>
#include <string_view>
#include <tuple>

// Go's os/exec on Linux, in part: Command, LookPath, Cmd with its Run, CombinedOutput, and String
// methods, and the errors Error (Error_), ExitError, ErrNotFound, and ErrDot. The package is a shim over
// posix_spawn(3), held to Go 1.26's documented behaviour: the lookup, the errors and their messages,
// and how the child's standard streams are connected. Cmd's Env, Dir, Stdin, ExtraFiles, SysProcAttr,
// Process, Cancel, and WaitDelay, its Start, Wait, Output, and pipe methods, and CommandContext are
// not mapped.

namespace eo::exec {

// Go's exec.ErrNotFound and ErrDot.
inline error ErrNotFound = errors::New("executable file not found in $PATH");
inline error ErrDot = errors::New("cannot run executable found relative to current directory");

// Go's exec.Error, which is Error_ because it has a method Error: a failure to find an executable,
// with the name that was looked up.
struct Error_ {
  static constexpr std::string_view _eo_name = "exec.Error";

  std::string Name{};
  error Err{};

  auto operator==(const Error_&) const -> bool = default;

  static auto Error(ptr<Error_> e) -> std::string;

  static auto Unwrap(ptr<Error_> e) -> error {
    return e->Err;
  }

  using _eo_methods = eo::methods<eo::method<&Error_::Error, "Error">, eo::method<&Error_::Unwrap, "Unwrap">>;
};

// Go's exec.ExitError: a command that ran and did not exit with status 0. It embeds
// *os.ProcessState, whose methods it promotes through forwarders.
struct ExitError {
  static constexpr std::string_view _eo_name = "exec.ExitError";

  ptr<eo::os::ProcessState> ProcessState{};
  slice<uint8_t> Stderr{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {}};

  auto operator==(const ExitError&) const -> bool = default;

  static auto Error(ptr<ExitError> e) -> std::string {
    return eo::os::ProcessState::String(e->ProcessState);
  }

  static auto ExitCode(ExitError _eo_receiver) -> int64_t {
    return eo::os::ProcessState::ExitCode(_eo_receiver.ProcessState);
  }
  static auto Exited(ExitError _eo_receiver) -> bool {
    return eo::os::ProcessState::Exited(_eo_receiver.ProcessState);
  }
  static auto Pid(ExitError _eo_receiver) -> int64_t {
    return eo::os::ProcessState::Pid(_eo_receiver.ProcessState);
  }
  static auto String(ExitError _eo_receiver) -> std::string {
    return eo::os::ProcessState::String(_eo_receiver.ProcessState);
  }
  static auto Success(ExitError _eo_receiver) -> bool {
    return eo::os::ProcessState::Success(_eo_receiver.ProcessState);
  }

  using _eo_methods = eo::methods<eo::method<&ExitError::Error, "Error">,
    eo::method<&ExitError::ExitCode, "ExitCode">,
    eo::method<&ExitError::Exited, "Exited">,
    eo::method<&ExitError::Pid, "Pid">,
    eo::method<&ExitError::String, "String">,
    eo::method<&ExitError::Success, "Success">>;
};

// Go's exec.LookPath, from Go 1.26's lp_unix.go: a name with a '/' is checked as it is, and another
// is searched for in the directories of $PATH, an empty one meaning ".". A file is executable when
// stat(2) finds a file that is not a directory and faccessat(2) with AT_EACCESS allows X_OK. A path
// found relative to the current directory is returned with an *Error_ that wraps ErrDot, as Go does
// unless GODEBUG sets execerrdot=0.
auto LookPath(std::string file) -> std::tuple<std::string, error>;

// Go's exec.Cmd, in part.
struct Cmd {
  static constexpr std::string_view _eo_name = "exec.Cmd";

  std::string Path{};
  slice<std::string> Args{};
  io::Writer Stdout{};
  io::Writer Stderr{};
  ptr<eo::os::ProcessState> ProcessState{};
  error Err{};

  // Whether Run has been called, Go's startCalled.
  bool startCalled{};

  auto operator==(const Cmd&) const -> bool = default;

  // Go's Cmd.String.
  static auto String(ptr<Cmd> c) -> std::string;

  // Go's Cmd.Run, which is Start and then Wait, from Go 1.26's exec.go. The child's standard input
  // is /dev/null. A nil Stdout or Stderr is /dev/null, an *os.File is passed to the child as it is,
  // and another writer gets a pipe, which Run copies to the writer with io.Copy until end of file,
  // in this thread for standard output and in another thread for standard error, when that has a
  // pipe of its own. A Stderr equal to Stdout shares its descriptor. Run then waits for the child. It
  // returns an *ExitError when the child did not exit with status 0, else the first error of a copy.
  // A failure to start the child is a *fs.PathError whose Op is "fork/exec", wrapping the
  // syscall.Errno. The calling thread blocks until the child exits (see #71).
  static auto Run(ptr<Cmd> c) -> error;

  // Go's Cmd.CombinedOutput: Run with Stdout and Stderr set to one bytes.Buffer, whose bytes it
  // returns with Run's error.
  static auto CombinedOutput(ptr<Cmd> c) -> std::tuple<slice<uint8_t>, error>;

  using _eo_methods = eo::methods<eo::method<&Cmd::CombinedOutput, "CombinedOutput">,
    eo::method<&Cmd::Run, "Run">,
    eo::method<&Cmd::String, "String">>;
};

// Go's exec.Command: a *Cmd whose Args are name and arg. A name without a '/' is looked up with
// LookPath, whose path, when it finds one, is the Cmd's Path, and whose error is its Err.
auto Command(std::string name, slice<std::string> arg) -> ptr<Cmd>;

} // namespace eo::exec
