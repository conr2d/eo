#pragma once

// The declarations of the test files of package raft, the _test.go files of upstream/raft that are
// in package raft. Go compiles them into the package for go test, so they see its unexported names.
// The test build's package initialization runs the InitOrder entries of the test files after those of
// the package, which they come after in Go, in eo_init_test.

#include "go.etcd.io/raft/v3/package.h"

#include <eo/math/rand.h>
#include <eo/os/exec.h>
#include <eo/testing.h>

#include "github.com/stretchr/testify/assert/package.h"
#include "github.com/stretchr/testify/require/package.h"

namespace go_etcd_io_raft_v3 {

namespace assert = ::github_com_stretchr_testify_assert;
namespace require = ::github_com_stretchr_testify_require;

struct index;

// index is a helper type for generating slices of pb.Entry. The value of index
// is the first entry index in the generated slices.
struct index : eo::defined<index, uint64_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "raft.index";

  // terms generates a slice of entries at indices [index, index+len(terms)), with
  // the given terms of each entry. Terms must be non-decreasing.
  static auto terms(index i, slice<uint64_t> terms) -> slice<ptr<pb::Entry>>;
  // termRange generates a slice of to-from entries, at consecutive indices
  // starting from i, and consecutive terms in [from, to).
  static auto termRange(index i, uint64_t from, uint64_t to) -> slice<ptr<pb::Entry>>;

  using _eo_methods = eo::methods<eo::method<&index::terms, "terms">, eo::method<&index::termRange, "termRange">>;
};

// diff_test.go
auto diffu(std::string a, std::string b) -> std::string;
auto mustTemp(std::string pre, std::string body) -> std::string;
auto ltoa(ptr<raftLog> l) -> func<std::string>;

// example_test.go
void applyToStore(slice<ptr<pb::Entry>> _eo_arg_0);
void sendMessages(slice<ptr<pb::Message>> _eo_arg_0);
void saveStateToDisk(ptr<pb::HardState> _eo_arg_0);
void saveToDisk(slice<ptr<pb::Entry>> _eo_arg_0);
// ExampleNode is compiled, as go test compiles it, and not run: it has no output comment.
auto ExampleNode() -> func<>;

// log_test.go
auto TestFindConflict(ptr<testing::T> t) -> func<>;
auto TestFindConflictByTerm(ptr<testing::T> t) -> func<>;
auto TestIsUpToDate(ptr<testing::T> t) -> func<>;
auto TestAppend(ptr<testing::T> t) -> func<>;
auto TestLogMaybeAppend(ptr<testing::T> t) -> func<>;
auto TestCompactionSideEffects(ptr<testing::T> t) -> func<>;
auto TestHasNextCommittedEnts(ptr<testing::T> t) -> func<>;
auto TestNextCommittedEnts(ptr<testing::T> t) -> func<>;
auto TestAcceptApplying(ptr<testing::T> t) -> func<>;
auto TestAppliedTo(ptr<testing::T> t) -> func<>;
auto TestNextUnstableEnts(ptr<testing::T> t) -> func<>;
auto TestCommitTo(ptr<testing::T> t) -> func<>;
auto TestStableTo(ptr<testing::T> t) -> func<>;
auto TestStableToWithSnap(ptr<testing::T> t) -> func<>;
auto TestCompaction(ptr<testing::T> t) -> func<>;
auto TestLogRestore(ptr<testing::T> t) -> func<>;
auto TestIsOutOfBounds(ptr<testing::T> t) -> func<>;
auto TestTerm(ptr<testing::T> t) -> func<>;
auto TestTermWithUnstableSnapshot(ptr<testing::T> t) -> func<>;
auto TestSlice(ptr<testing::T> t) -> func<>;
auto TestScan(ptr<testing::T> t) -> func<>;
auto mustTerm(uint64_t term, error err) -> uint64_t;

// log_unstable_test.go
auto TestUnstableMaybeFirstIndex(ptr<testing::T> t) -> func<>;
auto TestMaybeLastIndex(ptr<testing::T> t) -> func<>;
auto TestUnstableMaybeTerm(ptr<testing::T> t) -> func<>;
auto TestUnstableRestore(ptr<testing::T> t) -> func<>;
auto TestUnstableNextEntries(ptr<testing::T> t) -> func<>;
auto TestUnstableNextSnapshot(ptr<testing::T> t) -> func<>;
auto TestUnstableAcceptInProgress(ptr<testing::T> t) -> func<>;
auto TestUnstableStableTo(ptr<testing::T> t) -> func<>;
auto TestUnstableTruncateAndAppend(ptr<testing::T> t) -> func<>;

// node_bench_test.go
auto BenchmarkOneNode(ptr<testing::B> b) -> func<>;

// node_test.go
auto readyWithTimeout(Node n) -> func<Ready>;
auto TestNodeStep(ptr<testing::T> t) -> func<>;
auto TestNodeStepUnblock(ptr<testing::T> t) -> func<>;
auto TestNodePropose(ptr<testing::T> t) -> func<>;

struct ignoreSizeHintMemStorage;

struct ignoreSizeHintMemStorage {
  static constexpr std::string_view _eo_name = "raft.ignoreSizeHintMemStorage";

