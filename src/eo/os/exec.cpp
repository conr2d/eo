// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#include <eo/bytes.h>
#include <eo/os/exec.h>
#include <eo/strconv.h>

#include <sys/stat.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <spawn.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <set>
#include <string>
#include <thread>
#include <vector>

extern char** environ;

namespace eo::exec {
namespace {

  // Go's path.Clean, from Go 1.26's path.go.
  auto clean(const std::string& path) -> std::string {
    if (path.empty()) {
      return ".";
    }
    auto rooted = path[0] == '/';
    auto n = path.size();
    std::string out;
    std::size_t r = 0;
    std::size_t dotdot = 0;
    if (rooted) {
      out.push_back('/');
      r = 1;
      dotdot = 1;
    }
    while (r < n) {
      if (path[r] == '/') {
        r++;
      } else if (path[r] == '.' && (r + 1 == n || path[r + 1] == '/')) {
        r++;
      } else if (path[r] == '.' && path[r + 1] == '.' && (r + 2 == n || path[r + 2] == '/')) {
        r += 2;
        if (out.size() > dotdot) {
          auto w = out.size() - 1;
          while (w > dotdot && out[w] != '/') {
            w--;
          }
          out.resize(w);
        } else if (!rooted) {
          if (!out.empty()) {
            out.push_back('/');
          }
          out += "..";
          dotdot = out.size();
        }
      } else {
        if ((rooted && out.size() != 1) || (!rooted && !out.empty())) {
          out.push_back('/');
        }
        for (; r < n && path[r] != '/'; r++) {
          out.push_back(path[r]);
        }
      }
    }
    if (out.empty()) {
      return ".";
    }
    return out;
  }

  // Go's filepath.Base on Unix.
  auto base(std::string path) -> std::string {
    if (path.empty()) {
      return ".";
    }
    while (!path.empty() && path.back() == '/') {
      path.pop_back();
    }
    if (auto i = path.rfind('/'); i != std::string::npos) {
      path = path.substr(i + 1);
    }
    if (path.empty()) {
      return "/";
    }
    return path;
  }

  auto errnoError(int e) -> error {
    return syscall::Errno(static_cast<uint64_t>(e));
  }

  // Go's findExecutable, from Go 1.26's lp_unix.go.
  auto findExecutable(const std::string& file) -> error {
    if (file.find('\0') != std::string::npos) {
      return New<fs::PathError>(fs::PathError{"stat", file, errnoError(EINVAL)});
    }
    struct stat st {};
    int rc = 0;
    do {
      rc = ::stat(file.c_str(), &st);
    } while (rc != 0 && errno == EINTR);
    if (rc != 0) {
      return New<fs::PathError>(fs::PathError{"stat", file, errnoError(errno)});
    }
    if (S_ISDIR(st.st_mode)) {
      return errnoError(EISDIR);
    }
    rc = ::faccessat(AT_FDCWD, file.c_str(), X_OK, AT_EACCESS);
    // ENOSYS means Eaccess is not available or not implemented. EPERM can be returned by Linux
    // containers employing seccomp. In both cases, fall back to checking the permission bits.
    if (rc == 0) {
      return nullptr;
    }
    auto e = errno;
    if (e != ENOSYS && e != EPERM) {
      return errnoError(e);
    }
    if ((st.st_mode & 0111) != 0) {
      return nullptr;
    }
    return fs::ErrPermission;
  }

  // Go's validateLookPath.
  auto validateLookPath(const std::string& s) -> error {
    if (s.empty() || s == "." || s == "..") {
      return ErrNotFound;
    }
    return nullptr;
  }

  auto execError(const std::string& name, error err) -> error {
    return New<Error_>(Error_{name, std::move(err)});
  }

  // Go's interfaceEqual: whether a == b, or false where comparing them would panic.
  auto interfaceEqual(const io::Writer& a, const io::Writer& b) -> bool {
    if (a._eo_type != b._eo_type) {
      return false;
    }
    if (a._eo_type != nullptr && a._eo_type->equal == nullptr) {
      return false;
    }
    return a == b;
  }

