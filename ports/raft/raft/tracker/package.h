#pragma once

#include <eo/fmt.h>
#include <eo/slices.h>
#include <eo/strings.h>
#include <eo/struct.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

#include "go.etcd.io/raft/v3/quorum/package.h"
#include "go.etcd.io/raft/v3/raftpb/package.h"

using namespace eo;

namespace go_etcd_io_raft_v3_tracker {

namespace _eo_package = ::go_etcd_io_raft_v3_tracker;
namespace quorum = ::go_etcd_io_raft_v3_quorum;
namespace pb = ::go_etcd_io_raft_v3_raftpb;

struct inflight;
struct Inflights;
struct Progress;
struct ProgressMap;
struct StateType;
struct Config;
struct ProgressTracker;
struct matchAckIndexer;

// inflight describes an in-flight MsgApp message.
struct inflight {
  static constexpr std::string_view _eo_name = "tracker.inflight";

  uint64_t index{}; // the index of the last entry inside the message
  uint64_t bytes{}; // the total byte size of the entries in the message

  auto operator==(const inflight&) const -> bool = default;
};

// Inflights limits the number of MsgApp (represented by the largest index
// contained within) sent to followers but not yet acknowledged by them. Callers
// use Full() to check whether more messages can be sent, call Add() whenever
// they are sending a new append, and release "quota" via FreeLE() whenever an
// ack is received.
struct Inflights {
  static constexpr std::string_view _eo_name = "tracker.Inflights";

  // the starting index in the buffer
  int64_t start{};

  int64_t count{}; // number of inflight messages in the buffer
  uint64_t bytes{}; // number of inflight bytes

  int64_t size{}; // the max number of inflight messages
  uint64_t maxBytes{}; // the max total byte size of inflight messages

  // buffer is a ring buffer containing info about all in-flight messages.
  slice<inflight> buffer{};

  auto operator==(const Inflights&) const -> bool = default;

  // Clone returns an *Inflights that is identical to but shares no memory with
  // the receiver.
  static auto Clone(ptr<Inflights> in) -> ptr<Inflights>;
  // Add notifies the Inflights that a new message with the given index and byte
  // size is being dispatched. Full() must be called prior to Add() to verify that
  // there is room for one more message, and consecutive calls to Add() must
  // provide a monotonic sequence of indexes.
  static void Add(ptr<Inflights> in, uint64_t index, uint64_t bytes);
  // grow the inflight buffer by doubling up to inflights.size. We grow on demand
  // instead of preallocating to inflights.size to handle systems which have
  // thousands of Raft groups per process.
  static void grow(ptr<Inflights> in);
  // FreeLE frees the inflights smaller or equal to the given `to` flight.
  static void FreeLE(ptr<Inflights> in, uint64_t to);
  // Full returns true if no more messages can be sent at the moment.
  static auto Full(ptr<Inflights> in) -> bool;
  // Count returns the number of inflight messages.
  static auto Count(ptr<Inflights> in) -> int64_t;
  // reset frees all inflights.
  static void reset(ptr<Inflights> in);

  using _eo_methods = eo::methods<eo::method<&Inflights::Clone, "Clone">,
    eo::method<&Inflights::Add, "Add">,
    eo::method<&Inflights::grow, "grow">,
    eo::method<&Inflights::FreeLE, "FreeLE">,
    eo::method<&Inflights::Full, "Full">,
    eo::method<&Inflights::Count, "Count">,
    eo::method<&Inflights::reset, "reset">>;
};

// StateType is the state of a tracked follower.
struct StateType : eo::defined<StateType, uint64_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "tracker.StateType";

  static auto String(StateType st) -> std::string;

  using _eo_methods = eo::methods<eo::method<&StateType::String, "String">>;
};

// Progress represents a follower’s progress in the view of the leader. Leader
// maintains progresses of all followers, and sends entries to the follower
// based on its progress.
//
// NB(tbg): Progress is basically a state machine whose transitions are mostly
// strewn around `*raft.raft`. Additionally, some fields are only used when in a
// certain State. All of this isn't ideal.
struct Progress {
  static constexpr std::string_view _eo_name = "tracker.Progress";