  ptr<_eo_package::MemoryStorage> MemoryStorage{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}};

  auto operator==(const ignoreSizeHintMemStorage&) const -> bool = default;

  static auto Entries(ptr<ignoreSizeHintMemStorage> s,
    uint64_t lo,
    uint64_t hi,
    uint64_t _eo_arg_2) -> func<std::tuple<slice<ptr<pb::Entry>>, error>>;
  static auto Append(ignoreSizeHintMemStorage _eo_receiver, slice<ptr<pb::Entry>> entries) -> func<error>;
  static auto ApplySnapshot(ignoreSizeHintMemStorage _eo_receiver, ptr<pb::Snapshot> snap) -> func<error>;
  static auto Compact(ignoreSizeHintMemStorage _eo_receiver, uint64_t compactIndex) -> func<error>;
  static auto CreateSnapshot(ignoreSizeHintMemStorage _eo_receiver,
    uint64_t i,
    ptr<pb::ConfState> cs,
    slice<uint8_t> data) -> func<std::tuple<ptr<pb::Snapshot>, error>>;
  static auto FirstIndex(ignoreSizeHintMemStorage _eo_receiver) -> func<std::tuple<uint64_t, error>>;
  static auto InitialState(
    ignoreSizeHintMemStorage _eo_receiver) -> std::tuple<ptr<pb::HardState>, ptr<pb::ConfState>, error>;
  static auto LastIndex(ignoreSizeHintMemStorage _eo_receiver) -> func<std::tuple<uint64_t, error>>;
  static auto Lock(ignoreSizeHintMemStorage _eo_receiver) -> func<>;
  static auto SetHardState(ignoreSizeHintMemStorage _eo_receiver, ptr<pb::HardState> st) -> func<error>;
  static auto Snapshot(ignoreSizeHintMemStorage _eo_receiver) -> func<std::tuple<ptr<pb::Snapshot>, error>>;
  static auto Term(ignoreSizeHintMemStorage _eo_receiver, uint64_t i) -> func<std::tuple<uint64_t, error>>;
  static auto TryLock(ignoreSizeHintMemStorage _eo_receiver) -> bool;
  static void Unlock(ignoreSizeHintMemStorage _eo_receiver);
  static auto firstIndex(ignoreSizeHintMemStorage _eo_receiver) -> uint64_t;
  static auto lastIndex(ignoreSizeHintMemStorage _eo_receiver) -> uint64_t;

  using _eo_methods = eo::methods<eo::method<&ignoreSizeHintMemStorage::Entries, "Entries">,
    eo::method<&ignoreSizeHintMemStorage::Append, "Append">,
    eo::method<&ignoreSizeHintMemStorage::ApplySnapshot, "ApplySnapshot">,
    eo::method<&ignoreSizeHintMemStorage::Compact, "Compact">,
    eo::method<&ignoreSizeHintMemStorage::CreateSnapshot, "CreateSnapshot">,
    eo::method<&ignoreSizeHintMemStorage::FirstIndex, "FirstIndex">,
    eo::method<&ignoreSizeHintMemStorage::InitialState, "InitialState">,
    eo::method<&ignoreSizeHintMemStorage::LastIndex, "LastIndex">,
    eo::method<&ignoreSizeHintMemStorage::Lock, "Lock">,
    eo::method<&ignoreSizeHintMemStorage::SetHardState, "SetHardState">,
    eo::method<&ignoreSizeHintMemStorage::Snapshot, "Snapshot">,
    eo::method<&ignoreSizeHintMemStorage::Term, "Term">,
    eo::method<&ignoreSizeHintMemStorage::TryLock, "TryLock">,
    eo::method<&ignoreSizeHintMemStorage::Unlock, "Unlock">,
    eo::method<&ignoreSizeHintMemStorage::firstIndex, "firstIndex">,
    eo::method<&ignoreSizeHintMemStorage::lastIndex, "lastIndex">>;
};

auto TestDisableProposalForwarding(ptr<testing::T> t) -> func<>;
auto TestNodeReadIndexToOldLeader(ptr<testing::T> t) -> func<>;
auto TestNodeProposeConfig(ptr<testing::T> t) -> func<>;
auto TestNodeProposeAddDuplicateNode(ptr<testing::T> t) -> func<>;
auto TestBlockProposal(ptr<testing::T> t) -> func<>;
auto TestNodeProposeWaitDropped(ptr<testing::T> t) -> func<>;
auto TestNodeTick(ptr<testing::T> t) -> func<>;
auto TestNodeStop(ptr<testing::T> t) -> func<>;
auto TestNodeStart(ptr<testing::T> t) -> func<>;
auto TestNodeRestart(ptr<testing::T> t) -> func<>;
auto TestNodeRestartFromSnapshot(ptr<testing::T> t) -> func<>;
auto TestNodeAdvance(ptr<testing::T> t) -> func<>;
auto TestSoftStateEqual(ptr<testing::T> t) -> func<>;
auto TestIsHardStateEqual(ptr<testing::T> t) -> func<>;
auto TestNodeProposeAddLearnerNode(ptr<testing::T> t) -> func<>;
auto TestAppendPagination(ptr<testing::T> t) -> func<>;
auto TestCommitPagination(ptr<testing::T> t) -> func<>;
auto TestCommitPaginationWithAsyncStorageWrites(ptr<testing::T> t) -> func<>;
auto TestNodeCommitPaginationAfterRestart(ptr<testing::T> t) -> func<>;

// node_util_test.go
struct nodeTestHarness;

struct nodeTestHarness {
  static constexpr std::string_view _eo_name = "raft.nodeTestHarness";

  ptr<_eo_package::node> node{};
  ptr<testing::T> t{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {}};

  auto operator==(const nodeTestHarness&) const -> bool = default;