  // Go's dedupEnvCase on Unix: the last value of each key, in the order of their last entries. An
  // entry with a NUL byte is dropped with an error.
  auto dedupEnv(const std::vector<std::string>& env) -> std::tuple<std::vector<std::string>, error> {
    error err{};
    std::vector<std::string> out;
    std::set<std::string> saw;
    for (auto n = env.size(); n > 0; n--) {
      const auto& kv = env[n - 1];
      if (kv.find('\0') != std::string::npos) {
        err = errors::New("exec: environment variable contains NUL");
        continue;
      }
      auto i = kv.find('=');
      if (i == 0) {
        auto j = kv.find('=', 1);
        i = j;
      }
      if (i == std::string::npos) {
        if (!kv.empty()) {
          out.push_back(kv);
        }
        continue;
      }
      auto k = kv.substr(0, i);
      if (!saw.insert(k).second) {
        continue;
      }
      out.push_back(kv);
    }
    return {std::vector<std::string>(out.rbegin(), out.rend()), err};
  }

  // A descriptor for the child, with the files the parent closes after starting it and the pipe that
  // the parent copies to a writer.
  struct childIO {
    std::vector<int> close;
    struct copy {
      io::Writer w;
      ptr<os::File> pr;
    };
    std::vector<copy> copies;

    ~childIO() {
      for (auto fd : close) {
        ::close(fd);
      }
      // Go's closeDescriptors(c.parentIOPipes) when the child did not start.
      for (auto& c : copies) {
        if (!c.pr->closed) {
          os::File::Close(c.pr);
        }
      }
    }
  };

  // Go's Cmd.writerDescriptor.
  auto writerDescriptor(const io::Writer& w, childIO& io) -> std::tuple<int, error> {
    if (w == nullptr) {
      auto fd = 0;
      do {
        fd = ::open(std::string{os::DevNull}.c_str(), O_WRONLY | O_CLOEXEC);
      } while (fd < 0 && errno == EINTR);
      if (fd < 0) {
        return {-1, New<fs::PathError>(fs::PathError{"open", std::string{os::DevNull}, errnoError(errno)})};
      }
      io.close.push_back(fd);
      return {fd, nullptr};
    }
    if (auto [f, ok] = eo::type_assert_ok<ptr<os::File>>(w); ok) {
      if (f == nullptr) {
        return {-1, nullptr};
      }
      return {static_cast<int>(f->fd), nullptr};
    }
    int p[2];
    if (::pipe2(p, O_CLOEXEC) != 0) {
      return {-1, os::NewSyscallError("pipe2", errnoError(errno))};
    }
    io.close.push_back(p[1]);
    io.copies.push_back({w, New<os::File>(os::File{static_cast<uintptr_t>(p[0]), "|0"})});
    return {p[1], nullptr};
  }

