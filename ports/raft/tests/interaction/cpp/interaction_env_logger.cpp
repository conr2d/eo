#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

void RedirectLogger::printf(ptr<RedirectLogger> l, int64_t lvl, std::string format, slice<any> args) {
  if (l->Lvl <= lvl) {
    fmt::Fprint(l, eo::at(lvlNames, lvl), " "s);
    fmt::Fprintf(l, format, eo::spread(args));
    if (auto n = eo::len(format); n > 0 && eo::at(format, n - 1) != 10) {
      RedirectLogger::WriteByte(l, 10);
    }
  }
}

void RedirectLogger::print(ptr<RedirectLogger> l, int64_t lvl, slice<any> args) {
  if (l->Lvl <= lvl) {
    fmt::Fprint(l, eo::at(lvlNames, lvl), " "s);
    fmt::Fprintln(l, eo::spread(args));
  }
}

void RedirectLogger::Debug(ptr<RedirectLogger> l, slice<any> v) {
  RedirectLogger::print(l, 0, v);
}

void RedirectLogger::Debugf(ptr<RedirectLogger> l, std::string format, slice<any> v) {
  RedirectLogger::printf(l, 0, format, v);
}

void RedirectLogger::Info(ptr<RedirectLogger> l, slice<any> v) {
  RedirectLogger::print(l, 1, v);
}

void RedirectLogger::Infof(ptr<RedirectLogger> l, std::string format, slice<any> v) {
  RedirectLogger::printf(l, 1, format, v);
}

void RedirectLogger::Warning(ptr<RedirectLogger> l, slice<any> v) {
  RedirectLogger::print(l, 2, v);
}

void RedirectLogger::Warningf(ptr<RedirectLogger> l, std::string format, slice<any> v) {
  RedirectLogger::printf(l, 2, format, v);
}

void RedirectLogger::Error(ptr<RedirectLogger> l, slice<any> v) {
  RedirectLogger::print(l, 3, v);
}

void RedirectLogger::Errorf(ptr<RedirectLogger> l, std::string format, slice<any> v) {
  RedirectLogger::printf(l, 3, format, v);
}

void RedirectLogger::Fatal(ptr<RedirectLogger> l, slice<any> v) {
  RedirectLogger::print(l, 4, v);
  panic(fmt::Sprint(eo::spread(v)));
}

void RedirectLogger::Fatalf(ptr<RedirectLogger> l, std::string format, slice<any> v) {
  RedirectLogger::printf(l, 4, format, v);
  panic(fmt::Sprintf(format, eo::spread(v)));
}

void RedirectLogger::Panic(ptr<RedirectLogger> l, slice<any> v) {
  RedirectLogger::print(l, 4, v);
  panic(fmt::Sprint(eo::spread(v)));
}

void RedirectLogger::Panicf(ptr<RedirectLogger> l, std::string format, slice<any> v) {
  RedirectLogger::printf(l, 4, format, v);
  // TODO(pavelkalinnikov): catch the panic gracefully in datadriven package.
  // This would allow observing all the intermediate logging while debugging,
  // and testing the cases when panic is expected.
  panic(fmt::Sprintf(format, eo::spread(v)));
}

// Override StringBuilder write methods to silence them under NONE.

auto RedirectLogger::Quiet(ptr<RedirectLogger> l) -> bool {
  return l->Lvl == eo::len(lvlNames) - 1;
}

auto RedirectLogger::Write(ptr<RedirectLogger> l, slice<uint8_t> p) -> std::tuple<int64_t, error> {
  if (RedirectLogger::Quiet(l)) {
    return {0, nullptr};
  }
  return l->Builder->Write(p);
}

auto RedirectLogger::WriteByte(ptr<RedirectLogger> l, uint8_t c) -> error {
  if (RedirectLogger::Quiet(l)) {
    return nullptr;
  }
  return l->Builder->WriteByte(c);
}

auto RedirectLogger::WriteRune(ptr<RedirectLogger> l, int32_t r) -> std::tuple<int64_t, error> {
  if (RedirectLogger::Quiet(l)) {
    return {0, nullptr};
  }
  return l->Builder->WriteRune(r);
}

auto RedirectLogger::WriteString(ptr<RedirectLogger> l, std::string s) -> std::tuple<int64_t, error> {
  if (RedirectLogger::Quiet(l)) {
    return {0, nullptr};
  }
  return l->Builder->WriteString(s);
}

auto RedirectLogger::Cap(RedirectLogger _eo_receiver) -> int64_t {
  return _eo_receiver.Builder->Cap();
}

void RedirectLogger::Grow(RedirectLogger _eo_receiver, int64_t n) {
  return _eo_receiver.Builder->Grow(n);
}

auto RedirectLogger::Len(RedirectLogger _eo_receiver) -> int64_t {
  return _eo_receiver.Builder->Len();
}

void RedirectLogger::Reset(RedirectLogger _eo_receiver) {
  return _eo_receiver.Builder->Reset();
}

auto RedirectLogger::String(RedirectLogger _eo_receiver) -> std::string {
  return _eo_receiver.Builder->String();
}

} // namespace github_com_conr2d_raft_tests_interaction