  // Match is the index up to which the follower's log is known to match the
  // leader's.
  uint64_t Match{};
  // Next is the log index of the next entry to send to this follower. All
  // entries with indices in (Match, Next) interval are already in flight.
  //
  // Invariant: 0 <= Match < Next.
  // NB: it follows that Next >= 1.
  //
  // In StateSnapshot, Next == PendingSnapshot + 1.
  uint64_t Next{};

  // sentCommit is the highest commit index in flight to the follower.
  //
  // Generally, it is monotonic, but con regress in some cases, e.g. when
  // converting to `StateProbe` or when receiving a rejection from a follower.
  //
  // In StateSnapshot, sentCommit == PendingSnapshot == Next-1.
  uint64_t sentCommit{};

  // State defines how the leader should interact with the follower.
  //
  // When in StateProbe, leader sends at most one replication message
  // per heartbeat interval. It also probes actual progress of the follower.
  //
  // When in StateReplicate, leader optimistically increases next
  // to the latest entry sent after sending replication message. This is
  // an optimized state for fast replicating log entries to the follower.
  //
  // When in StateSnapshot, leader should have sent out snapshot
  // before and stops sending any replication message.
  StateType State{};

  // PendingSnapshot is used in StateSnapshot and tracks the last index of the
  // leader at the time at which it realized a snapshot was necessary. This
  // matches the index in the MsgSnap message emitted from raft.
  //
  // While there is a pending snapshot, replication to the follower is paused.
  // The follower will transition back to StateReplicate if the leader
  // receives an MsgAppResp from it that reconnects the follower to the
  // leader's log (such an MsgAppResp is emitted when the follower applies a
  // snapshot). It may be surprising that PendingSnapshot is not taken into
  // account here, but consider that complex systems may delegate the sending
  // of snapshots to alternative datasources (i.e. not the leader). In such
  // setups, it is difficult to manufacture a snapshot at a particular index
  // requested by raft and the actual index may be ahead or behind. This
  // should be okay, as long as the snapshot allows replication to resume.
  //
  // The follower will transition to StateProbe if ReportSnapshot is called on
  // the leader; if SnapshotFinish is passed then PendingSnapshot becomes the
  // basis for the next attempt to append. In practice, the first mechanism is
  // the one that is relevant in most cases. However, if this MsgAppResp is
  // lost (fallible network) then the second mechanism ensures that in this
  // case the follower does not erroneously remain in StateSnapshot.
  uint64_t PendingSnapshot{};

  // RecentActive is true if the progress is recently active. Receiving any messages
  // from the corresponding follower indicates the progress is active.
  // RecentActive can be reset to false after an election timeout.
  // This is always true on the leader.
  bool RecentActive{};

  // MsgAppFlowPaused is used when the MsgApp flow to a node is throttled. This
  // happens in StateProbe, or StateReplicate with saturated Inflights. In both
  // cases, we need to continue sending MsgApp once in a while to guarantee
  // progress, but we only do so when MsgAppFlowPaused is false (it is reset on
  // receiving a heartbeat response), to not overflow the receiver. See
  // IsPaused().
  bool MsgAppFlowPaused{};

  // Inflights is a sliding window for the inflight messages.
  // Each inflight message contains one or more log entries.
  // The max number of entries per message is defined in raft config as MaxSizePerMsg.
  // Thus inflight effectively limits both the number of inflight messages
  // and the bandwidth each Progress can use.
  // When inflights is Full, no more message should be sent.
  // When a leader sends out a message, the index of the last
  // entry should be added to inflights. The index MUST be added
  // into inflights in order.
  // When a leader receives a reply, the previous inflights should
  // be freed by calling inflights.FreeLE with the index of the last
  // received entry.
  ptr<_eo_package::Inflights> Inflights{};

  // IsLearner is true if this progress is tracked for a learner.
  bool IsLearner{};

  auto operator==(const Progress&) const -> bool = default;

