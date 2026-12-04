#pragma once

#include <eo/bufio.h>
#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/math.h>
#include <eo/os.h>
#include <eo/reflect.h>
#include <eo/strconv.h>
#include <eo/strings.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

#include "github.com/conr2d/raft/tests/datadriven/package.h"
#include "go.etcd.io/raft/v3/package.h"
#include "go.etcd.io/raft/v3/quorum/package.h"
#include "go.etcd.io/raft/v3/raftpb/package.h"
#include "go.etcd.io/raft/v3/tracker/package.h"
#include "google.golang.org/protobuf/proto/package.h"

using namespace eo;

namespace github_com_conr2d_raft_tests_interaction {

namespace _eo_package = ::github_com_conr2d_raft_tests_interaction;
namespace datadriven = ::github_com_conr2d_raft_tests_datadriven;
namespace raft = ::go_etcd_io_raft_v3;
namespace pb = ::go_etcd_io_raft_v3_raftpb;
namespace quorum = ::go_etcd_io_raft_v3_quorum;
namespace raftpb = ::go_etcd_io_raft_v3_raftpb;
namespace tracker = ::go_etcd_io_raft_v3_tracker;
namespace proto = ::google_golang_org_protobuf_proto;

struct InteractionOpts;
struct Node;
struct InteractionEnv;
struct Storage;
struct snapOverrideStorage;
struct Recipient;
struct logLevels;
struct RedirectLogger;

// Storage is the interface used by InteractionEnv. It is comprised of raft's
// Storage interface plus access to operations that maintain the log and drive
// the Ready handling loop.
struct Storage : interface<Storage> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "main.Storage";

  auto InitialState() const -> std::tuple<ptr<pb::HardState>, ptr<pb::ConfState>, error>;
  auto Entries(uint64_t lo, uint64_t hi, uint64_t maxSize) const -> func<std::tuple<slice<ptr<pb::Entry>>, error>>;
  auto Term(uint64_t i) const -> func<std::tuple<uint64_t, error>>;
  auto LastIndex() const -> func<std::tuple<uint64_t, error>>;
  auto FirstIndex() const -> func<std::tuple<uint64_t, error>>;
  auto Snapshot() const -> func<std::tuple<ptr<pb::Snapshot>, error>>;
  auto SetHardState(ptr<pb::HardState> state) const -> func<error>;
  auto ApplySnapshot(ptr<pb::Snapshot> _eo_arg_0) const -> func<error>;
  auto Compact(uint64_t newFirstIndex) const -> func<error>;
  auto Append(slice<ptr<pb::Entry>> _eo_arg_0) const -> func<error>;

  using _eo_methods = eo::methods<eo::method<&Storage::InitialState, "InitialState">,
    eo::method<&Storage::Entries, "Entries">,
    eo::method<&Storage::Term, "Term">,
    eo::method<&Storage::LastIndex, "LastIndex">,
    eo::method<&Storage::FirstIndex, "FirstIndex">,
    eo::method<&Storage::Snapshot, "Snapshot">,
    eo::method<&Storage::SetHardState, "SetHardState">,
    eo::method<&Storage::ApplySnapshot, "ApplySnapshot">,
    eo::method<&Storage::Compact, "Compact">,
    eo::method<&Storage::Append, "Append">>;
};

// InteractionOpts groups the options for an InteractionEnv.
struct InteractionOpts {
  static constexpr std::string_view _eo_name = "main.InteractionOpts";

  fn<void(ptr<raft::Config>)> OnConfig{};

  // SetRandomizedElectionTimeout is used to plumb this function down from the
  // raft test package.
  fn<void(ptr<raft::RawNode>, int64_t)> SetRandomizedElectionTimeout{};

  auto operator==(const InteractionOpts&) const -> bool = default;
};

// Node is a member of a raft group tested via an InteractionEnv.
struct Node {
  static constexpr std::string_view _eo_name = "main.Node";