  static void Debug(ptr<nodeTestHarness> l, slice<any> v);
  static void Debugf(ptr<nodeTestHarness> l, std::string format, slice<any> v);
  static void Error(ptr<nodeTestHarness> l, slice<any> v);
  static void Errorf(ptr<nodeTestHarness> l, std::string format, slice<any> v);
  static void Info(ptr<nodeTestHarness> l, slice<any> v);
  static void Infof(ptr<nodeTestHarness> l, std::string format, slice<any> v);
  static void Warning(ptr<nodeTestHarness> l, slice<any> v);
  static void Warningf(ptr<nodeTestHarness> l, std::string format, slice<any> v);
  static void Fatal(ptr<nodeTestHarness> l, slice<any> v);
  static void Fatalf(ptr<nodeTestHarness> l, std::string format, slice<any> v);
  static void Panic(ptr<nodeTestHarness> l, slice<any> v);
  static void Panicf(ptr<nodeTestHarness> l, std::string format, slice<any> v);
  static auto Advance(nodeTestHarness _eo_receiver) -> func<>;
  static auto ApplyConfChange(nodeTestHarness _eo_receiver, pb::ConfChangeI cc) -> func<ptr<pb::ConfState>>;
  static auto Campaign(nodeTestHarness _eo_receiver, context::Context ctx) -> func<error>;
  static auto ForgetLeader(nodeTestHarness _eo_receiver, context::Context ctx) -> func<error>;
  static auto Propose(nodeTestHarness _eo_receiver, context::Context ctx, slice<uint8_t> data) -> func<error>;
  static auto ProposeConfChange(nodeTestHarness _eo_receiver, context::Context ctx, pb::ConfChangeI cc) -> func<error>;
  static auto ReadIndex(nodeTestHarness _eo_receiver, context::Context ctx, slice<uint8_t> rctx) -> func<error>;
  static auto Ready(nodeTestHarness _eo_receiver) -> chan<_eo_package::Ready>;
  static auto ReportSnapshot(nodeTestHarness _eo_receiver, uint64_t id, SnapshotStatus status) -> func<>;
  static auto ReportUnreachable(nodeTestHarness _eo_receiver, uint64_t id) -> func<>;
  static auto Status(nodeTestHarness _eo_receiver) -> func<_eo_package::Status>;
  static auto Step(nodeTestHarness _eo_receiver, context::Context ctx, ptr<pb::Message> m) -> func<error>;
  static auto Stop(nodeTestHarness _eo_receiver) -> func<>;
  static void Tick(nodeTestHarness _eo_receiver);
  static auto TransferLeadership(
    nodeTestHarness _eo_receiver, context::Context ctx, uint64_t lead, uint64_t transferee) -> func<>;
  static auto run(nodeTestHarness _eo_receiver) -> func<>;
  static auto step(nodeTestHarness _eo_receiver, context::Context ctx, ptr<pb::Message> m) -> func<error>;
  static auto stepWait(nodeTestHarness _eo_receiver, context::Context ctx, ptr<pb::Message> m) -> func<error>;
  static auto stepWithWaitOption(
    nodeTestHarness _eo_receiver, context::Context ctx, ptr<pb::Message> m, bool wait) -> func<error>;

  using _eo_methods = eo::methods<eo::method<&nodeTestHarness::Debug, "Debug">,
    eo::method<&nodeTestHarness::Debugf, "Debugf">,
    eo::method<&nodeTestHarness::Error, "Error">,
    eo::method<&nodeTestHarness::Errorf, "Errorf">,
    eo::method<&nodeTestHarness::Info, "Info">,
    eo::method<&nodeTestHarness::Infof, "Infof">,
    eo::method<&nodeTestHarness::Warning, "Warning">,
    eo::method<&nodeTestHarness::Warningf, "Warningf">,
    eo::method<&nodeTestHarness::Fatal, "Fatal">,
    eo::method<&nodeTestHarness::Fatalf, "Fatalf">,
    eo::method<&nodeTestHarness::Panic, "Panic">,
    eo::method<&nodeTestHarness::Panicf, "Panicf">,
    eo::method<&nodeTestHarness::Advance, "Advance">,
    eo::method<&nodeTestHarness::ApplyConfChange, "ApplyConfChange">,
    eo::method<&nodeTestHarness::Campaign, "Campaign">,
    eo::method<&nodeTestHarness::ForgetLeader, "ForgetLeader">,
    eo::method<&nodeTestHarness::Propose, "Propose">,
    eo::method<&nodeTestHarness::ProposeConfChange, "ProposeConfChange">,
    eo::method<&nodeTestHarness::ReadIndex, "ReadIndex">,
    eo::method<&nodeTestHarness::Ready, "Ready">,
    eo::method<&nodeTestHarness::ReportSnapshot, "ReportSnapshot">,
    eo::method<&nodeTestHarness::ReportUnreachable, "ReportUnreachable">,
    eo::method<&nodeTestHarness::Status, "Status">,
    eo::method<&nodeTestHarness::Step, "Step">,
    eo::method<&nodeTestHarness::Stop, "Stop">,
    eo::method<&nodeTestHarness::Tick, "Tick">,
    eo::method<&nodeTestHarness::TransferLeadership, "TransferLeadership">,
    eo::method<&nodeTestHarness::run, "run">,
    eo::method<&nodeTestHarness::step, "step">,
    eo::method<&nodeTestHarness::stepWait, "stepWait">,
    eo::method<&nodeTestHarness::stepWithWaitOption, "stepWithWaitOption">>;
};

auto newNodeTestHarness(context::Context ctx,
  ptr<testing::T> t,
  ptr<Config> cfg,
  slice<Peer> peers) -> func<std::tuple<context::Context, fn<void()>, ptr<nodeTestHarness>>>;

// raft_flow_control_test.go
auto TestMsgAppFlowControlFull(ptr<testing::T> t) -> func<>;
auto TestMsgAppFlowControlMoveForward(ptr<testing::T> t) -> func<>;
auto TestMsgAppFlowControlRecvHeartbeat(ptr<testing::T> t) -> func<>;

// raft_paper_test.go
struct messageSlice;

struct messageSlice : eo::defined<messageSlice, slice<ptr<pb::Message>>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "raft.messageSlice";

  static auto Len(messageSlice s) -> int64_t;
  static void Swap(messageSlice s, int64_t i, int64_t j);
  static auto Less(messageSlice s, int64_t i, int64_t j) -> bool;

  using _eo_methods = eo::methods<eo::method<&messageSlice::Len, "Len">,
    eo::method<&messageSlice::Swap, "Swap">,
    eo::method<&messageSlice::Less, "Less">>;
};

