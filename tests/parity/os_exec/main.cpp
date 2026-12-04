#include <eo/bytes.h>
#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/io.h>
#include <eo/os.h>
#include <eo/os/exec.h>
#include <eo/regexp.h>
#include <eo/strings.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

// The names of temporary files hold random numbers, which are replaced.
ptr<regexp::Regexp> digits{};

auto clean(std::string s) -> std::string {
  s = strings::ReplaceAll(s, os::TempDir() + "/"s, "$TMPDIR/"s);
  return regexp::Regexp::ReplaceAllString(digits, s, "N"s);
}

void lookPath(std::string file) {
  auto [p, err] = exec::LookPath(file);
  fmt::Printf("LookPath(%q): %q %v %v %v\n"s,
    file,
    clean(p),
    err,
    errors::Is(err, exec::ErrNotFound),
    errors::Is(err, exec::ErrDot));
}

void report(std::string name, slice<uint8_t> out, error err) {
  fmt::Printf("%s: %q %v\n"s, name, out, err);
  if (auto [ee, ok] = eo::type_assert_ok<ptr<exec::ExitError>>(err); ok) {
    auto _eo_call_1 = os::ProcessState::ExitCode(ee->ProcessState);
    auto _eo_call_2 = os::ProcessState::Exited(ee->ProcessState);
    auto _eo_call_3 = os::ProcessState::Success(ee->ProcessState);
    auto _eo_call_4 = os::ProcessState::String(ee->ProcessState);
    auto _eo_call_5 = os::ProcessState::Pid(ee->ProcessState) > 0;
    fmt::Println("  exit:"s, _eo_call_1, _eo_call_2, _eo_call_3, _eo_call_4, _eo_call_5);
  }
  if (err != nullptr) {
    fmt::Printf("  %T %v\n"s, err, errors::Is(err, os::ErrPermission));
  }
}

// A writer that always fails.
struct failWriter {
  static constexpr std::string_view _eo_name = "main.failWriter";

  auto operator==(const failWriter&) const -> bool = default;

  static auto Write(failWriter _eo_receiver, slice<uint8_t> p) -> std::tuple<int64_t, error>;

  using _eo_methods = eo::methods<eo::method<&failWriter::Write, "Write">>;
};

auto failWriter::Write(failWriter _eo_receiver, slice<uint8_t> p) -> std::tuple<int64_t, error> {
  return {0, errors::New("write failed"s)};
}

auto mustTemp(std::string pre, std::string body) -> std::string {
  auto [f, err] = os::CreateTemp(""s, pre);
  if (err != nullptr) {
    panic(err);
  }
  std::tie(std::ignore, err) = io::Copy(f, strings::NewReader(body));
  if (err != nullptr) {
    panic(err);
  }
  os::File::Close(f);
  return os::File::Name(f);
}

func<> eo_init() {
  digits = regexp::MustCompile("[0-9]+"s);
  co_return;
}