  ptr<raft::RawNode> RawNode{};
  _eo_package::Storage Storage{};

  ptr<raft::Config> Config{};
  slice<ptr<pb::Message>> AppendWork{}; // []MsgStorageAppend
  slice<ptr<pb::Message>> ApplyWork{}; // []MsgStorageApply
  slice<ptr<pb::Snapshot>> History{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {.embedded = true}, {}, {}, {}, {}};

  auto operator==(const Node&) const -> bool = default;

  static auto Advance(Node _eo_receiver, raft::Ready _eo_arg_0) -> func<>;
  static auto Append(Node _eo_receiver, slice<ptr<pb::Entry>> _eo_arg_0) -> func<error>;
  static auto ApplyConfChange(Node _eo_receiver, pb::ConfChangeI cc) -> func<ptr<pb::ConfState>>;
  static auto ApplySnapshot(Node _eo_receiver, ptr<pb::Snapshot> _eo_arg_0) -> func<error>;
  static auto BasicStatus(Node _eo_receiver) -> raft::BasicStatus;
  static auto Bootstrap(Node _eo_receiver, slice<raft::Peer> peers) -> func<error>;
  static auto Campaign(Node _eo_receiver) -> func<error>;
  static auto Compact(Node _eo_receiver, uint64_t newFirstIndex) -> func<error>;
  static auto Entries(
    Node _eo_receiver, uint64_t lo, uint64_t hi, uint64_t maxSize) -> func<std::tuple<slice<ptr<pb::Entry>>, error>>;
  static auto FirstIndex(Node _eo_receiver) -> func<std::tuple<uint64_t, error>>;
  static auto ForgetLeader(Node _eo_receiver) -> func<error>;
  static auto HasReady(Node _eo_receiver) -> bool;
  static auto InitialState(Node _eo_receiver) -> std::tuple<ptr<pb::HardState>, ptr<pb::ConfState>, error>;
  static auto LastIndex(Node _eo_receiver) -> func<std::tuple<uint64_t, error>>;
  static auto Propose(Node _eo_receiver, slice<uint8_t> data) -> func<error>;
  static auto ProposeConfChange(Node _eo_receiver, pb::ConfChangeI cc) -> func<error>;
  static auto ReadIndex(Node _eo_receiver, slice<uint8_t> rctx) -> func<>;
  static auto Ready(Node _eo_receiver) -> func<raft::Ready>;
  static auto ReportSnapshot(Node _eo_receiver, uint64_t id, raft::SnapshotStatus status) -> func<>;
  static auto ReportUnreachable(Node _eo_receiver, uint64_t id) -> func<>;
  static auto SetHardState(Node _eo_receiver, ptr<pb::HardState> state) -> func<error>;
  static auto Snapshot(Node _eo_receiver) -> func<std::tuple<ptr<pb::Snapshot>, error>>;
  static auto Status(Node _eo_receiver) -> func<raft::Status>;
  static auto Step(Node _eo_receiver, ptr<pb::Message> m) -> func<error>;
  static auto Term(Node _eo_receiver, uint64_t i) -> func<std::tuple<uint64_t, error>>;
  static auto Tick(Node _eo_receiver) -> func<>;
  static void TickQuiesced(Node _eo_receiver);
  static auto TransferLeader(Node _eo_receiver, uint64_t transferee) -> func<>;
  static auto WithProgress(Node _eo_receiver,
    fn<void(uint64_t, raft::ProgressType, tracker::Progress)> visitor) -> func<>;
  static auto acceptReady(Node _eo_receiver, raft::Ready rd) -> func<>;
  static auto applyUnstableEntries(Node _eo_receiver) -> bool;
  static auto readyWithoutAccept(Node _eo_receiver) -> func<raft::Ready>;

