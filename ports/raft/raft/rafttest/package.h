#pragma once

// Package rafttest: the translations of network.go and node.go of upstream/raft/rafttest, which the
// tests of the package use. The interaction_env*.go files of the package are not translated here:
// tests/interaction already runs a copy of them, as package main, against Go.

#include <eo/context.h>
#include <eo/log.h>
#include <eo/math/rand.h>
#include <eo/struct.h>
#include <eo/sync.h>
#include <eo/time.h>

#include <cstdint>
#include <string>
#include <string_view>

#include "go.etcd.io/raft/v3/package.h"
#include "go.etcd.io/raft/v3/raftpb/package.h"
#include "google.golang.org/protobuf/proto/package.h"

using namespace eo;

namespace go_etcd_io_raft_v3_rafttest {

namespace _eo_package = ::go_etcd_io_raft_v3_rafttest;
namespace raft = ::go_etcd_io_raft_v3;
namespace raftpb = ::go_etcd_io_raft_v3_raftpb;
namespace proto = ::google_golang_org_protobuf_proto;

// network.go
struct iface;
struct raftNetwork;
struct conn;
struct delay;
struct nodeNetwork_;
// node.go
struct node;

// a network interface
struct iface : interface<iface> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "rafttest.iface";

  auto send(ptr<raftpb::Message> m) const -> func<>;
  auto recv() const -> func<chan<ptr<raftpb::Message>>>;
  auto disconnect() const -> func<>;
  auto connect() const -> func<>;

  using _eo_methods = eo::methods<eo::method<&iface::send, "send">,
    eo::method<&iface::recv, "recv">,
    eo::method<&iface::disconnect, "disconnect">,
    eo::method<&iface::connect, "connect">>;
};

struct raftNetwork {
  static constexpr std::string_view _eo_name = "rafttest.raftNetwork";

  ptr<math::rand::Rand> rand{};
  sync::Mutex mu{};
  map<uint64_t, bool> disconnected{};
  map<conn, double> dropmap{};
  map<conn, _eo_package::delay> delaymap{};
  map<uint64_t, chan<ptr<raftpb::Message>>> recvQueues{};

  auto operator==(const raftNetwork&) const -> bool = default;

  static auto nodeNetwork(ptr<raftNetwork> rn, uint64_t id) -> iface;
  static auto send(ptr<raftNetwork> rn, ptr<raftpb::Message> m) -> func<>;
  static auto recvFrom(ptr<raftNetwork> rn, uint64_t from) -> func<chan<ptr<raftpb::Message>>>;
  static auto drop(ptr<raftNetwork> rn, uint64_t from, uint64_t to, double rate) -> func<>;
  static auto delay(ptr<raftNetwork> rn, uint64_t from, uint64_t to, time::Duration d, double rate) -> func<>;
  static auto disconnect(ptr<raftNetwork> rn, uint64_t id) -> func<>;
  static auto connect(ptr<raftNetwork> rn, uint64_t id) -> func<>;

  using _eo_methods = eo::methods<eo::method<&raftNetwork::nodeNetwork, "nodeNetwork">,
    eo::method<&raftNetwork::send, "send">,
    eo::method<&raftNetwork::recvFrom, "recvFrom">,
    eo::method<&raftNetwork::drop, "drop">,
    eo::method<&raftNetwork::delay, "delay">,
    eo::method<&raftNetwork::disconnect, "disconnect">,
    eo::method<&raftNetwork::connect, "connect">>;
};

struct conn {
  static constexpr std::string_view _eo_name = "rafttest.conn";

  uint64_t from{};
  uint64_t to{};

  auto operator==(const conn&) const -> bool = default;
};

struct delay {
  static constexpr std::string_view _eo_name = "rafttest.delay";

  time::Duration d{};
  double rate{};

  auto operator==(const delay&) const -> bool = default;
};

// nodeNetwork has the method nodeNetwork, promoted from *raftNetwork, so the struct takes a trailing
// underscore (see Types named like one of their methods).
struct nodeNetwork_ {
  static constexpr std::string_view _eo_name = "rafttest.nodeNetwork";

  uint64_t id{};
  ptr<_eo_package::raftNetwork> raftNetwork{};

  static constexpr eo::field _eo_fields[] = {{}, {.embedded = true}};

  auto operator==(const nodeNetwork_&) const -> bool = default;

  static auto connect(ptr<nodeNetwork_> nt) -> func<>;
  static auto disconnect(ptr<nodeNetwork_> nt) -> func<>;
  static auto send(ptr<nodeNetwork_> nt, ptr<raftpb::Message> m) -> func<>;
  static auto recv(ptr<nodeNetwork_> nt) -> func<chan<ptr<raftpb::Message>>>;
  static auto delay(nodeNetwork_ _eo_receiver, uint64_t from, uint64_t to, time::Duration d, double rate) -> func<>;
  static auto drop(nodeNetwork_ _eo_receiver, uint64_t from, uint64_t to, double rate) -> func<>;
  static auto nodeNetwork(nodeNetwork_ _eo_receiver, uint64_t id) -> iface;
  static auto recvFrom(nodeNetwork_ _eo_receiver, uint64_t from) -> func<chan<ptr<raftpb::Message>>>;