auto TestFollowerUpdateTermFromMessage(ptr<testing::T> t) -> func<>;
auto TestCandidateUpdateTermFromMessage(ptr<testing::T> t) -> func<>;
auto TestLeaderUpdateTermFromMessage(ptr<testing::T> t) -> func<>;
auto testUpdateTermFromMessage(ptr<testing::T> t, StateType state) -> func<>;
auto TestRejectStaleTermMessage(ptr<testing::T> t) -> func<>;
auto TestStartAsFollower(ptr<testing::T> t) -> func<>;
auto TestLeaderBcastBeat(ptr<testing::T> t) -> func<>;
auto TestFollowerStartElection(ptr<testing::T> t) -> func<>;
auto TestCandidateStartNewElection(ptr<testing::T> t) -> func<>;
auto testNonleaderStartElection(ptr<testing::T> t, StateType state) -> func<>;
auto TestLeaderElectionInOneRoundRPC(ptr<testing::T> t) -> func<>;
auto TestFollowerVote(ptr<testing::T> t) -> func<>;
auto TestCandidateFallback(ptr<testing::T> t) -> func<>;
auto TestFollowerElectionTimeoutRandomized(ptr<testing::T> t) -> func<>;
auto TestCandidateElectionTimeoutRandomized(ptr<testing::T> t) -> func<>;
auto testNonleaderElectionTimeoutRandomized(ptr<testing::T> t, StateType state) -> func<>;
auto TestFollowersElectionTimeoutNonconflict(ptr<testing::T> t) -> func<>;
auto TestCandidatesElectionTimeoutNonconflict(ptr<testing::T> t) -> func<>;
auto testNonleadersElectionTimeoutNonconflict(ptr<testing::T> t, StateType state) -> func<>;
auto TestLeaderStartReplication(ptr<testing::T> t) -> func<>;
auto TestLeaderCommitEntry(ptr<testing::T> t) -> func<>;
auto TestLeaderAcknowledgeCommit(ptr<testing::T> t) -> func<>;
auto TestLeaderCommitPrecedingEntries(ptr<testing::T> t) -> func<>;
auto TestFollowerCommitEntry(ptr<testing::T> t) -> func<>;
auto TestFollowerCheckMsgApp(ptr<testing::T> t) -> func<>;
auto TestFollowerAppendEntries(ptr<testing::T> t) -> func<>;
auto TestLeaderSyncFollowerLog(ptr<testing::T> t) -> func<>;
auto TestVoteRequest(ptr<testing::T> t) -> func<>;
auto TestVoter(ptr<testing::T> t) -> func<>;
auto TestLeaderOnlyCommitsLogFromCurrentTerm(ptr<testing::T> t) -> func<>;
auto commitNoopEntry(ptr<raft> r, ptr<MemoryStorage> s) -> func<>;
auto acceptAndReply(ptr<pb::Message> m) -> ptr<pb::Message>;

// raft_snap_test.go
inline ptr<pb::Snapshot> testingSnap{};

auto TestSendingSnapshotSetPendingSnapshot(ptr<testing::T> t) -> func<>;
auto TestPendingSnapshotPauseReplication(ptr<testing::T> t) -> func<>;
auto TestSnapshotFailure(ptr<testing::T> t) -> func<>;
auto TestSnapshotSucceed(ptr<testing::T> t) -> func<>;
auto TestSnapshotAbort(ptr<testing::T> t) -> func<>;

// raft_test.go
struct stateMachine;
struct network;
struct connem;
struct blackHole;
struct testMemoryStorageOptions;

struct stateMachine : interface<stateMachine> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "raft.stateMachine";

  auto Step(ptr<pb::Message> m) const -> func<error>;
  auto readMessages() const -> func<slice<ptr<pb::Message>>>;
  auto advanceMessagesAfterAppend() const -> func<>;

  using _eo_methods = eo::methods<eo::method<&stateMachine::Step, "Step">,
    eo::method<&stateMachine::readMessages, "readMessages">,
    eo::method<&stateMachine::advanceMessagesAfterAppend, "advanceMessagesAfterAppend">>;
};

struct connem {
  static constexpr std::string_view _eo_name = "raft.connem";

  uint64_t from{}, to{};

  auto operator==(const connem&) const -> bool = default;
};

struct network {
  static constexpr std::string_view _eo_name = "raft.network";

  ptr<testing::T> t{}; // optional

  map<uint64_t, stateMachine> peers{};
  map<uint64_t, ptr<MemoryStorage>> storage{};
  map<connem, double> dropm{};
  map<pb::MessageType, bool> ignorem{};

  // msgHook is called for each message sent. It may inspect the
  // message and return true to send it or false to drop it.
  fn<bool(ptr<pb::Message>)> msgHook{};

  auto operator==(const network&) const -> bool = default;

  static auto send(ptr<network> nw, slice<ptr<pb::Message>> msgs) -> func<>;
  static void drop(ptr<network> nw, uint64_t from, uint64_t to, double perc);
  static void cut(ptr<network> nw, uint64_t one, uint64_t other);
  static void isolate(ptr<network> nw, uint64_t id);
  static void ignore(ptr<network> nw, pb::MessageType t);
  static void recover(ptr<network> nw);
  static auto filter(ptr<network> nw, slice<ptr<pb::Message>> msgs) -> slice<ptr<pb::Message>>;

  using _eo_methods = eo::methods<eo::method<&network::send, "send">,
    eo::method<&network::drop, "drop">,
    eo::method<&network::cut, "cut">,
    eo::method<&network::isolate, "isolate">,
    eo::method<&network::ignore, "ignore">,
    eo::method<&network::recover, "recover">,
    eo::method<&network::filter, "filter">>;
};