  using _eo_methods = eo::methods<eo::method<&Node::Advance, "Advance">,
    eo::method<&Node::Append, "Append">,
    eo::method<&Node::ApplyConfChange, "ApplyConfChange">,
    eo::method<&Node::ApplySnapshot, "ApplySnapshot">,
    eo::method<&Node::BasicStatus, "BasicStatus">,
    eo::method<&Node::Bootstrap, "Bootstrap">,
    eo::method<&Node::Campaign, "Campaign">,
    eo::method<&Node::Compact, "Compact">,
    eo::method<&Node::Entries, "Entries">,
    eo::method<&Node::FirstIndex, "FirstIndex">,
    eo::method<&Node::ForgetLeader, "ForgetLeader">,
    eo::method<&Node::HasReady, "HasReady">,
    eo::method<&Node::InitialState, "InitialState">,
    eo::method<&Node::LastIndex, "LastIndex">,
    eo::method<&Node::Propose, "Propose">,
    eo::method<&Node::ProposeConfChange, "ProposeConfChange">,
    eo::method<&Node::ReadIndex, "ReadIndex">,
    eo::method<&Node::Ready, "Ready">,
    eo::method<&Node::ReportSnapshot, "ReportSnapshot">,
    eo::method<&Node::ReportUnreachable, "ReportUnreachable">,
    eo::method<&Node::SetHardState, "SetHardState">,
    eo::method<&Node::Snapshot, "Snapshot">,
    eo::method<&Node::Status, "Status">,
    eo::method<&Node::Step, "Step">,
    eo::method<&Node::Term, "Term">,
    eo::method<&Node::Tick, "Tick">,
    eo::method<&Node::TickQuiesced, "TickQuiesced">,
    eo::method<&Node::TransferLeader, "TransferLeader">,
    eo::method<&Node::WithProgress, "WithProgress">,
    eo::method<&Node::acceptReady, "acceptReady">,
    eo::method<&Node::applyUnstableEntries, "applyUnstableEntries">,
    eo::method<&Node::readyWithoutAccept, "readyWithoutAccept">>;
};

// InteractionEnv facilitates testing of complex interactions between the
// members of a raft group.
struct InteractionEnv {
  static constexpr std::string_view _eo_name = "main.InteractionEnv";

  ptr<InteractionOpts> Options{};
  slice<Node> Nodes{};
  slice<ptr<pb::Message>> Messages{}; // in-flight messages

  ptr<RedirectLogger> Output{};

  auto operator==(const InteractionEnv&) const -> bool = default;

