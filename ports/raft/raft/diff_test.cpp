//@L diff_test.go:1
#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

auto diffu(std::string a, std::string b) -> std::string {
  std::string _eo_result_0{};
  eo_defer_scope;
  if (a == b) {
    _eo_result_0 = ""s;
    eo_defer_run;
    return _eo_result_0;
  }
  auto [aname, bname] = std::tuple<std::string, std::string>{mustTemp("base"s, a), mustTemp("other"s, b)};
  try {
    auto _eo_defer_arg_0_0 = aname;
    eo_defer([=] { os::Remove(_eo_defer_arg_0_0); });
    auto _eo_defer_arg_1_0 = bname;
    eo_defer([=] { os::Remove(_eo_defer_arg_1_0); });
    auto cmd = exec::Command("diff"s, slice<std::string>::of({"-u"s, aname, bname}));
    auto [buf, err] = exec::Cmd::CombinedOutput(cmd);
    if (err != nullptr) {
      if (auto ok = eo::type_assert_ok<ptr<exec::ExitError>>(err).second; ok) {
        // do nothing
        _eo_result_0 = eo::string_from_bytes(buf);
        eo_defer_run;
        return _eo_result_0;
      }
      panic(err);
    }
    _eo_result_0 = eo::string_from_bytes(buf);
    eo_defer_run;
    return _eo_result_0;
  } catch (...) {
    eo_defer_panic;
  }
  return _eo_result_0;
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

auto ltoa(ptr<raftLog> l) -> func<std::string> {
  auto _eo_call_0 = co_await raftLog::lastIndex(l);
  auto s = fmt::Sprintf("lastIndex: %d\n"s, _eo_call_0);
  s += fmt::Sprintf("applied:  %d\n"s, l->applied);
  s += fmt::Sprintf("applying:  %d\n"s, l->applying);
  for (auto [i, e] : eo::range(co_await raftLog::allEntries(l))) {
    // TODO: after migrating to protoc-gen-go, marsh entry using code like below,
    //  es, _ := proto.MarshalOptions{Deterministic: true}.Marshal(e)
    s += fmt::Sprintf("#%d: %+v\n"s, i, pb::Entry::String(e));
  }
  co_return s;
}

} // namespace go_etcd_io_raft_v3
