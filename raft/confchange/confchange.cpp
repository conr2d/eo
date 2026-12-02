// Copyright 2019 The etcd Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "go.etcd.io/raft/v3/confchange/package.h"

namespace go_etcd_io_raft_v3_confchange {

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
auto Changer::EnterJoint(Changer c,
  bool autoLeave,
  slice<ptr<pb::ConfChangeSingle>> ccs) -> std::tuple<tracker::Config, tracker::ProgressMap, error> {
  auto [cfg, trk, err] = Changer::checkAndCopy(c);
  if (err != nullptr) {
    return Changer::err(c, err);
  }
  if (joint(cfg)) {
    auto err = errors::New("config is already joint"s);
    return Changer::err(c, err);
  }
  if (eo::len(incoming(cfg.Voters)) == 0) {
    // We allow adding nodes to an empty config for convenience (testing and
    // bootstrap), but you can't enter a joint state.
    auto err = errors::New("can't make a zero-voter config joint"s);
    return Changer::err(c, err);
  }
  // Clear the outgoing config.
  *outgoingPtr(ref(cfg.Voters)) = quorum::MajorityConfig(map<uint64_t, eo::empty_struct>::of({}));
  // Copy incoming to outgoing.
  for (auto [id, _eo_range_value] : eo::range(incoming(cfg.Voters))) {
    eo::map_entry(outgoing(cfg.Voters), id) = eo::empty_struct{};
  }

  if (auto err = Changer::apply(c, ref(cfg), trk, ccs); err != nullptr) {
    return Changer::err(c, err);
  }
  cfg.AutoLeave = autoLeave;
  return checkAndReturn(cfg, trk);
}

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
auto Changer::LeaveJoint(Changer c) -> std::tuple<tracker::Config, tracker::ProgressMap, error> {
  auto [cfg, trk, err] = Changer::checkAndCopy(c);
  if (err != nullptr) {
    return Changer::err(c, err);
  }
  if (!joint(cfg)) {
    auto err = errors::New("can't leave a non-joint config"s);
    return Changer::err(c, err);
  }
  for (auto [id, _eo_range_value] : eo::range(cfg.LearnersNext)) {
    nilAwareAdd(ref(cfg.Learners), id);
    eo::map_get(trk, id)->IsLearner = true;
  }
  cfg.LearnersNext = nullptr;

  for (auto [id, _eo_range_value] : eo::range(outgoing(cfg.Voters))) {
    auto isVoter = eo::map_get_ok(incoming(cfg.Voters), id).second;
    auto isLearner = eo::map_get_ok(cfg.Learners, id).second;

    if (!isVoter && !isLearner) {
      eo::delete_(trk, id);
    }
  }
  *outgoingPtr(ref(cfg.Voters)) = nullptr;
  cfg.AutoLeave = false;

  return checkAndReturn(cfg, trk);
}

// Simple carries out a series of configuration changes that (in aggregate)
// mutates the incoming majority config Voters[0] by at most one. This method
// will return an error if that is not the case, if the resulting quorum is
// zero, or if the configuration is in a joint state (i.e. if there is an
// outgoing configuration).
auto Changer::Simple(Changer c,
  slice<ptr<pb::ConfChangeSingle>> ccs) -> std::tuple<tracker::Config, tracker::ProgressMap, error> {
  auto [cfg, trk, err] = Changer::checkAndCopy(c);
  if (err != nullptr) {
    return Changer::err(c, err);
  }
  if (joint(cfg)) {
    auto err = errors::New("can't apply simple config change in joint config"s);
    return Changer::err(c, err);
  }
  if (auto err = Changer::apply(c, ref(cfg), trk, ccs); err != nullptr) {
    return Changer::err(c, err);
  }
  auto _eo_call_0 = incoming(c.Tracker.Config.Voters);
  auto _eo_call_1 = incoming(cfg.Voters);
  if (auto n = symdiff(_eo_call_0, _eo_call_1); n > 1) {
    return {tracker::Config{}, nullptr, errors::New("more than one voter changed without entering joint config"s)};
  }

  return checkAndReturn(cfg, trk);
}

// apply a change to the configuration. By convention, changes to voters are
// always made to the incoming majority config Voters[0]. Voters[1] is either
// empty or preserves the outgoing majority configuration while in a joint state.
auto Changer::apply(
  Changer c, ptr<tracker::Config> cfg, tracker::ProgressMap trk, slice<ptr<pb::ConfChangeSingle>> ccs) -> error {
  for (auto [_eo_range_key, cc] : eo::range(ccs)) {
    if (pb::ConfChangeSingle::GetNodeId(cc) == 0) {
      // etcd replaces the NodeId with zero if it decides (downstream of
      // raft) to not apply a change, so we have to have explicit code
      // here to ignore these.
      continue;
    }
    if (auto _eo_switch = pb::ConfChangeSingle::GetType(cc); _eo_switch == pb::ConfChangeAddNode) {
      Changer::makeVoter(c, cfg, trk, pb::ConfChangeSingle::GetNodeId(cc));
    } else if (_eo_switch == pb::ConfChangeAddLearnerNode) {
      Changer::makeLearner(c, cfg, trk, pb::ConfChangeSingle::GetNodeId(cc));
    } else if (_eo_switch == pb::ConfChangeRemoveNode) {
      Changer::remove(c, cfg, trk, pb::ConfChangeSingle::GetNodeId(cc));
    } else if (_eo_switch == pb::ConfChangeUpdateNode) {
    } else {
      return fmt::Errorf("unexpected conf type %d"s, pb::ConfChangeSingle::GetType(cc));
    }
  }
  if (eo::len(incoming(cfg->Voters)) == 0) {
    return errors::New("removed all voters"s);
  }
  return nullptr;
}

// makeVoter adds or promotes the given ID to be a voter in the incoming
// majority config.
void Changer::makeVoter(Changer c, ptr<tracker::Config> cfg, tracker::ProgressMap trk, uint64_t id) {
  auto pr = eo::map_get(trk, id);
  if (pr == nullptr) {
    Changer::initProgress(c, cfg, trk, id, false /* isLearner */);
    return;
  }

  pr->IsLearner = false;
  nilAwareDelete(ptr(cfg, &cfg->Learners), id);
  nilAwareDelete(ptr(cfg, &cfg->LearnersNext), id);
  eo::map_entry(incoming(cfg->Voters), id) = eo::empty_struct{};
}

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
void Changer::makeLearner(Changer c, ptr<tracker::Config> cfg, tracker::ProgressMap trk, uint64_t id) {
  auto pr = eo::map_get(trk, id);
  if (pr == nullptr) {
    Changer::initProgress(c, cfg, trk, id, true /* isLearner */);
    return;
  }
  if (pr->IsLearner) {
    return;
  }
  // Remove any existing voter in the incoming config...
  Changer::remove(c, cfg, trk, id);
  // ... but save the Progress.
  eo::map_entry(trk, id) = pr;
  // Use LearnersNext if we can't add the learner to Learners directly, i.e.
  // if the peer is still tracked as a voter in the outgoing config. It will
  // be turned into a learner in LeaveJoint().
  //
  // Otherwise, add a regular learner right away.
  if (auto onRight = eo::map_get_ok(outgoing(cfg->Voters), id).second; onRight) {
    nilAwareAdd(ptr(cfg, &cfg->LearnersNext), id);
  } else {
    pr->IsLearner = true;
    nilAwareAdd(ptr(cfg, &cfg->Learners), id);
  }
}

// remove this peer as a voter or learner from the incoming config.
void Changer::remove(Changer c, ptr<tracker::Config> cfg, tracker::ProgressMap trk, uint64_t id) {
  if (auto ok = eo::map_get_ok(trk, id).second; !ok) {
    return;
  }

  eo::delete_(incoming(cfg->Voters), id);
  nilAwareDelete(ptr(cfg, &cfg->Learners), id);
  nilAwareDelete(ptr(cfg, &cfg->LearnersNext), id);

  // If the peer is still a voter in the outgoing config, keep the Progress.
  if (auto onRight = eo::map_get_ok(outgoing(cfg->Voters), id).second; !onRight) {
    eo::delete_(trk, id);
  }
}

// initProgress initializes a new progress for the given node or learner.
void Changer::initProgress(Changer c, ptr<tracker::Config> cfg, tracker::ProgressMap trk, uint64_t id, bool isLearner) {
  if (!isLearner) {
    eo::map_entry(incoming(cfg->Voters), id) = eo::empty_struct{};
  } else {
    nilAwareAdd(ptr(cfg, &cfg->Learners), id);
  }
  auto _eo_call_0 = tracker::NewInflights(c.Tracker.MaxInflight, c.Tracker.MaxInflightBytes);
  eo::map_entry(trk, id) = New<tracker::Progress>(tracker::Progress{
    // Initializing the Progress with the last index means that the follower
    // can be probed (with the last index).
    //
    // TODO(tbg): seems awfully optimistic. Using the first index would be
    // better. The general expectation here is that the follower has no log
    // at all (and will thus likely need a snapshot), though the app may
    // have applied a snapshot out of band before adding the replica (thus
    // making the first index the better choice).
    .Match = 0,
    .Next = eo::max(c.LastIndex, uint64_t{1}), // invariant: Match < Next
    // When a node is first added, we should mark it as recently active.
    // Otherwise, CheckQuorum may cause us to step down if it is invoked
    // before the added node has had a chance to communicate with us.
    .RecentActive = true,
    .Inflights = _eo_call_0,
    .IsLearner = isLearner,
  });
}

// checkInvariants makes sure that the config and progress are compatible with
// each other. This is used to check both what the Changer is initialized with,
// as well as what it returns.
auto checkInvariants(tracker::Config cfg, tracker::ProgressMap trk) -> error {
  // NB: intentionally allow the empty config. In production we'll never see a
  // non-empty config (we prevent it from being created) but we will need to
  // be able to *create* an initial config, for example during bootstrap (or
  // during tests). Instead of having to hand-code this, we allow
  // transitioning from an empty config into any other legal and non-empty
  // config.
  for (auto [_eo_range_key, ids] : eo::range(slice<map<uint64_t, eo::empty_struct>>::of({
         quorum::JointConfig::IDs(cfg.Voters),
         cfg.Learners,
         cfg.LearnersNext,
       }))) {
    for (auto [id, _eo_range_value] : eo::range(ids)) {
      if (auto ok = eo::map_get_ok(trk, id).second; !ok) {
        return fmt::Errorf("no progress for %d"s, id);
      }
    }
  }

  // Any staged learner was staged because it could not be directly added due
  // to a conflicting voter in the outgoing config.
  for (auto [id, _eo_range_value] : eo::range(cfg.LearnersNext)) {
    if (auto ok = eo::map_get_ok(outgoing(cfg.Voters), id).second; !ok) {
      return fmt::Errorf("%d is in LearnersNext, but not Voters[1]"s, id);
    }
    if (eo::map_get(trk, id)->IsLearner) {
      return fmt::Errorf("%d is in LearnersNext, but is already marked as learner"s, id);
    }
  }
  // Conversely Learners and Voters doesn't intersect at all.
  for (auto [id, _eo_range_value] : eo::range(cfg.Learners)) {
    if (auto ok = eo::map_get_ok(outgoing(cfg.Voters), id).second; ok) {
      return fmt::Errorf("%d is in Learners and Voters[1]"s, id);
    }
    if (auto ok = eo::map_get_ok(incoming(cfg.Voters), id).second; ok) {
      return fmt::Errorf("%d is in Learners and Voters[0]"s, id);
    }
    if (!eo::map_get(trk, id)->IsLearner) {
      return fmt::Errorf("%d is in Learners, but is not marked as learner"s, id);
    }
  }

  if (!joint(cfg)) {
    // We enforce that empty maps are nil instead of zero.
    if (outgoing(cfg.Voters) != nullptr) {
      return fmt::Errorf("cfg.Voters[1] must be nil when not joint"s);
    }
    if (cfg.LearnersNext != nullptr) {
      return fmt::Errorf("cfg.LearnersNext must be nil when not joint"s);
    }
    if (cfg.AutoLeave) {
      return fmt::Errorf("AutoLeave must be false when not joint"s);
    }
  }

  return nullptr;
}

// checkAndCopy copies the tracker's config and progress map (deeply enough for
// the purposes of the Changer) and returns those copies. It returns an error
// if checkInvariants does.
auto Changer::checkAndCopy(Changer c) -> std::tuple<tracker::Config, tracker::ProgressMap, error> {
  auto cfg = tracker::Config::Clone(ref(c.Tracker.Config));
  auto trk = tracker::ProgressMap(map<uint64_t, ptr<tracker::Progress>>::of({}));

  for (auto [id, pr] : eo::range(c.Tracker.Progress)) {
    // A shallow copy is enough because we only mutate the Learner field.
    auto ppr = New<tracker::Progress>(*pr);
    eo::map_entry(trk, id) = ppr;
  }
  return checkAndReturn(cfg, trk);
}

// checkAndReturn calls checkInvariants on the input and returns either the
// resulting error or the input.
auto checkAndReturn(tracker::Config cfg,
  tracker::ProgressMap trk) -> std::tuple<tracker::Config, tracker::ProgressMap, error> {
  if (auto err = checkInvariants(cfg, trk); err != nullptr) {
    return {tracker::Config{}, tracker::ProgressMap(map<uint64_t, ptr<tracker::Progress>>::of({})), err};
  }
  return {cfg, trk, nullptr};
}

// err returns zero values and an error.
auto Changer::err(Changer c, error err) -> std::tuple<tracker::Config, tracker::ProgressMap, error> {
  return {tracker::Config{}, nullptr, err};
}

// nilAwareAdd populates a map entry, creating the map if necessary.
void nilAwareAdd(ptr<map<uint64_t, eo::empty_struct>> m, uint64_t id) {
  if (*m == nullptr) {
    *m = map<uint64_t, eo::empty_struct>::of({});
  }
  eo::map_entry(*m, id) = eo::empty_struct{};
}

// nilAwareDelete deletes from a map, nil'ing the map itself if it is empty after.
void nilAwareDelete(ptr<map<uint64_t, eo::empty_struct>> m, uint64_t id) {
  if (*m == nullptr) {
    return;
  }
  eo::delete_(*m, id);
  if (eo::len(*m) == 0) {
    *m = nullptr;
  }
}

// symdiff returns the count of the symmetric difference between the sets of
// uint64s, i.e. len( (l - r) \union (r - l)).
auto symdiff(map<uint64_t, eo::empty_struct> l, map<uint64_t, eo::empty_struct> r) -> int64_t {
  int64_t n{};
  auto pairs = slice<std::array<quorum::MajorityConfig, 2>>::of({
    std::array<quorum::MajorityConfig, 2>{l, r}, // count elems in l but not in r
    std::array<quorum::MajorityConfig, 2>{r, l}, // count elems in r but not in l
  });
  for (auto [_eo_range_key, p] : eo::range(pairs)) {
    for (auto [id, _eo_range_value] : eo::range(eo::at(p, 0))) {
      if (auto ok = eo::map_get_ok(eo::at(p, 1), id).second; !ok) {
        n++;
      }
    }
  }
  return n;
}

auto joint(tracker::Config cfg) -> bool {
  return eo::len(outgoing(cfg.Voters)) > 0;
}

auto incoming(quorum::JointConfig voters) -> quorum::MajorityConfig {
  return eo::at(voters, 0);
}
auto outgoing(quorum::JointConfig voters) -> quorum::MajorityConfig {
  return eo::at(voters, 1);
}
auto outgoingPtr(ptr<quorum::JointConfig> voters) -> ptr<quorum::MajorityConfig> {
  return ptr(voters, &eo::at(*voters, 1));
}

// Describe prints the type and NodeId of the configuration changes as a
// space-delimited string.
auto Describe(slice<ptr<pb::ConfChangeSingle>> ccs) -> std::string {
  auto buf = New<strings::Builder>();
  for (auto [_eo_range_key, cc] : eo::range(ccs)) {
    if (buf->Len() > 0) {
      buf->WriteByte(32);
    }
    auto _eo_call_0 = pb::ConfChangeSingle::GetType(cc);
    auto _eo_call_1 = pb::ConfChangeSingle::GetNodeId(cc);
    fmt::Fprintf(buf, "%s(%d)"s, _eo_call_0, _eo_call_1);
  }
  return buf->String();
}

} // namespace go_etcd_io_raft_v3_confchange