  static auto withIndent(ptr<InteractionEnv> env, fn<func<>()> f) -> func<>;
  static auto Handle(ptr<InteractionEnv> env, datadriven::TestData d) -> func<std::string>;
  static auto handleAddNodes(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto AddNodes(ptr<InteractionEnv> env, int64_t n, raft::Config cfg, ptr<pb::Snapshot> snap) -> func<error>;
  static auto handleCampaign(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto Campaign(ptr<InteractionEnv> env, int64_t idx) -> func<error>;
  static auto handleCompact(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto Compact(ptr<InteractionEnv> env, int64_t idx, uint64_t newFirstIndex) -> func<error>;
  static auto handleDeliverMsgs(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto DeliverMsgs(ptr<InteractionEnv> env, raftpb::MessageType typ, slice<Recipient> rs) -> func<int64_t>;
  static auto handleForgetLeader(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto ForgetLeader(ptr<InteractionEnv> env, int64_t idx) -> func<>;
  static auto handleLogLevel(ptr<InteractionEnv> env, datadriven::TestData d) -> error;
  static auto LogLevel(ptr<InteractionEnv> env, std::string name) -> error;
  static auto handleProcessAppendThread(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto ProcessAppendThread(ptr<InteractionEnv> env, int64_t idx) -> func<error>;
  static auto handleProcessApplyThread(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto ProcessApplyThread(ptr<InteractionEnv> env, int64_t idx) -> func<error>;
  static auto handleProcessReady(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto ProcessReady(ptr<InteractionEnv> env, int64_t idx) -> func<error>;
  static auto handleProposeConfChange(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto ProposeConfChange(ptr<InteractionEnv> env, int64_t idx, raftpb::ConfChangeI c) -> func<error>;
  static auto handlePropose(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto Propose(ptr<InteractionEnv> env, int64_t idx, slice<uint8_t> data) -> func<error>;
  static auto handleRaftLog(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto RaftLog(ptr<InteractionEnv> env, int64_t idx) -> func<error>;
  static auto handleRaftState(ptr<InteractionEnv> env) -> func<error>;
  static auto handleReportUnreachable(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto handleSendSnapshot(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto SendSnapshot(ptr<InteractionEnv> env, int64_t fromIdx, int64_t toIdx) -> func<error>;
  static auto handleSetRandomizedElectionTimeout(ptr<InteractionEnv> env, datadriven::TestData d) -> error;
  static auto handleStabilize(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto Stabilize(ptr<InteractionEnv> env, slice<int64_t> idxs) -> func<error>;
  static auto handleStatus(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto Status(ptr<InteractionEnv> env, int64_t idx) -> func<error>;
  static auto handleTickElection(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto handleTickHeartbeat(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto Tick(ptr<InteractionEnv> env, int64_t idx, int64_t num) -> func<error>;
  static auto handleTransferLeadership(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error>;
  static auto transferLeadership(ptr<InteractionEnv> env, uint64_t from, uint64_t to) -> func<error>;

  using _eo_methods = eo::methods<eo::method<&InteractionEnv::withIndent, "withIndent">,
    eo::method<&InteractionEnv::Handle, "Handle">,
    eo::method<&InteractionEnv::handleAddNodes, "handleAddNodes">,
    eo::method<&InteractionEnv::AddNodes, "AddNodes">,
    eo::method<&InteractionEnv::handleCampaign, "handleCampaign">,
    eo::method<&InteractionEnv::Campaign, "Campaign">,
    eo::method<&InteractionEnv::handleCompact, "handleCompact">,
    eo::method<&InteractionEnv::Compact, "Compact">,
    eo::method<&InteractionEnv::handleDeliverMsgs, "handleDeliverMsgs">,
    eo::method<&InteractionEnv::DeliverMsgs, "DeliverMsgs">,
    eo::method<&InteractionEnv::handleForgetLeader, "handleForgetLeader">,
    eo::method<&InteractionEnv::ForgetLeader, "ForgetLeader">,
    eo::method<&InteractionEnv::handleLogLevel, "handleLogLevel">,
    eo::method<&InteractionEnv::LogLevel, "LogLevel">,
    eo::method<&InteractionEnv::handleProcessAppendThread, "handleProcessAppendThread">,
    eo::method<&InteractionEnv::ProcessAppendThread, "ProcessAppendThread">,
    eo::method<&InteractionEnv::handleProcessApplyThread, "handleProcessApplyThread">,
    eo::method<&InteractionEnv::ProcessApplyThread, "ProcessApplyThread">,
    eo::method<&InteractionEnv::handleProcessReady, "handleProcessReady">,
    eo::method<&InteractionEnv::ProcessReady, "ProcessReady">,
    eo::method<&InteractionEnv::handleProposeConfChange, "handleProposeConfChange">,
    eo::method<&InteractionEnv::ProposeConfChange, "ProposeConfChange">,
    eo::method<&InteractionEnv::handlePropose, "handlePropose">,
    eo::method<&InteractionEnv::Propose, "Propose">,
    eo::method<&InteractionEnv::handleRaftLog, "handleRaftLog">,
    eo::method<&InteractionEnv::RaftLog, "RaftLog">,
    eo::method<&InteractionEnv::handleRaftState, "handleRaftState">,
    eo::method<&InteractionEnv::handleReportUnreachable, "handleReportUnreachable">,
    eo::method<&InteractionEnv::handleSendSnapshot, "handleSendSnapshot">,
    eo::method<&InteractionEnv::SendSnapshot, "SendSnapshot">,
    eo::method<&InteractionEnv::handleSetRandomizedElectionTimeout, "handleSetRandomizedElectionTimeout">,
    eo::method<&InteractionEnv::handleStabilize, "handleStabilize">,
    eo::method<&InteractionEnv::Stabilize, "Stabilize">,
    eo::method<&InteractionEnv::handleStatus, "handleStatus">,
    eo::method<&InteractionEnv::Status, "Status">,
    eo::method<&InteractionEnv::handleTickElection, "handleTickElection">,
    eo::method<&InteractionEnv::handleTickHeartbeat, "handleTickHeartbeat">,
    eo::method<&InteractionEnv::Tick, "Tick">,
    eo::method<&InteractionEnv::handleTransferLeadership, "handleTransferLeadership">,
    eo::method<&InteractionEnv::transferLeadership, "transferLeadership">>;
};

struct snapOverrideStorage {
  static constexpr std::string_view _eo_name = "main.snapOverrideStorage";

  _eo_package::Storage Storage{};
  fn<std::tuple<ptr<pb::Snapshot>, error>()> snapshotOverride{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {}};

  auto operator==(const snapOverrideStorage&) const -> bool = default;

  static auto Snapshot(snapOverrideStorage s) -> func<std::tuple<ptr<pb::Snapshot>, error>>;
  static auto Append(snapOverrideStorage _eo_receiver, slice<ptr<pb::Entry>> _eo_arg_0) -> func<error>;
  static auto ApplySnapshot(snapOverrideStorage _eo_receiver, ptr<pb::Snapshot> _eo_arg_0) -> func<error>;
  static auto Compact(snapOverrideStorage _eo_receiver, uint64_t newFirstIndex) -> func<error>;
  static auto Entries(snapOverrideStorage _eo_receiver,
    uint64_t lo,
    uint64_t hi,
    uint64_t maxSize) -> func<std::tuple<slice<ptr<pb::Entry>>, error>>;
  static auto FirstIndex(snapOverrideStorage _eo_receiver) -> func<std::tuple<uint64_t, error>>;
  static auto InitialState(
    snapOverrideStorage _eo_receiver) -> std::tuple<ptr<pb::HardState>, ptr<pb::ConfState>, error>;
  static auto LastIndex(snapOverrideStorage _eo_receiver) -> func<std::tuple<uint64_t, error>>;
  static auto SetHardState(snapOverrideStorage _eo_receiver, ptr<pb::HardState> state) -> func<error>;
  static auto Term(snapOverrideStorage _eo_receiver, uint64_t i) -> func<std::tuple<uint64_t, error>>;

  using _eo_methods = eo::methods<eo::method<&snapOverrideStorage::Snapshot, "Snapshot">,
    eo::method<&snapOverrideStorage::Append, "Append">,
    eo::method<&snapOverrideStorage::ApplySnapshot, "ApplySnapshot">,
    eo::method<&snapOverrideStorage::Compact, "Compact">,
    eo::method<&snapOverrideStorage::Entries, "Entries">,
    eo::method<&snapOverrideStorage::FirstIndex, "FirstIndex">,
    eo::method<&snapOverrideStorage::InitialState, "InitialState">,
    eo::method<&snapOverrideStorage::LastIndex, "LastIndex">,
    eo::method<&snapOverrideStorage::SetHardState, "SetHardState">,
    eo::method<&snapOverrideStorage::Term, "Term">>;
};

struct Recipient {
  static constexpr std::string_view _eo_name = "main.Recipient";

  uint64_t ID{};
  bool Drop{};

  auto operator==(const Recipient&) const -> bool = default;
};

struct logLevels : eo::defined<logLevels, std::array<std::string, 6>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "main.logLevels";
};

struct RedirectLogger {
  static constexpr std::string_view _eo_name = "main.RedirectLogger";

  ptr<strings::Builder> Builder{};
  int64_t Lvl{}; // 0 = DEBUG, 1 = INFO, 2 = WARNING, 3 = ERROR, 4 = FATAL, 5 = NONE

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {}};

  auto operator==(const RedirectLogger&) const -> bool = default;

  static void printf(ptr<RedirectLogger> l, int64_t lvl, std::string format, slice<any> args);
  static void print(ptr<RedirectLogger> l, int64_t lvl, slice<any> args);
  static void Debug(ptr<RedirectLogger> l, slice<any> v);
  static void Debugf(ptr<RedirectLogger> l, std::string format, slice<any> v);
  static void Info(ptr<RedirectLogger> l, slice<any> v);
  static void Infof(ptr<RedirectLogger> l, std::string format, slice<any> v);
  static void Warning(ptr<RedirectLogger> l, slice<any> v);
  static void Warningf(ptr<RedirectLogger> l, std::string format, slice<any> v);
  static void Error(ptr<RedirectLogger> l, slice<any> v);
  static void Errorf(ptr<RedirectLogger> l, std::string format, slice<any> v);
  static void Fatal(ptr<RedirectLogger> l, slice<any> v);
  static void Fatalf(ptr<RedirectLogger> l, std::string format, slice<any> v);
  static void Panic(ptr<RedirectLogger> l, slice<any> v);
  static void Panicf(ptr<RedirectLogger> l, std::string format, slice<any> v);
  static auto Quiet(ptr<RedirectLogger> l) -> bool;
  static auto Write(ptr<RedirectLogger> l, slice<uint8_t> p) -> std::tuple<int64_t, error>;
  static auto WriteByte(ptr<RedirectLogger> l, uint8_t c) -> error;
  static auto WriteRune(ptr<RedirectLogger> l, int32_t r) -> std::tuple<int64_t, error>;
  static auto WriteString(ptr<RedirectLogger> l, std::string s) -> std::tuple<int64_t, error>;
  static auto Cap(RedirectLogger _eo_receiver) -> int64_t;
  static void Grow(RedirectLogger _eo_receiver, int64_t n);
  static auto Len(RedirectLogger _eo_receiver) -> int64_t;
  static void Reset(RedirectLogger _eo_receiver);
  static auto String(RedirectLogger _eo_receiver) -> std::string;

  using _eo_methods = eo::methods<eo::method<&RedirectLogger::printf, "printf">,
    eo::method<&RedirectLogger::print, "print">,
    eo::method<&RedirectLogger::Debug, "Debug">,
    eo::method<&RedirectLogger::Debugf, "Debugf">,
    eo::method<&RedirectLogger::Info, "Info">,
    eo::method<&RedirectLogger::Infof, "Infof">,
    eo::method<&RedirectLogger::Warning, "Warning">,
    eo::method<&RedirectLogger::Warningf, "Warningf">,
    eo::method<&RedirectLogger::Error, "Error">,
    eo::method<&RedirectLogger::Errorf, "Errorf">,
    eo::method<&RedirectLogger::Fatal, "Fatal">,
    eo::method<&RedirectLogger::Fatalf, "Fatalf">,
    eo::method<&RedirectLogger::Panic, "Panic">,
    eo::method<&RedirectLogger::Panicf, "Panicf">,
    eo::method<&RedirectLogger::Quiet, "Quiet">,
    eo::method<&RedirectLogger::Write, "Write">,
    eo::method<&RedirectLogger::WriteByte, "WriteByte">,
    eo::method<&RedirectLogger::WriteRune, "WriteRune">,
    eo::method<&RedirectLogger::WriteString, "WriteString">,
    eo::method<&RedirectLogger::Cap, "Cap">,
    eo::method<&RedirectLogger::Grow, "Grow">,
    eo::method<&RedirectLogger::Len, "Len">,
    eo::method<&RedirectLogger::Reset, "Reset">,
    eo::method<&RedirectLogger::String, "String">>;
};

inline auto Storage::InitialState() const -> std::tuple<ptr<pb::HardState>, ptr<pb::ConfState>, error> {
  return _eo_call<&Storage::InitialState>();
}

inline auto Storage::Entries(
  uint64_t lo, uint64_t hi, uint64_t maxSize) const -> func<std::tuple<slice<ptr<pb::Entry>>, error>> {
  return _eo_call<&Storage::Entries>(lo, hi, maxSize);
}

inline auto Storage::Term(uint64_t i) const -> func<std::tuple<uint64_t, error>> {
  return _eo_call<&Storage::Term>(i);
}

inline auto Storage::LastIndex() const -> func<std::tuple<uint64_t, error>> {
  return _eo_call<&Storage::LastIndex>();
}

inline auto Storage::FirstIndex() const -> func<std::tuple<uint64_t, error>> {
  return _eo_call<&Storage::FirstIndex>();
}

inline auto Storage::Snapshot() const -> func<std::tuple<ptr<pb::Snapshot>, error>> {
  return _eo_call<&Storage::Snapshot>();
}

inline auto Storage::SetHardState(ptr<pb::HardState> state) const -> func<error> {
  return _eo_call<&Storage::SetHardState>(state);
}

inline auto Storage::ApplySnapshot(ptr<pb::Snapshot> _eo_arg_0) const -> func<error> {
  return _eo_call<&Storage::ApplySnapshot>(_eo_arg_0);
}

inline auto Storage::Compact(uint64_t newFirstIndex) const -> func<error> {
  return _eo_call<&Storage::Compact>(newFirstIndex);
}

inline auto Storage::Append(slice<ptr<pb::Entry>> _eo_arg_0) const -> func<error> {
  return _eo_call<&Storage::Append>(_eo_arg_0);
}

// NewInteractionEnv initializes an InteractionEnv. opts may be nil.
auto NewInteractionEnv(ptr<InteractionOpts> opts) -> ptr<InteractionEnv>;
// raftConfigStub sets up a raft.Config stub with reasonable testing defaults.
// In particular, no limits are set. It is not a complete config: ID and Storage
// must be set for each node using the stub as a template.
auto raftConfigStub() -> raft::Config;
auto defaultEntryFormatter(slice<uint8_t> b) -> std::string;
auto firstAsInt(datadriven::TestData d) -> int64_t;
auto firstAsNodeIdx(datadriven::TestData d) -> int64_t;
auto nodeIdxs(datadriven::TestData d) -> slice<int64_t>;
auto processAppend(
  ptr<Node> n, ptr<raftpb::HardState> st, slice<ptr<raftpb::Entry>> ents, ptr<raftpb::Snapshot> snap) -> func<error>;
auto processApply(ptr<Node> n, slice<ptr<raftpb::Entry>> ents) -> func<error>;
// isVoter checks whether node id is in the voter list within st.
auto isVoter(uint64_t id, raft::Status st) -> bool;
// splitMsgs extracts messages for the given recipient of the given type (-1 for
// all types) from msgs, and returns them along with the remainder of msgs.
auto splitMsgs(slice<ptr<raftpb::Message>> msgs,
  uint64_t to,
  raftpb::MessageType typ,
  bool drop) -> std::tuple<slice<ptr<raftpb::Message>>, slice<ptr<raftpb::Message>>>;
// Don't drop local messages, which require reliable delivery.
auto isLocalMsg(ptr<raftpb::Message> msg) -> bool;
void setRandomizedElectionTimeout(ptr<raft::RawNode> rn, int64_t v);
auto eo_main() -> func<>;

inline logLevels lvlNames{};

inline func<> eo_init() {
  static_cast<void>(raft::Storage(snapOverrideStorage{}));
  lvlNames = std::array<std::string, 6>{"DEBUG"s, "INFO"s, "WARN"s, "ERROR"s, "FATAL"s, "NONE"s};
  static_cast<void>(raft::Logger(ptr<RedirectLogger>{}));
  co_return;
}

} // namespace github_com_conr2d_raft_tests_interaction