  // Copies a pipe to its writer, as Go's goroutine does, and closes the pipe.
  auto copyPipe(const childIO::copy& c) -> error {
    auto [_, err] = io::Copy(c.w, c.pr);
    os::File::Close(c.pr);
    return err;
  }

} // namespace

auto Error_::Error(ptr<Error_> e) -> std::string {
  return "exec: " + strconv::Quote(e->Name) + ": " + e->Err.Error();
}

auto LookPath(std::string file) -> std::tuple<std::string, error> {
  if (auto err = validateLookPath(file); err != nullptr) {
    return {"", execError(file, err)};
  }
  if (file.find('/') != std::string::npos) {
    auto err = findExecutable(file);
    if (err == nullptr) {
      return {file, nullptr};
    }
    return {"", execError(file, err)};
  }
  auto path = os::Getenv("PATH");
  // Go's filepath.SplitList: no directories for an empty $PATH.
  if (!path.empty()) {
    std::size_t start = 0;
    for (;;) {
      auto end = path.find(':', start);
      auto dir = path.substr(start, end == std::string::npos ? std::string::npos : end - start);
      if (dir.empty()) {
        // Unix shell semantics: path element "" means "."
        dir = ".";
      }
      auto p = clean(dir + "/" + file);
      if (findExecutable(p) == nullptr) {
        if (p[0] != '/') {
          return {p, execError(file, ErrDot)};
        }
        return {p, nullptr};
      }
      if (end == std::string::npos) {
        break;
      }
      start = end + 1;
    }
  }
  return {"", execError(file, ErrNotFound)};
}

auto Command(std::string name, slice<std::string> arg) -> ptr<Cmd> {
  auto cmd = New<Cmd>(Cmd{.Path = name, .Args = eo::append_slice(slice<std::string>::of({name}), arg)});
  if (base(name) == name) {
    auto [lp, err] = LookPath(name);
    if (!lp.empty()) {
      cmd->Path = lp;
    }
    if (err != nullptr) {
      cmd->Err = err;
    }
  }
  return cmd;
}

auto Cmd::String(ptr<Cmd> c) -> std::string {
  if (c->Err != nullptr) {
    // failed to resolve path; report the original requested path (plus args)
    std::string s;
    for (int64_t i = 0; i < eo::len(c->Args); i++) {
      if (i > 0) {
        s += ' ';
      }
      s += eo::at(c->Args, i);
    }
    return s;
  }
  // report the exact executable path (plus args)
  auto s = c->Path;
  for (int64_t i = 1; i < eo::len(c->Args); i++) {
    s += ' ';
    s += eo::at(c->Args, i);
  }
  return s;
}

auto Cmd::Run(ptr<Cmd> c) -> error {
  // Go's Start.
  if (c->startCalled) {
    return errors::New("exec: already started");
  }
  c->startCalled = true;
  if (c->Path.empty() && c->Err == nullptr) {
    c->Err = errors::New("exec: no command");
  }
  if (c->Err != nullptr) {
    return c->Err;
  }

  childIO io;
  // Go's childStdin, for a nil Stdin.
  auto stdinFD = 0;
  do {
    stdinFD = ::open(std::string{os::DevNull}.c_str(), O_RDONLY | O_CLOEXEC);
  } while (stdinFD < 0 && errno == EINTR);
  if (stdinFD < 0) {
    return New<fs::PathError>(fs::PathError{"open", std::string{os::DevNull}, errnoError(errno)});
  }
  io.close.push_back(stdinFD);
  auto [stdoutFD, err] = writerDescriptor(c->Stdout, io);
  if (err != nullptr) {
    return err;
  }
  // Go's childStderr.
  auto stderrFD = stdoutFD;
  if (c->Stderr == nullptr || !interfaceEqual(c->Stderr, c->Stdout)) {
    auto [fd, err] = writerDescriptor(c->Stderr, io);
    if (err != nullptr) {
      return err;
    }
    stderrFD = fd;
  }

  // Go's environ, for a nil Env.
  std::vector<std::string> environment;
  {
    auto env = syscall::Environ();
    for (int64_t i = 0; i < eo::len(env); i++) {
      environment.push_back(eo::at(env, i));
    }
  }
  auto [env, envErr] = dedupEnv(environment);
  if (envErr != nullptr) {
    return envErr;
  }

  // Go's argv.
  auto args = eo::len(c->Args) > 0 ? c->Args : slice<std::string>::of({c->Path});

  // Go's os.StartProcess, whose forkExec fails with EINVAL for a NUL byte in the path or an argument.
  auto startErr = [&](
                    int e) -> error { return New<fs::PathError>(fs::PathError{"fork/exec", c->Path, errnoError(e)}); };
  if (c->Path.find('\0') != std::string::npos) {
    return startErr(EINVAL);
  }
  std::vector<char*> argv;
  for (int64_t i = 0; i < eo::len(args); i++) {
    if (eo::at(args, i).find('\0') != std::string::npos) {
      return startErr(EINVAL);
    }
    argv.push_back(eo::at(args, i).data());
  }
  argv.push_back(nullptr);
  std::vector<char*> envp;
  for (auto& kv : env) {
    envp.push_back(kv.data());
  }
  envp.push_back(nullptr);

  // The child's descriptors 0, 1, and 2 are copied above 2 first, so that dup2 onto one of them
  // does not replace another before it is copied, as Go's forkAndExecInChild orders them.
  int fds[3] = {stdinFD, stdoutFD, stderrFD};
  int high[3] = {-1, -1, -1};
  for (int i = 0; i < 3; i++) {
    if (fds[i] < 0) {
      continue;
    }
    high[i] = ::fcntl(fds[i], F_DUPFD_CLOEXEC, 3);
    if (high[i] < 0) {
      return startErr(errno);
    }
    io.close.push_back(high[i]);
  }
  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  for (int i = 0; i < 3; i++) {
    if (high[i] < 0) {
      // Go closes a child descriptor whose file is nil.
      posix_spawn_file_actions_addclose(&actions, i);
    } else {
      posix_spawn_file_actions_adddup2(&actions, high[i], i);
    }
  }
  posix_spawnattr_t attr;
  posix_spawnattr_init(&attr);
  sigset_t none;
  sigemptyset(&none);
  posix_spawnattr_setsigmask(&attr, &none);
  posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGMASK);
  pid_t pid = 0;
  auto rc = ::posix_spawn(&pid, c->Path.c_str(), &actions, &attr, argv.data(), envp.data());
  posix_spawn_file_actions_destroy(&actions);
  posix_spawnattr_destroy(&attr);
  if (rc != 0) {
    return startErr(rc);
  }
  // Go's closeDescriptors(c.childIOFiles).
  for (auto fd : io.close) {
    ::close(fd);
  }
  io.close.clear();