  // ResetState moves the Progress into the specified State, resetting MsgAppFlowPaused,
  // PendingSnapshot, and Inflights.
  static void ResetState(ptr<Progress> pr, StateType state);
  // BecomeProbe transitions into StateProbe. Next is reset to Match+1 or,
  // optionally and if larger, the index of the pending snapshot.
  static void BecomeProbe(ptr<Progress> pr);
  // BecomeReplicate transitions into StateReplicate, resetting Next to Match+1.
  static void BecomeReplicate(ptr<Progress> pr);
  // BecomeSnapshot moves the Progress to StateSnapshot with the specified pending
  // snapshot index.
  static void BecomeSnapshot(ptr<Progress> pr, uint64_t snapshoti);
  // SentEntries updates the progress on the given number of consecutive entries
  // being sent in a MsgApp, with the given total bytes size, appended at log
  // indices >= pr.Next.
  //
  // Must be used with StateProbe or StateReplicate.
  static void SentEntries(ptr<Progress> pr, int64_t entries, uint64_t bytes);
  // CanBumpCommit returns true if sending the given commit index can potentially
  // advance the follower's commit index.
  static auto CanBumpCommit(ptr<Progress> pr, uint64_t index) -> bool;
  // SentCommit updates the sentCommit.
  static void SentCommit(ptr<Progress> pr, uint64_t commit);
  // MaybeUpdate is called when an MsgAppResp arrives from the follower, with the
  // index acked by it. The method returns false if the given n index comes from
  // an outdated message. Otherwise it updates the progress and returns true.
  static auto MaybeUpdate(ptr<Progress> pr, uint64_t n) -> bool;
  // MaybeDecrTo adjusts the Progress to the receipt of a MsgApp rejection. The
  // arguments are the index of the append message rejected by the follower, and
  // the hint that we want to decrease to.
  //
  // Rejections can happen spuriously as messages are sent out of order or
  // duplicated. In such cases, the rejection pertains to an index that the
  // Progress already knows were previously acknowledged, and false is returned
  // without changing the Progress.
  //
  // If the rejection is genuine, Next is lowered sensibly, and the Progress is
  // cleared for sending log entries.
  static auto MaybeDecrTo(ptr<Progress> pr, uint64_t rejected, uint64_t matchHint) -> bool;
  // IsPaused returns whether sending log entries to this node has been throttled.
  // This is done when a node has rejected recent MsgApps, is currently waiting
  // for a snapshot, or has reached the MaxInflightMsgs limit. In normal
  // operation, this is false. A throttled node will be contacted less frequently
  // until it has reached a state in which it's able to accept a steady stream of
  // log entries again.
  static auto IsPaused(ptr<Progress> pr) -> bool;
  static auto String(ptr<Progress> pr) -> std::string;

  using _eo_methods = eo::methods<eo::method<&Progress::ResetState, "ResetState">,
    eo::method<&Progress::BecomeProbe, "BecomeProbe">,
    eo::method<&Progress::BecomeReplicate, "BecomeReplicate">,
    eo::method<&Progress::BecomeSnapshot, "BecomeSnapshot">,
    eo::method<&Progress::SentEntries, "SentEntries">,
    eo::method<&Progress::CanBumpCommit, "CanBumpCommit">,
    eo::method<&Progress::SentCommit, "SentCommit">,
    eo::method<&Progress::MaybeUpdate, "MaybeUpdate">,
    eo::method<&Progress::MaybeDecrTo, "MaybeDecrTo">,
    eo::method<&Progress::IsPaused, "IsPaused">,
    eo::method<&Progress::String, "String">>;
};

// ProgressMap is a map of *Progress.
struct ProgressMap : eo::defined<ProgressMap, map<uint64_t, ptr<Progress>>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "tracker.ProgressMap";

  // String prints the ProgressMap in sorted key order, one Progress per line.
  static auto String(ProgressMap m) -> std::string;

  using _eo_methods = eo::methods<eo::method<&ProgressMap::String, "String">>;
};

// Config reflects the configuration tracked in a ProgressTracker.
struct Config {
  static constexpr std::string_view _eo_name = "tracker.Config";

