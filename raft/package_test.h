#pragma once

// The declarations of the test files of package raft, the _test.go files of upstream/raft that are
// in package raft. Go compiles them into the package for go test, so they see its unexported names.
// The test build's package initialization runs the InitOrder entries of the test files after those of
// the package, which they come after in Go, in eo_init_test.

#include "go.etcd.io/raft/v3/package.h"

#include <eo/math/rand.h>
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
auto TestSingleNodeCandidate(ptr<testing::T> t) -> func<>;
auto TestSingleNodePreCandidate(ptr<testing::T> t) -> func<>;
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
