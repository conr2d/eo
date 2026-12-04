#pragma once

#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/strings.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

#include "go.etcd.io/raft/v3/quorum/package.h"
#include "go.etcd.io/raft/v3/raftpb/package.h"
#include "go.etcd.io/raft/v3/tracker/package.h"

using namespace eo;

namespace go_etcd_io_raft_v3_confchange {

namespace _eo_package = ::go_etcd_io_raft_v3_confchange;
namespace quorum = ::go_etcd_io_raft_v3_quorum;
namespace pb = ::go_etcd_io_raft_v3_raftpb;
namespace tracker = ::go_etcd_io_raft_v3_tracker;

struct Changer;

// Changer facilitates configuration changes. It exposes methods to handle
// simple and joint consensus while performing the proper validation that allows
// refusing invalid configuration changes before they affect the active
// configuration.
struct Changer {
  static constexpr std::string_view _eo_name = "confchange.Changer";

  tracker::ProgressTracker Tracker{};
  uint64_t LastIndex{};

  auto operator==(const Changer&) const -> bool = default;

  // EnterJoint verifies that the outgoing (=right) majority config of the joint
  // config is empty and initializes it with a copy of the incoming (=left)
  // majority config. That is, it transitions from
  //
  //	(1 2 3)&&()
  //
  // to
  //
  //	(1 2 3)&&(1 2 3).
  //
  // The supplied changes are then applied to the incoming majority config,
  // resulting in a joint configuration that in terms of the Raft thesis[1]
  // (Section 4.3) corresponds to `C_{new,old}`.
  //
  // [1]: https://github.com/ongardie/dissertation/blob/master/online-trim.pdf
  static auto EnterJoint(Changer c,
    bool autoLeave,
    slice<ptr<pb::ConfChangeSingle>> ccs) -> std::tuple<tracker::Config, tracker::ProgressMap, error>;
  // LeaveJoint transitions out of a joint configuration. It is an error to call
  // this method if the configuration is not joint, i.e. if the outgoing majority
  // config Voters[1] is empty.
  //
  // The outgoing majority config of the joint configuration will be removed,
  // that is, the incoming config is promoted as the sole decision maker. In the
  // notation of the Raft thesis[1] (Section 4.3), this method transitions from
  // `C_{new,old}` into `C_new`.
  //
  // At the same time, any staged learners (LearnersNext) the addition of which
  // was held back by an overlapping voter in the former outgoing config will be
  // inserted into Learners.
  //
  // [1]: https://github.com/ongardie/dissertation/blob/master/online-trim.pdf
  static auto LeaveJoint(Changer c) -> std::tuple<tracker::Config, tracker::ProgressMap, error>;
  // Simple carries out a series of configuration changes that (in aggregate)
  // mutates the incoming majority config Voters[0] by at most one. This method
  // will return an error if that is not the case, if the resulting quorum is
  // zero, or if the configuration is in a joint state (i.e. if there is an
  // outgoing configuration).
  static auto Simple(Changer c,
    slice<ptr<pb::ConfChangeSingle>> ccs) -> std::tuple<tracker::Config, tracker::ProgressMap, error>;
  // apply a change to the configuration. By convention, changes to voters are
  // always made to the incoming majority config Voters[0]. Voters[1] is either
  // empty or preserves the outgoing majority configuration while in a joint state.
  static auto apply(
    Changer c, ptr<tracker::Config> cfg, tracker::ProgressMap trk, slice<ptr<pb::ConfChangeSingle>> ccs) -> error;
  // makeVoter adds or promotes the given ID to be a voter in the incoming
  // majority config.
  static void makeVoter(Changer c, ptr<tracker::Config> cfg, tracker::ProgressMap trk, uint64_t id);
  // makeLearner makes the given ID a learner or stages it to be a learner once
  // an active joint configuration is exited.
  //
  // The former happens when the peer is not a part of the outgoing config, in
  // which case we either add a new learner or demote a voter in the incoming
  // config.
  //
  // The latter case occurs when the configuration is joint and the peer is a
  // voter in the outgoing config. In that case, we do not want to add the peer
  // as a learner because then we'd have to track a peer as a voter and learner
  // simultaneously. Instead, we add the learner to LearnersNext, so that it will
  // be added to Learners the moment the outgoing config is removed by
  // LeaveJoint().
  static void makeLearner(Changer c, ptr<tracker::Config> cfg, tracker::ProgressMap trk, uint64_t id);
  // remove this peer as a voter or learner from the incoming config.
  static void remove(Changer c, ptr<tracker::Config> cfg, tracker::ProgressMap trk, uint64_t id);
  // initProgress initializes a new progress for the given node or learner.
  static void initProgress(Changer c, ptr<tracker::Config> cfg, tracker::ProgressMap trk, uint64_t id, bool isLearner);
  // checkAndCopy copies the tracker's config and progress map (deeply enough for
  // the purposes of the Changer) and returns those copies. It returns an error
  // if checkInvariants does.
  static auto checkAndCopy(Changer c) -> std::tuple<tracker::Config, tracker::ProgressMap, error>;
  // err returns zero values and an error.
  static auto err(Changer c, error err) -> std::tuple<tracker::Config, tracker::ProgressMap, error>;