  quorum::JointConfig Voters{};
  // AutoLeave is true if the configuration is joint and a transition to the
  // incoming configuration should be carried out automatically by Raft when
  // this is possible. If false, the configuration will be joint until the
  // application initiates the transition manually.
  bool AutoLeave{};
  // Learners is a set of IDs corresponding to the learners active in the
  // current configuration.
  //
  // Invariant: Learners and Voters does not intersect, i.e. if a peer is in
  // either half of the joint config, it can't be a learner; if it is a
  // learner it can't be in either half of the joint config. This invariant
  // simplifies the implementation since it allows peers to have clarity about
  // its current role without taking into account joint consensus.
  map<uint64_t, eo::empty_struct> Learners{};
  // When we turn a voter into a learner during a joint consensus transition,
  // we cannot add the learner directly when entering the joint state. This is
  // because this would violate the invariant that the intersection of
  // voters and learners is empty. For example, assume a Voter is removed and
  // immediately re-added as a learner (or in other words, it is demoted):
  //
  // Initially, the configuration will be
  //
  //   voters:   {1 2 3}
  //   learners: {}
  //
  // and we want to demote 3. Entering the joint configuration, we naively get
  //
  //   voters:   {1 2} & {1 2 3}
  //   learners: {3}
  //
  // but this violates the invariant (3 is both voter and learner). Instead,
  // we get
  //
  //   voters:   {1 2} & {1 2 3}
  //   learners: {}
  //   next_learners: {3}
  //
  // Where 3 is now still purely a voter, but we are remembering the intention
  // to make it a learner upon transitioning into the final configuration:
  //
  //   voters:   {1 2}
  //   learners: {3}
  //   next_learners: {}
  //
  // Note that next_learners is not used while adding a learner that is not
  // also a voter in the joint config. In this case, the learner is added
  // right away when entering the joint configuration, so that it is caught up
  // as soon as possible.
  map<uint64_t, eo::empty_struct> LearnersNext{};

  auto operator==(const Config&) const -> bool = delete;

  static auto String(Config c) -> std::string;
  // Clone returns a copy of the Config that shares no memory with the original.
  static auto Clone(ptr<Config> c) -> Config;

  using _eo_methods = eo::methods<eo::method<&Config::String, "String">, eo::method<&Config::Clone, "Clone">>;
};

// ProgressTracker tracks the currently active configuration and the information
// known about the nodes and learners in it. In particular, it tracks the match
// index for each peer which in turn allows reasoning about the committed index.
struct ProgressTracker {
  static constexpr std::string_view _eo_name = "tracker.ProgressTracker";

  _eo_package::Config Config{};

  ProgressMap Progress{};

  map<uint64_t, bool> Votes{};

  int64_t MaxInflight{};
  uint64_t MaxInflightBytes{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {}, {}, {}, {}};

  auto operator==(const ProgressTracker&) const -> bool = default;

  // ConfState returns a ConfState representing the active configuration.
  static auto ConfState(ptr<ProgressTracker> p) -> ptr<pb::ConfState>;
  // IsSingleton returns true if (and only if) there is only one voting member
  // (i.e. the leader) in the current configuration.
  static auto IsSingleton(ptr<ProgressTracker> p) -> bool;
  // Committed returns the largest log index known to be committed based on what
  // the voting members of the group have acknowledged.
  static auto Committed(ptr<ProgressTracker> p) -> uint64_t;
  // Visit invokes the supplied closure for all tracked progresses in stable order.
  static auto Visit(ptr<ProgressTracker> p, fn<func<>(uint64_t, ptr<_eo_package::Progress>)> f) -> func<>;
  // QuorumActive returns true if the quorum is active from the view of the local
  // raft state machine. Otherwise, it returns false.
  static auto QuorumActive(ptr<ProgressTracker> p) -> func<bool>;
  // VoterNodes returns a sorted slice of voters.
  static auto VoterNodes(ptr<ProgressTracker> p) -> slice<uint64_t>;
  // LearnerNodes returns a sorted slice of learners.
  static auto LearnerNodes(ptr<ProgressTracker> p) -> slice<uint64_t>;
  // ResetVotes prepares for a new round of vote counting via recordVote.
  static void ResetVotes(ptr<ProgressTracker> p);
  // RecordVote records that the node with the given id voted for this Raft
  // instance if v == true (and declined it otherwise).
  static void RecordVote(ptr<ProgressTracker> p, uint64_t id, bool v);
  // TallyVotes returns the number of granted and rejected Votes, and whether the
  // election outcome is known.
  static auto TallyVotes(ptr<ProgressTracker> p) -> std::tuple<int64_t, int64_t, quorum::VoteResult>;