struct blackHole {
  static constexpr std::string_view _eo_name = "raft.blackHole";

  auto operator==(const blackHole&) const -> bool = default;

  static auto Step(blackHole _eo_receiver, ptr<pb::Message> _eo_arg_0) -> func<error>;
  static auto readMessages(blackHole _eo_receiver) -> func<slice<ptr<pb::Message>>>;
  static auto advanceMessagesAfterAppend(blackHole _eo_receiver) -> func<>;

  using _eo_methods = eo::methods<eo::method<&blackHole::Step, "Step">,
    eo::method<&blackHole::readMessages, "readMessages">,
    eo::method<&blackHole::advanceMessagesAfterAppend, "advanceMessagesAfterAppend">>;
};

struct testMemoryStorageOptions : eo::defined<testMemoryStorageOptions, fn<void(ptr<MemoryStorage>)>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "raft.testMemoryStorageOptions";
};

inline ptr<blackHole> nopStepper{};

void requireEqualEntries(
  testing::TB t, slice<ptr<pb::Entry>> expected, slice<ptr<pb::Entry>> actual, slice<any> msgAndArgs);
void assertEqualMessages(
  testing::TB t, slice<ptr<pb::Message>> expected, slice<ptr<pb::Message>> actual, slice<any> msgAndArgs);
void requireEqualReady(testing::TB t, Ready expected, Ready actual);
auto nextEnts(ptr<raft> r, ptr<MemoryStorage> s) -> func<slice<ptr<pb::Entry>>>;
auto mustAppendEntry(ptr<raft> r, slice<ptr<pb::Entry>> ents) -> func<>;
auto entsWithConfig(fn<void(ptr<Config>)> configFunc, slice<uint64_t> terms) -> func<ptr<raft>>;
auto votedWithConfig(fn<void(ptr<Config>)> configFunc, uint64_t vote, uint64_t term) -> func<ptr<raft>>;
auto expectOneMessage(ptr<testing::T> t, ptr<raft> r) -> func<ptr<pb::Message>>;
auto newNetwork(slice<stateMachine> peers) -> func<ptr<network>>;
auto newNetworkWithConfig(fn<void(ptr<Config>)> configFunc, slice<stateMachine> peers) -> func<ptr<network>>;
void preVoteConfig(ptr<Config> c);
auto idsBySize(int64_t size) -> slice<uint64_t>;
void setRandomizedElectionTimeout(ptr<raft> r, int64_t v);
void SetRandomizedElectionTimeout(ptr<RawNode> r, int64_t v);
auto newTestConfig(uint64_t id, int64_t election, int64_t heartbeat, Storage storage) -> ptr<Config>;
auto withPeers(slice<uint64_t> peers) -> testMemoryStorageOptions;
auto withLearners(slice<uint64_t> learners) -> testMemoryStorageOptions;
auto newTestMemoryStorage(slice<testMemoryStorageOptions> opts) -> ptr<MemoryStorage>;
auto newTestRaft(uint64_t id, int64_t election, int64_t heartbeat, Storage storage) -> func<ptr<raft>>;
auto newTestLearnerRaft(uint64_t id, int64_t election, int64_t heartbeat, Storage storage) -> func<ptr<raft>>;
auto newTestRawNode(uint64_t id, int64_t election, int64_t heartbeat, Storage storage) -> func<ptr<RawNode>>;

inline auto stateMachine::Step(ptr<pb::Message> m) const -> func<error> {
  return _eo_call<&stateMachine::Step>(m);
}

inline auto stateMachine::readMessages() const -> func<slice<ptr<pb::Message>>> {
  return _eo_call<&stateMachine::readMessages>();
}

inline auto stateMachine::advanceMessagesAfterAppend() const -> func<> {
  return _eo_call<&stateMachine::advanceMessagesAfterAppend>();
}

auto TestProgressLeader(ptr<testing::T> t) -> func<>;
auto TestProgressResumeByHeartbeatResp(ptr<testing::T> t) -> func<>;
auto TestProgressPaused(ptr<testing::T> t) -> func<>;
auto TestProgressFlowControl(ptr<testing::T> t) -> func<>;
auto TestUncommittedEntryLimit(ptr<testing::T> t) -> func<>;
auto TestLeaderElection(ptr<testing::T> t) -> func<>;
auto TestLeaderElectionPreVote(ptr<testing::T> t) -> func<>;
auto testLeaderElection(ptr<testing::T> t, bool preVote) -> func<>;
auto TestLearnerElectionTimeout(ptr<testing::T> t) -> func<>;
auto TestLearnerPromotion(ptr<testing::T> t) -> func<>;
auto TestLearnerCanVote(ptr<testing::T> t) -> func<>;
auto TestLeaderCycle(ptr<testing::T> t) -> func<>;
auto TestLeaderCyclePreVote(ptr<testing::T> t) -> func<>;
auto testLeaderCycle(ptr<testing::T> t, bool preVote) -> func<>;
auto TestLeaderElectionOverwriteNewerLogs(ptr<testing::T> t) -> func<>;
auto TestLeaderElectionOverwriteNewerLogsPreVote(ptr<testing::T> t) -> func<>;
auto testLeaderElectionOverwriteNewerLogs(ptr<testing::T> t, bool preVote) -> func<>;
auto TestVoteFromAnyState(ptr<testing::T> t) -> func<>;
auto TestPreVoteFromAnyState(ptr<testing::T> t) -> func<>;
auto testVoteFromAnyState(ptr<testing::T> t, pb::MessageType vt) -> func<>;
auto TestLogReplication(ptr<testing::T> t) -> func<>;
auto TestLearnerLogReplication(ptr<testing::T> t) -> func<>;
auto TestSingleNodeCommit(ptr<testing::T> t) -> func<>;
auto TestCannotCommitWithoutNewTermEntry(ptr<testing::T> t) -> func<>;
auto TestCommitWithoutNewTermEntry(ptr<testing::T> t) -> func<>;
auto TestDuelingCandidates(ptr<testing::T> t) -> func<>;
auto TestDuelingPreCandidates(ptr<testing::T> t) -> func<>;
auto TestCandidateConcede(ptr<testing::T> t) -> func<>;
auto TestSingleNodeCandidate(ptr<testing::T> t) -> func<>;
auto TestSingleNodePreCandidate(ptr<testing::T> t) -> func<>;
auto TestOldMessages(ptr<testing::T> t) -> func<>;
auto TestProposal(ptr<testing::T> t) -> func<>;
auto TestProposalByProxy(ptr<testing::T> t) -> func<>;
auto TestCommit(ptr<testing::T> t) -> func<>;
auto TestPastElectionTimeout(ptr<testing::T> t) -> func<>;
auto TestStepIgnoreOldTermMsg(ptr<testing::T> t) -> func<>;
auto TestHandleMsgApp(ptr<testing::T> t) -> func<>;
auto TestHandleHeartbeat(ptr<testing::T> t) -> func<>;
auto TestHandleHeartbeatResp(ptr<testing::T> t) -> func<>;
auto TestRaftFreesReadOnlyMem(ptr<testing::T> t) -> func<>;
auto TestMsgAppRespWaitReset(ptr<testing::T> t) -> func<>;
auto TestRecvMsgVote(ptr<testing::T> t) -> func<>;
auto TestRecvMsgPreVote(ptr<testing::T> t) -> func<>;
auto testRecvMsgVote(ptr<testing::T> t, pb::MessageType msgType) -> func<>;