  using _eo_methods = eo::methods<eo::method<&nodeNetwork_::connect, "connect">,
    eo::method<&nodeNetwork_::disconnect, "disconnect">,
    eo::method<&nodeNetwork_::send, "send">,
    eo::method<&nodeNetwork_::recv, "recv">,
    eo::method<&nodeNetwork_::delay, "delay">,
    eo::method<&nodeNetwork_::drop, "drop">,
    eo::method<&nodeNetwork_::nodeNetwork, "nodeNetwork">,
    eo::method<&nodeNetwork_::recvFrom, "recvFrom">>;
};

struct node {
  static constexpr std::string_view _eo_name = "rafttest.node";

  raft::Node Node{};
  uint64_t id{};
  _eo_package::iface iface{};
  chan<eo::empty_struct> stopc{};
  chan<bool> pausec{};

  // stable
  ptr<raft::MemoryStorage> storage{};

  sync::Mutex mu{}; // guards state
  ptr<raftpb::HardState> state{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {}, {}, {}, {}, {}, {}, {}};

  auto operator==(const node&) const -> bool = default;

  static void start(ptr<node> n);
  // stop stops the node. stop a stopped node might panic.
  // All in memory state of node is discarded.
  // All stable MUST be unchanged.
  static auto stop(ptr<node> n) -> func<>;
  // restart restarts the node. restart a started node
  // blocks and might affect the future stop operation.
  static auto restart(ptr<node> n) -> func<>;
  // pause pauses the node.
  // The paused node buffers the received messages and replies
  // all of them when it resumes.
  static auto pause(ptr<node> n) -> func<>;
  // resume resumes the paused node.
  static auto resume(ptr<node> n) -> func<>;
  static auto Advance(node _eo_receiver) -> func<>;
  static auto ApplyConfChange(node _eo_receiver, raftpb::ConfChangeI cc) -> func<ptr<raftpb::ConfState>>;
  static auto Campaign(node _eo_receiver, context::Context ctx) -> func<error>;
  static auto ForgetLeader(node _eo_receiver, context::Context ctx) -> func<error>;
  static auto Propose(node _eo_receiver, context::Context ctx, slice<uint8_t> data) -> func<error>;
  static auto ProposeConfChange(node _eo_receiver, context::Context ctx, raftpb::ConfChangeI cc) -> func<error>;
  static auto ReadIndex(node _eo_receiver, context::Context ctx, slice<uint8_t> rctx) -> func<error>;
  static auto Ready(node _eo_receiver) -> chan<raft::Ready>;
  static auto ReportSnapshot(node _eo_receiver, uint64_t id, raft::SnapshotStatus status) -> func<>;
  static auto ReportUnreachable(node _eo_receiver, uint64_t id) -> func<>;
  static auto Status(node _eo_receiver) -> func<raft::Status>;
  static auto Step(node _eo_receiver, context::Context ctx, ptr<raftpb::Message> msg) -> func<error>;
  static auto Stop(node _eo_receiver) -> func<>;
  static void Tick(node _eo_receiver);
  static auto TransferLeadership(node _eo_receiver, context::Context ctx, uint64_t lead, uint64_t transferee) -> func<>;

  using _eo_methods = eo::methods<eo::method<&node::start, "start">,
    eo::method<&node::stop, "stop">,
    eo::method<&node::restart, "restart">,
    eo::method<&node::pause, "pause">,
    eo::method<&node::resume, "resume">,
    eo::method<&node::Advance, "Advance">,
    eo::method<&node::ApplyConfChange, "ApplyConfChange">,
    eo::method<&node::Campaign, "Campaign">,
    eo::method<&node::ForgetLeader, "ForgetLeader">,
    eo::method<&node::Propose, "Propose">,
    eo::method<&node::ProposeConfChange, "ProposeConfChange">,
    eo::method<&node::ReadIndex, "ReadIndex">,
    eo::method<&node::Ready, "Ready">,
    eo::method<&node::ReportSnapshot, "ReportSnapshot">,
    eo::method<&node::ReportUnreachable, "ReportUnreachable">,
    eo::method<&node::Status, "Status">,
    eo::method<&node::Step, "Step">,
    eo::method<&node::Stop, "Stop">,
    eo::method<&node::Tick, "Tick">,
    eo::method<&node::TransferLeadership, "TransferLeadership">>;
};

// network.go
auto newRaftNetwork(slice<uint64_t> nodes) -> ptr<raftNetwork>;

// node.go
auto startNode(uint64_t id, slice<raft::Peer> peers, iface iface) -> func<ptr<node>>;

} // namespace go_etcd_io_raft_v3_rafttest