  using _eo_methods = eo::methods<eo::method<&Changer::EnterJoint, "EnterJoint">,
    eo::method<&Changer::LeaveJoint, "LeaveJoint">,
    eo::method<&Changer::Simple, "Simple">,
    eo::method<&Changer::apply, "apply">,
    eo::method<&Changer::makeVoter, "makeVoter">,
    eo::method<&Changer::makeLearner, "makeLearner">,
    eo::method<&Changer::remove, "remove">,
    eo::method<&Changer::initProgress, "initProgress">,
    eo::method<&Changer::checkAndCopy, "checkAndCopy">,
    eo::method<&Changer::err, "err">>;
};

// checkInvariants makes sure that the config and progress are compatible with
// each other. This is used to check both what the Changer is initialized with,
// as well as what it returns.
auto checkInvariants(tracker::Config cfg, tracker::ProgressMap trk) -> error;
// checkAndReturn calls checkInvariants on the input and returns either the
// resulting error or the input.
auto checkAndReturn(tracker::Config cfg,
  tracker::ProgressMap trk) -> std::tuple<tracker::Config, tracker::ProgressMap, error>;
// nilAwareAdd populates a map entry, creating the map if necessary.
void nilAwareAdd(ptr<map<uint64_t, eo::empty_struct>> m, uint64_t id);
// nilAwareDelete deletes from a map, nil'ing the map itself if it is empty after.
void nilAwareDelete(ptr<map<uint64_t, eo::empty_struct>> m, uint64_t id);
// symdiff returns the count of the symmetric difference between the sets of
// uint64s, i.e. len( (l - r) \union (r - l)).
auto symdiff(map<uint64_t, eo::empty_struct> l, map<uint64_t, eo::empty_struct> r) -> int64_t;
auto joint(tracker::Config cfg) -> bool;
auto incoming(quorum::JointConfig voters) -> quorum::MajorityConfig;
auto outgoing(quorum::JointConfig voters) -> quorum::MajorityConfig;
auto outgoingPtr(ptr<quorum::JointConfig> voters) -> ptr<quorum::MajorityConfig>;
// Describe prints the type and NodeId of the configuration changes as a
// space-delimited string.
auto Describe(slice<ptr<pb::ConfChangeSingle>> ccs) -> std::string;
// toConfChangeSingle translates a conf state into 1) a slice of operations creating
// first the config that will become the outgoing one, and then the incoming one, and
// b) another slice that, when applied to the config resulted from 1), represents the
// ConfState.
auto toConfChangeSingle(
  ptr<pb::ConfState> cs) -> std::tuple<slice<ptr<pb::ConfChangeSingle>>, slice<ptr<pb::ConfChangeSingle>>>;
auto chain(Changer chg, slice<fn<std::tuple<tracker::Config, tracker::ProgressMap, error>(Changer)>> ops)
  -> std::tuple<tracker::Config, tracker::ProgressMap, error>;
// Restore takes a Changer (which must represent an empty configuration), and
// runs a sequence of changes enacting the configuration described in the
// ConfState.
//
// TODO(tbg) it's silly that this takes a Changer. Unravel this by making sure
// the Changer only needs a ProgressMap (not a whole Tracker) at which point
// this can just take LastIndex and MaxInflight directly instead and cook up
// the results from that alone.
auto Restore(Changer chg, ptr<pb::ConfState> cs) -> std::tuple<tracker::Config, tracker::ProgressMap, error>;

inline func<> eo_init() {
  co_return;
}

} // namespace go_etcd_io_raft_v3_confchange