auto TestStateTransition(ptr<testing::T> t) -> func<>;
auto TestAllServerStepdown(ptr<testing::T> t) -> func<>;
auto TestCandidateResetTermMsgHeartbeat(ptr<testing::T> t) -> func<>;
auto TestCandidateResetTermMsgApp(ptr<testing::T> t) -> func<>;
auto testCandidateResetTerm(ptr<testing::T> t, pb::MessageType mt) -> func<>;
auto TestCandidateSelfVoteAfterLostElection(ptr<testing::T> t) -> func<>;
auto TestCandidateSelfVoteAfterLostElectionPreVote(ptr<testing::T> t) -> func<>;
auto testCandidateSelfVoteAfterLostElection(ptr<testing::T> t, bool preVote) -> func<>;
auto TestCandidateDeliversPreCandidateSelfVoteAfterBecomingCandidate(ptr<testing::T> t) -> func<>;
auto TestLeaderMsgAppSelfAckAfterTermChange(ptr<testing::T> t) -> func<>;
auto TestLeaderStepdownWhenQuorumActive(ptr<testing::T> t) -> func<>;
auto TestLeaderStepdownWhenQuorumLost(ptr<testing::T> t) -> func<>;
auto TestLeaderSupersedingWithCheckQuorum(ptr<testing::T> t) -> func<>;
auto TestLeaderElectionWithCheckQuorum(ptr<testing::T> t) -> func<>;
auto TestFreeStuckCandidateWithCheckQuorum(ptr<testing::T> t) -> func<>;
auto TestNonPromotableVoterWithCheckQuorum(ptr<testing::T> t) -> func<>;
auto TestDisruptiveFollower(ptr<testing::T> t) -> func<>;
auto TestDisruptiveFollowerPreVote(ptr<testing::T> t) -> func<>;
auto TestReadOnlyOptionSafe(ptr<testing::T> t) -> func<>;
auto TestReadOnlyWithLearner(ptr<testing::T> t) -> func<>;
auto TestReadOnlyOptionLease(ptr<testing::T> t) -> func<>;
auto TestReadOnlyForNewLeader(ptr<testing::T> t) -> func<>;
auto TestReadOnlyDuplicateRequest(ptr<testing::T> t) -> func<>;
auto TestLeaderAppResp(ptr<testing::T> t) -> func<>;
auto TestBcastBeat(ptr<testing::T> t) -> func<>;
auto TestRecvMsgBeat(ptr<testing::T> t) -> func<>;
auto TestLeaderIncreaseNext(ptr<testing::T> t) -> func<>;
auto TestSendAppendForProgressProbe(ptr<testing::T> t) -> func<>;
auto TestSendAppendForProgressReplicate(ptr<testing::T> t) -> func<>;
auto TestSendAppendForProgressSnapshot(ptr<testing::T> t) -> func<>;
auto TestRecvMsgUnreachable(ptr<testing::T> t) -> func<>;
auto TestRestore(ptr<testing::T> t) -> func<>;
auto TestRestoreWithLearner(ptr<testing::T> t) -> func<>;
auto TestRestoreWithVotersOutgoing(ptr<testing::T> t) -> func<>;
auto TestRestoreVoterToLearner(ptr<testing::T> t) -> func<>;
auto TestRestoreLearnerPromotion(ptr<testing::T> t) -> func<>;
auto TestLearnerReceiveSnapshot(ptr<testing::T> t) -> func<>;
auto TestRestoreIgnoreSnapshot(ptr<testing::T> t) -> func<>;