  static auto Clone(ptr<ProgressTracker> _eo_receiver) -> _eo_package::Config;
  static auto String(ProgressTracker _eo_receiver) -> std::string;

  using _eo_methods = eo::methods<eo::method<&ProgressTracker::ConfState, "ConfState">,
    eo::method<&ProgressTracker::IsSingleton, "IsSingleton">,
    eo::method<&ProgressTracker::Committed, "Committed">,
    eo::method<&ProgressTracker::Visit, "Visit">,
    eo::method<&ProgressTracker::QuorumActive, "QuorumActive">,
    eo::method<&ProgressTracker::VoterNodes, "VoterNodes">,
    eo::method<&ProgressTracker::LearnerNodes, "LearnerNodes">,
    eo::method<&ProgressTracker::ResetVotes, "ResetVotes">,
    eo::method<&ProgressTracker::RecordVote, "RecordVote">,
    eo::method<&ProgressTracker::TallyVotes, "TallyVotes">,
    eo::method<&ProgressTracker::Clone, "Clone">,
    eo::method<&ProgressTracker::String, "String">>;
};

struct matchAckIndexer : eo::defined<matchAckIndexer, map<uint64_t, ptr<Progress>>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "tracker.matchAckIndexer";

  // AckedIndex implements IndexLookuper.
  static auto AckedIndex(matchAckIndexer l, uint64_t id) -> std::tuple<quorum::Index, bool>;

  using _eo_methods = eo::methods<eo::method<&matchAckIndexer::AckedIndex, "AckedIndex">>;
};

// StateProbe indicates a follower whose last index isn't known. Such a
// follower is "probed" (i.e. an append sent periodically) to narrow down
// its last index. In the ideal (and common) case, only one round of probing
// is necessary as the follower will react with a hint. Followers that are
// probed over extended periods of time are often offline.
inline constexpr StateType StateProbe = StateType{0};
// StateReplicate is the state steady in which a follower eagerly receives
// log entries to append to its log.
inline constexpr StateType StateReplicate = StateType{1};
// StateSnapshot indicates a follower that needs log entries not available
// from the leader's Raft log. Such a follower needs a full snapshot to
// return to StateReplicate.
inline constexpr StateType StateSnapshot = StateType{2};

inline auto ProgressTracker::Clone(ptr<ProgressTracker> _eo_receiver) -> _eo_package::Config {
  return _eo_package::Config::Clone(ptr(_eo_receiver, &_eo_receiver->Config));
}

inline auto ProgressTracker::String(ProgressTracker _eo_receiver) -> std::string {
  return _eo_package::Config::String(_eo_receiver.Config);
}

// NewInflights sets up an Inflights that allows up to size inflight messages,
// with the total byte size up to maxBytes. If maxBytes is 0 then there is no
// byte size limit. The maxBytes limit is soft, i.e. we accept a single message
// that brings it from size < maxBytes to size >= maxBytes.
auto NewInflights(int64_t size, uint64_t maxBytes) -> ptr<Inflights>;
// MakeProgressTracker initializes a ProgressTracker.
auto MakeProgressTracker(int64_t maxInflight, uint64_t maxBytes) -> ProgressTracker;

inline std::array<std::string, 3> prstmap{};

inline func<> eo_init() {
  prstmap = std::array<std::string, 3>{"StateProbe"s, "StateReplicate"s, "StateSnapshot"s};
  static_cast<void>(quorum::AckedIndexer(matchAckIndexer{}));
  co_return;
}

} // namespace go_etcd_io_raft_v3_tracker
