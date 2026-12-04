#pragma once

#include <eo/bufio.h>
#include <eo/encoding/hex.h>
#include <eo/fmt.h>
#include <eo/os.h>
#include <eo/strconv.h>
#include <eo/strings.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

#include "go.etcd.io/raft/v3/package.h"
#include "go.etcd.io/raft/v3/raftpb/package.h"
#include "google.golang.org/protobuf/proto/package.h"

using namespace eo;

namespace github_com_conr2d_raft_tests_cluster_node {

namespace _eo_package = ::github_com_conr2d_raft_tests_cluster_node;
namespace raft = ::go_etcd_io_raft_v3;
namespace raftpb = ::go_etcd_io_raft_v3_raftpb;
namespace proto = ::google_golang_org_protobuf_proto;

struct logger;
struct node;

struct logger {
  static constexpr std::string_view _eo_name = "main.logger";

  ptr<strings::Builder> out{};

  auto operator==(const logger&) const -> bool = default;

  static void printf(ptr<logger> l, std::string lvl, std::string format, slice<any> args);
  static void print(ptr<logger> l, std::string lvl, slice<any> args);
  static void Debug(ptr<logger> l, slice<any> v);
  static void Debugf(ptr<logger> l, std::string format, slice<any> v);
  static void Info(ptr<logger> l, slice<any> v);
  static void Infof(ptr<logger> l, std::string format, slice<any> v);
  static void Warning(ptr<logger> l, slice<any> v);
  static void Warningf(ptr<logger> l, std::string format, slice<any> v);
  static void Error(ptr<logger> l, slice<any> v);
  static void Errorf(ptr<logger> l, std::string format, slice<any> v);
  static void Fatal(ptr<logger> l, slice<any> v);
  static void Fatalf(ptr<logger> l, std::string format, slice<any> v);
  static void Panic(ptr<logger> l, slice<any> v);
  static void Panicf(ptr<logger> l, std::string format, slice<any> v);

  using _eo_methods = eo::methods<eo::method<&logger::printf, "printf">,
    eo::method<&logger::print, "print">,
    eo::method<&logger::Debug, "Debug">,
    eo::method<&logger::Debugf, "Debugf">,
    eo::method<&logger::Info, "Info">,
    eo::method<&logger::Infof, "Infof">,
    eo::method<&logger::Warning, "Warning">,
    eo::method<&logger::Warningf, "Warningf">,
    eo::method<&logger::Error, "Error">,
    eo::method<&logger::Errorf, "Errorf">,
    eo::method<&logger::Fatal, "Fatal">,
    eo::method<&logger::Fatalf, "Fatalf">,
    eo::method<&logger::Panic, "Panic">,
    eo::method<&logger::Panicf, "Panicf">>;
};

struct node {
  static constexpr std::string_view _eo_name = "main.node";

  ptr<raft::RawNode> rn{};
  ptr<raft::MemoryStorage> storage{};
  ptr<strings::Builder> out{};
  // The configuration and the state machine as of the applied index.
  ptr<raftpb::ConfState> confState{};
  uint64_t applied{};
  slice<uint8_t> state{};

  auto operator==(const node&) const -> bool = delete;

  static auto handle(ptr<node> n, slice<std::string> args) -> func<error>;
  static auto processReady(ptr<node> n) -> func<error>;

  using _eo_methods = eo::methods<eo::method<&node::handle, "handle">, eo::method<&node::processReady, "processReady">>;
};

// parseID parses a node ID, which must be valid.
auto parseID(std::string s) -> uint64_t;
// hash is FNV-1a, so that the state of a node prints short.
auto hash(slice<uint8_t> b) -> uint64_t;
auto eo_main() -> func<>;

inline func<> eo_init() {
  static_cast<void>(raft::Logger(ptr<logger>{}));
  co_return;
}

} // namespace github_com_conr2d_raft_tests_cluster_node