func<> eo_main() {
  // LookPath and its errors.
  auto [_eo_value_0, err] = exec::LookPath("sh"s);
  fmt::Println("LookPath(sh):"s, err);
  lookPath("no-such-command-eo"s);
  lookPath(""s);
  lookPath("."s);
  lookPath("./missing"s);
  lookPath("/"s);
  lookPath("testdata/plain.txt"s);
  lookPath("testdata/tool.sh"s);
  auto path = os::Getenv("PATH"s);
  os::Setenv("PATH"s, "testdata:/no/such/dir"s);
  lookPath("tool.sh"s);
  os::Setenv("PATH"s, "/no/such/dir::./testdata/../testdata"s);
  lookPath("tool.sh"s);
  os::Setenv("PATH"s, "/no/such/dir:/usr//bin/"s);
  lookPath("sh"s);
  os::Setenv("PATH"s, ""s);
  lookPath("sh"s);
  os::Setenv("PATH"s, path);

  // Command and String.
  auto c = exec::Command("no-such-command-eo"s, slice<std::string>::of({"a"s, "b"s}));
  fmt::Println(exec::Cmd::String(c), "|"s, c->Path, "|"s, c->Args, "|"s, c->Err);
  c = exec::Command("sh"s, slice<std::string>::of({"-c"s, "x"s}));
  fmt::Println(strings::HasSuffix(exec::Cmd::String(c), "/sh -c x"s), c->Args, c->Err);
  c = exec::Command("testdata/tool.sh"s, slice<std::string>::of({"y"s}));
  fmt::Println(exec::Cmd::String(c), c->Path, c->Err);

  // CombinedOutput and the exit status.
  auto [out, _eo_value_1] = exec::Cmd::CombinedOutput(
    exec::Command("sh"s, slice<std::string>::of({"-c"s, "echo out; echo err >&2; echo out2; exit 3"s})));
  err = _eo_value_1;
  report("exit 3"s, out, err);
  std::tie(out, err) = exec::Cmd::CombinedOutput(exec::Command("sh"s, slice<std::string>::of({"-c"s, "kill -9 $$"s})));
  report("killed"s, out, err);
  std::tie(out, err) =
    exec::Cmd::CombinedOutput(exec::Command("sh"s, slice<std::string>::of({"-c"s, "kill -TERM $$"s})));
  report("terminated"s, out, err);
  std::tie(out, err) =
    exec::Cmd::CombinedOutput(exec::Command("testdata/tool.sh"s, slice<std::string>::of({"a"s, "b c"s})));
  report("tool"s, out, err);
  std::tie(out, err) =
    exec::Cmd::CombinedOutput(exec::Command("sh"s, slice<std::string>::of({"-c"s, "cat; echo done"s})));
  report("stdin"s, out, err);
  std::tie(out, err) = exec::Cmd::CombinedOutput(exec::Command("no-such-command-eo"s, nullptr));
  report("not found"s, out, err);
  fmt::Println("  "s, out == nullptr, errors::Is(err, exec::ErrNotFound));
  std::tie(out, err) = exec::Cmd::CombinedOutput(exec::Command(""s, nullptr));
  report("empty"s, out, err);
  std::tie(out, err) = exec::Cmd::CombinedOutput(exec::Command("./testdata/plain.txt"s, nullptr));
  report("not executable"s, out, err);
  std::tie(out, err) = exec::Cmd::CombinedOutput(exec::Command("./testdata"s, nullptr));
  report("directory"s, out, err);
  os::Setenv("EO_EXEC_TEST"s, "value"s);
  std::tie(out, err) =
    exec::Cmd::CombinedOutput(exec::Command("sh"s, slice<std::string>::of({"-c"s, "echo $EO_EXEC_TEST"s})));
  report("environment"s, out, err);

  // Run with writers of each kind.
  c = exec::Command("sh"s, slice<std::string>::of({"-c"s, "echo to stdout; echo to stderr >&2"s}));
  c->Stdout = os::Stdout;
  {
    auto _eo_call_1 = exec::Cmd::Run(c);
    auto _eo_call_2 = os::ProcessState::String(c->ProcessState);
    auto _eo_call_3 = os::ProcessState::ExitCode(c->ProcessState);
    fmt::Println("Run to os.Stdout:"s, _eo_call_1, _eo_call_2, _eo_call_3);
  }
  fmt::Println("again:"s, exec::Cmd::Run(c));
  c = exec::Command("sh"s, slice<std::string>::of({"-c"s, "echo out; echo err >&2"s}));
  c->Stdout = os::Stdout;
  c->Stderr = os::Stdout;
  fmt::Println("both to os.Stdout:"s, exec::Cmd::Run(c));
  // The child's descriptors 1 and 2 swapped: its standard error is ours.
  c = exec::Command("sh"s, slice<std::string>::of({"-c"s, "echo swapped out; echo swapped err >&2"s}));
  c->Stdout = os::Stderr;
  c->Stderr = os::Stdout;
  fmt::Println("swapped:"s, exec::Cmd::Run(c));
  // A failed copy is the error only when the child exits with status 0.
  c = exec::Command("sh"s, slice<std::string>::of({"-c"s, "echo x"s}));
  c->Stdout = failWriter{};
  fmt::Println("copy failed:"s, exec::Cmd::Run(c));
  c = exec::Command("sh"s, slice<std::string>::of({"-c"s, "echo x; exit 2"s}));
  c->Stdout = failWriter{};
  fmt::Println("copy failed, exit 2:"s, exec::Cmd::Run(c));
  auto so = New<strings::Builder>();
  auto se = New<bytes::Buffer>();
  c = exec::Command("sh"s,
    slice<std::string>::of({"-c"s, "head -c 300000 /dev/zero; head -c 200000 /dev/zero >&2; echo x >&2"s}));
  c->Stdout = so;
  c->Stderr = se;
  {
    auto _eo_call_1 = exec::Cmd::Run(c);
    auto _eo_call_2 = so->Len();
    auto _eo_call_3 = bytes::Buffer::Len(se);
    fmt::Println("separate:"s, _eo_call_1, _eo_call_2, _eo_call_3);
  }
  auto both = New<bytes::Buffer>();
  c = exec::Command("sh"s, slice<std::string>::of({"-c"s, "echo 1; echo 2 >&2; echo 3"s}));
  c->Stdout = both;
  c->Stderr = both;
  {
    auto _eo_call_1 = exec::Cmd::Run(c);
    auto _eo_call_2 = bytes::Buffer::String(both);
    fmt::Printf("shared: %v %q\n"s, _eo_call_1, _eo_call_2);
  }
  c = exec::Command("sh"s, slice<std::string>::of({"-c"s, "echo hidden; exit 1"s}));
  err = exec::Cmd::Run(c);
  fmt::Println("discarded:"s, err, os::ProcessState::Success(c->ProcessState));
  c = exec::Command("true"s, nullptr);
  c->Stdout = both;
  std::tie(std::ignore, err) = exec::Cmd::CombinedOutput(c);
  fmt::Println("Stdout set:"s, err);
  c = exec::Command("true"s, nullptr);
  c->Stderr = both;
  std::tie(std::ignore, err) = exec::Cmd::CombinedOutput(c);
  fmt::Println("Stderr set:"s, err);
  ptr<os::ProcessState> nilState{};
  fmt::Println("nil state:"s, os::ProcessState::String(nilState), os::ProcessState::ExitCode(nilState));

  // Temporary files.
  auto tmp = os::TempDir();
  auto [f, _eo_value_2] = os::CreateTemp(""s, "base"s);
  err = _eo_value_2;
  fmt::Println("CreateTemp:"s, err, strings::HasPrefix(os::File::Name(f), tmp + "/base"s), clean(os::File::Name(f)));
  auto [n, _eo_value_3] = io::Copy(f, strings::NewReader("line 1\nline 2\n"s));
  err = _eo_value_3;
  fmt::Println("Copy:"s, n, err);
  fmt::Println("Close:"s, os::File::Close(f));
  err = os::File::Close(f);
  fmt::Println("Close again:"s, clean(err.Error()), errors::Is(err, os::ErrClosed));
  std::tie(std::ignore, err) = os::File::Write(f, eo::bytes_from_string("x"s));
  fmt::Println("Write:"s, clean(err.Error()), errors::Is(err, os::ErrClosed));
  std::tie(std::ignore, err) = os::File::Read(f, eo::make_slice<uint8_t>(1));
  fmt::Println("Read:"s, clean(err.Error()), errors::Is(err, os::ErrClosed));
  auto [b, _eo_value_4] = os::ReadFile(os::File::Name(f));
  err = _eo_value_4;
  fmt::Printf("ReadFile: %q %v\n"s, b, err);
  fmt::Println("Remove:"s, os::Remove(os::File::Name(f)));
  err = os::Remove(os::File::Name(f));
  fmt::Println("Remove again:"s, clean(err.Error()), errors::Is(err, os::ErrNotExist));
  std::tie(f, err) = os::CreateTemp("testdata"s, "x*.txt"s);
  fmt::Println("pattern:"s, err, clean(os::File::Name(f)));
  os::File::Close(f);
  os::Remove(os::File::Name(f));
  std::tie(f, err) = os::CreateTemp("testdata"s, "a*b*.txt"s);
  fmt::Println("stars:"s, err, clean(os::File::Name(f)));
  os::File::Close(f);
  os::Remove(os::File::Name(f));
  std::tie(f, err) = os::CreateTemp("testdata/"s, "*"s);
  fmt::Println("star:"s, err, clean(os::File::Name(f)));
  os::File::Close(f);
  os::Remove(os::File::Name(f));
  std::tie(std::ignore, err) = os::CreateTemp(""s, "a/b"s);
  fmt::Printf("separator: %v %T\n"s, err, err);
  std::tie(std::ignore, err) = os::CreateTemp("/no/such/dir"s, "x"s);
  fmt::Println("missing dir:"s, clean(err.Error()), errors::Is(err, os::ErrNotExist));
  os::Setenv("TMPDIR"s, "testdata"s);
  fmt::Println("TempDir:"s, os::TempDir());
  std::tie(f, err) = os::CreateTemp(""s, "t"s);
  fmt::Println("TMPDIR:"s, err, clean(os::File::Name(f)));
  os::File::Close(f);
  os::Remove(os::File::Name(f));
  os::Unsetenv("TMPDIR"s);
  fmt::Println("TempDir:"s, os::TempDir());
  fmt::Println("Remove dir:"s, os::Remove("testdata"s));
  fmt::Println("Remove under file:"s, os::Remove("main.go/x"s));
  fmt::Println("Remove empty:"s, os::Remove(""s));
  ptr<os::File> nilFile{};
  fmt::Println("nil Close:"s, os::File::Close(nilFile));

  // raft's diffu.
  auto [a, z] = std::tuple<std::string, std::string>{mustTemp("base"s, "a\nb\nc\n"s), mustTemp("other"s, "a\nB\nc\n"s)};
  std::tie(out, err) = exec::Cmd::CombinedOutput(exec::Command("diff"s, slice<std::string>::of({"-u"s, a, z})));
  os::Remove(a);
  os::Remove(z);
  auto isExit = eo::type_assert_ok<ptr<exec::ExitError>>(err).second;
  fmt::Println("diff:"s, err, isExit);
  for (auto [_eo_range_key, line] : eo::range(strings::Split(eo::string_from_bytes(out), "\n"s))) {
    if (strings::HasPrefix(line, "---"s) || strings::HasPrefix(line, "+++"s)) {
      line = eo::substr(line, 0, 3);
    }
    fmt::Println(" "s, line);
  }
  co_return;
}