auto TestProvideSnap(ptr<testing::T> t) -> func<>;
auto TestIgnoreProvidingSnap(ptr<testing::T> t) -> func<>;
auto TestRestoreFromSnapMsg(ptr<testing::T> t) -> func<>;
auto TestSlowNodeRestore(ptr<testing::T> t) -> func<>;
auto TestStepConfig(ptr<testing::T> t) -> func<>;
auto TestStepIgnoreConfig(ptr<testing::T> t) -> func<>;
auto TestNewLeaderPendingConfig(ptr<testing::T> t) -> func<>;
auto TestAddNode(ptr<testing::T> t) -> func<>;
auto TestAddLearner(ptr<testing::T> t) -> func<>;
auto TestAddNodeCheckQuorum(ptr<testing::T> t) -> func<>;
auto TestRemoveNode(ptr<testing::T> t) -> func<>;
auto TestRemoveLearner(ptr<testing::T> t) -> func<>;
auto TestPromotable(ptr<testing::T> t) -> func<>;
auto TestRaftNodes(ptr<testing::T> t) -> func<>;
auto TestCampaignWhileLeader(ptr<testing::T> t) -> func<>;
auto TestPreCampaignWhileLeader(ptr<testing::T> t) -> func<>;
auto testCampaignWhileLeader(ptr<testing::T> t, bool preVote) -> func<>;
auto TestCommitAfterRemoveNode(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferToUpToDateNode(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferToUpToDateNodeFromFollower(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferWithCheckQuorum(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferToSlowFollower(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferAfterSnapshot(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferToSelf(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferToNonExistingNode(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferTimeout(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferIgnoreProposal(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferReceiveHigherTermVote(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferRemoveNode(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferDemoteNode(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferBack(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferSecondTransferToAnotherNode(ptr<testing::T> t) -> func<>;
auto TestLeaderTransferSecondTransferToSameNode(ptr<testing::T> t) -> func<>;
void checkLeaderTransferState(ptr<testing::T> t, ptr<raft> r, StateType state, uint64_t lead);
auto TestTransferNonMember(ptr<testing::T> t) -> func<>;
auto TestNodeWithSmallerTermCanCompleteElection(ptr<testing::T> t) -> func<>;
auto TestPreVoteWithSplitVote(ptr<testing::T> t) -> func<>;
auto TestPreVoteWithCheckQuorum(ptr<testing::T> t) -> func<>;
auto TestLearnerCampaign(ptr<testing::T> t) -> func<>;
auto newPreVoteMigrationCluster(ptr<testing::T> t) -> func<ptr<network>>;
auto TestPreVoteMigrationCanCompleteElection(ptr<testing::T> t) -> func<>;
auto TestPreVoteMigrationWithFreeStuckPreCandidate(ptr<testing::T> t) -> func<>;
auto testConfChangeCheckBeforeCampaign(ptr<testing::T> t, bool v2) -> func<>;
auto TestConfChangeCheckBeforeCampaign(ptr<testing::T> t) -> func<>;
auto TestConfChangeV2CheckBeforeCampaign(ptr<testing::T> t) -> func<>;
auto TestFastLogRejection(ptr<testing::T> t) -> func<>;
auto TestLogReplicationWithReorderedMessage(ptr<testing::T> t) -> func<>;

// rawnode_test.go
struct rawNodeAdapter;

// rawNodeAdapter is essentially a lint that makes sure that RawNode implements
// "most of" Node. The exceptions (some of which are easy to fix) are listed
// below.
struct rawNodeAdapter {
  static constexpr std::string_view _eo_name = "raft.rawNodeAdapter";

  ptr<_eo_package::RawNode> RawNode{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}};

  auto operator==(const rawNodeAdapter&) const -> bool = default;

  // TransferLeadership is to test when node specifies lead, which is pointless, can just be filled in.
  static auto TransferLeadership(
    ptr<rawNodeAdapter> a, context::Context _eo_arg_0, uint64_t _eo_arg_1, uint64_t transferee) -> func<>;
  // ForgetLeader takes a context, RawNode doesn't need it.
  static auto ForgetLeader(ptr<rawNodeAdapter> a, context::Context _eo_arg_0) -> func<error>;
  // Stop when node has a goroutine, RawNode doesn't need this.
  static auto Stop(ptr<rawNodeAdapter> a) -> func<>;
  // Status retirns RawNode's status as *Status.
  static auto Status(ptr<rawNodeAdapter> a) -> func<_eo_package::Status>;
  // Advance is when RawNode takes a Ready. It doesn't really have to do that I think? It can hold on
  // to it internally. But maybe that approach is frail.
  static auto Advance(ptr<rawNodeAdapter> a) -> func<>;
  // Ready when RawNode returns a Ready, not a chan of one.
  static auto Ready(ptr<rawNodeAdapter> a) -> chan<_eo_package::Ready>;
  static auto Campaign(ptr<rawNodeAdapter> a, context::Context _eo_arg_0) -> func<error>;
  static auto ReadIndex(ptr<rawNodeAdapter> a, context::Context _eo_arg_0, slice<uint8_t> rctx) -> func<error>;
  static auto Step(ptr<rawNodeAdapter> a, context::Context _eo_arg_0, ptr<pb::Message> m) -> func<error>;
  static auto Propose(ptr<rawNodeAdapter> a, context::Context _eo_arg_0, slice<uint8_t> data) -> func<error>;
  static auto ProposeConfChange(ptr<rawNodeAdapter> a, context::Context _eo_arg_0, pb::ConfChangeI cc) -> func<error>;
  static auto ApplyConfChange(rawNodeAdapter _eo_receiver, pb::ConfChangeI cc) -> func<ptr<pb::ConfState>>;
  static auto BasicStatus(rawNodeAdapter _eo_receiver) -> _eo_package::BasicStatus;
  static auto Bootstrap(rawNodeAdapter _eo_receiver, slice<Peer> peers) -> func<error>;
  static auto HasReady(rawNodeAdapter _eo_receiver) -> bool;
  static auto ReportSnapshot(rawNodeAdapter _eo_receiver, uint64_t id, SnapshotStatus status) -> func<>;
  static auto ReportUnreachable(rawNodeAdapter _eo_receiver, uint64_t id) -> func<>;
  static auto Tick(rawNodeAdapter _eo_receiver) -> func<>;
  static void TickQuiesced(rawNodeAdapter _eo_receiver);
  static auto TransferLeader(rawNodeAdapter _eo_receiver, uint64_t transferee) -> func<>;
  static auto WithProgress(rawNodeAdapter _eo_receiver,
    fn<void(uint64_t, ProgressType, tracker::Progress)> visitor) -> func<>;
  static auto acceptReady(rawNodeAdapter _eo_receiver, _eo_package::Ready rd) -> func<>;
  static auto applyUnstableEntries(rawNodeAdapter _eo_receiver) -> bool;
  static auto readyWithoutAccept(rawNodeAdapter _eo_receiver) -> func<_eo_package::Ready>;

  using _eo_methods = eo::methods<eo::method<&rawNodeAdapter::TransferLeadership, "TransferLeadership">,
    eo::method<&rawNodeAdapter::ForgetLeader, "ForgetLeader">,
    eo::method<&rawNodeAdapter::Stop, "Stop">,
    eo::method<&rawNodeAdapter::Status, "Status">,
    eo::method<&rawNodeAdapter::Advance, "Advance">,
    eo::method<&rawNodeAdapter::Ready, "Ready">,
    eo::method<&rawNodeAdapter::Campaign, "Campaign">,
    eo::method<&rawNodeAdapter::ReadIndex, "ReadIndex">,
    eo::method<&rawNodeAdapter::Step, "Step">,
    eo::method<&rawNodeAdapter::Propose, "Propose">,
    eo::method<&rawNodeAdapter::ProposeConfChange, "ProposeConfChange">,
    eo::method<&rawNodeAdapter::ApplyConfChange, "ApplyConfChange">,
    eo::method<&rawNodeAdapter::BasicStatus, "BasicStatus">,
    eo::method<&rawNodeAdapter::Bootstrap, "Bootstrap">,
    eo::method<&rawNodeAdapter::HasReady, "HasReady">,
    eo::method<&rawNodeAdapter::ReportSnapshot, "ReportSnapshot">,
    eo::method<&rawNodeAdapter::ReportUnreachable, "ReportUnreachable">,
    eo::method<&rawNodeAdapter::Tick, "Tick">,
    eo::method<&rawNodeAdapter::TickQuiesced, "TickQuiesced">,
    eo::method<&rawNodeAdapter::TransferLeader, "TransferLeader">,
    eo::method<&rawNodeAdapter::WithProgress, "WithProgress">,
    eo::method<&rawNodeAdapter::acceptReady, "acceptReady">,
    eo::method<&rawNodeAdapter::applyUnstableEntries, "applyUnstableEntries">,
    eo::method<&rawNodeAdapter::readyWithoutAccept, "readyWithoutAccept">>;
};

auto TestRawNodeStep(ptr<testing::T> t) -> func<>;
auto TestRawNodeProposeAndConfChange(ptr<testing::T> t) -> func<>;
auto TestRawNodeJointAutoLeave(ptr<testing::T> t) -> func<>;
auto TestRawNodeProposeAddDuplicateNode(ptr<testing::T> t) -> func<>;
auto TestRawNodeReadIndex(ptr<testing::T> t) -> func<>;
auto TestRawNodeStart(ptr<testing::T> t) -> func<>;
auto TestRawNodeRestart(ptr<testing::T> t) -> func<>;
auto TestRawNodeRestartFromSnapshot(ptr<testing::T> t) -> func<>;
auto TestRawNodeStatus(ptr<testing::T> t) -> func<>;
auto TestRawNodeCommitPaginationAfterRestart(ptr<testing::T> t) -> func<>;
auto TestRawNodeBoundedLogGrowthWithPartition(ptr<testing::T> t) -> func<>;
auto BenchmarkStatus(ptr<testing::B> b) -> func<>;
auto TestRawNodeConsumeReady(ptr<testing::T> t) -> func<>;
auto BenchmarkRawNode(ptr<testing::B> b) -> func<>;
auto benchmarkRawNodeImpl(ptr<testing::B> b, slice<uint64_t> peers) -> func<>;

// storage_test.go
auto TestStorageTerm(ptr<testing::T> t) -> func<>;
auto TestStorageEntries(ptr<testing::T> t) -> func<>;
auto TestStorageLastIndex(ptr<testing::T> t) -> func<>;
auto TestStorageFirstIndex(ptr<testing::T> t) -> func<>;
auto TestStorageCompact(ptr<testing::T> t) -> func<>;
auto TestStorageCreateSnapshot(ptr<testing::T> t) -> func<>;
auto TestStorageAppend(ptr<testing::T> t) -> func<>;
auto TestStorageApplySnapshot(ptr<testing::T> t) -> func<>;

// types_test.go
auto TestEntryID(ptr<testing::T> t) -> func<>;
auto TestLogSlice(ptr<testing::T> t) -> func<>;

// util_test.go
inline EntryFormatter testFormatter{};
auto TestDescribeEntry(ptr<testing::T> t) -> func<>;
auto TestLimitSize(ptr<testing::T> t) -> func<>;
auto TestIsLocalMsg(ptr<testing::T> t) -> func<>;
auto TestIsResponseMsg(ptr<testing::T> t) -> func<>;
auto TestPayloadSizeOfEmptyEntry(ptr<testing::T> t) -> func<>;

// eo_init_test initializes the package-level variables of the test files.
inline func<> eo_init_test() {
  testingSnap = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
      .ConfState = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2})}),
      .Index = New<uint64_t>(uint64_t{11}), // magic number
      .Term = New<uint64_t>(uint64_t{11}), // magic number
    }),
  });
  nopStepper = New<blackHole>(blackHole{});
  testFormatter = [=](slice<uint8_t> data) mutable -> std::string {
    return strings::ToUpper(eo::string_from_bytes(data));
  };
  co_return;
}

} // namespace go_etcd_io_raft_v3