  // Go's goroutines that copy the pipes, which Wait awaits after the process.
  error copyErr{};
  std::vector<std::thread> threads;
  std::vector<error> threadErrs(io.copies.size());
  for (std::size_t i = 1; i < io.copies.size(); i++) {
    threads.emplace_back([&, i] { threadErrs[i] = copyPipe(io.copies[i]); });
  }
  if (!io.copies.empty()) {
    copyErr = copyPipe(io.copies[0]);
  }
  for (std::size_t i = 0; i < threads.size(); i++) {
    threads[i].join();
    if (copyErr == nullptr) {
      copyErr = threadErrs[i + 1];
    }
  }

  // Go's Wait: wait4 retried on EINTR.
  int status = 0;
  pid_t waited = 0;
  do {
    waited = ::waitpid(pid, &status, 0);
  } while (waited < 0 && errno == EINTR);
  if (waited < 0) {
    return os::NewSyscallError("wait", errnoError(errno));
  }
  auto state = New<os::ProcessState>(os::ProcessState{pid, static_cast<uint32_t>(status)});
  error result{};
  if (!os::ProcessState::Success(state)) {
    result = New<ExitError>(ExitError{.ProcessState = state});
  }
  c->ProcessState = state;
  if (result == nullptr) {
    result = copyErr;
  }
  return result;
}

auto Cmd::CombinedOutput(ptr<Cmd> c) -> std::tuple<slice<uint8_t>, error> {
  if (c->Stdout != nullptr) {
    return {nullptr, errors::New("exec: Stdout already set")};
  }
  if (c->Stderr != nullptr) {
    return {nullptr, errors::New("exec: Stderr already set")};
  }
  auto b = New<bytes::Buffer>();
  c->Stdout = b;
  c->Stderr = b;
  auto err = Run(c);
  return {bytes::Buffer::Bytes(b), err};
}

} // namespace eo::exec
