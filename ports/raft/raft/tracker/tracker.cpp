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

#include "go.etcd.io/raft/v3/tracker/package.h"

namespace go_etcd_io_raft_v3_tracker {

auto Config::String(Config c) -> std::string {
  auto buf = New<strings::Builder>();
  fmt::Fprintf(buf, "voters=%s"s, c.Voters);
  if (c.Learners != nullptr) {
    fmt::Fprintf(buf, " learners=%s"s, quorum::MajorityConfig::String(quorum::MajorityConfig(c.Learners)));
  }
  if (c.LearnersNext != nullptr) {
    fmt::Fprintf(buf, " learners_next=%s"s, quorum::MajorityConfig::String(quorum::MajorityConfig(c.LearnersNext)));
  }
  if (c.AutoLeave) {
    fmt::Fprint(buf, " autoleave"s);
  }
  return buf->String();
}

// Clone returns a copy of the Config that shares no memory with the original.
auto Config::Clone(ptr<Config> c) -> Config {
  auto clone = [=](map<uint64_t, eo::empty_struct> m) mutable -> map<uint64_t, eo::empty_struct> {
    if (m == nullptr) {
      return nullptr;
    }
    auto mm = eo::make_map<uint64_t, eo::empty_struct>(eo::len(m));
    for (auto [k, _eo_range_value] : eo::range(m)) {
      eo::map_entry(mm, k) = eo::empty_struct{};
    }
    return mm;
  };
  return Config{
    .Voters = quorum::JointConfig(
      std::array<quorum::MajorityConfig, 2>{clone(eo::at(c->Voters, 0)), clone(eo::at(c->Voters, 1))}),
    .Learners = clone(c->Learners),
    .LearnersNext = clone(c->LearnersNext),
  };
}

// MakeProgressTracker initializes a ProgressTracker.
auto MakeProgressTracker(int64_t maxInflight, uint64_t maxBytes) -> ProgressTracker {
  auto p = ProgressTracker{
    .Config =
      Config{
        .Voters = quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{
          quorum::MajorityConfig(map<uint64_t, eo::empty_struct>::of({})),
          quorum::MajorityConfig{}, // only populated when used
        }),
        .Learners = nullptr, // only populated when used
        .LearnersNext = nullptr, // only populated when used
      },
    .Progress = map<uint64_t, ptr<Progress>>::of({}),
    .Votes = map<uint64_t, bool>::of({}),
    .MaxInflight = maxInflight,
    .MaxInflightBytes = maxBytes,
  };
  return p;
}

// ConfState returns a ConfState representing the active configuration.
auto ProgressTracker::ConfState(ptr<ProgressTracker> p) -> ptr<pb::ConfState> {
  auto _eo_call_0 = quorum::MajorityConfig::Slice(eo::at(p->Config.Voters, 0));
  auto _eo_call_1 = quorum::MajorityConfig::Slice(eo::at(p->Config.Voters, 1));
  auto _eo_call_2 = quorum::MajorityConfig::Slice(quorum::MajorityConfig(p->Config.Learners));
  auto _eo_call_3 = quorum::MajorityConfig::Slice(quorum::MajorityConfig(p->Config.LearnersNext));
  return New<pb::ConfState>(pb::ConfState{
    .Voters = _eo_call_0,
    .Learners = _eo_call_2,
    .VotersOutgoing = _eo_call_1,
    .LearnersNext = _eo_call_3,
    .AutoLeave = New<bool>(p->Config.AutoLeave),
  });
}

// IsSingleton returns true if (and only if) there is only one voting member
// (i.e. the leader) in the current configuration.
auto ProgressTracker::IsSingleton(ptr<ProgressTracker> p) -> bool {
  return eo::len(eo::at(p->Config.Voters, 0)) == 1 && eo::len(eo::at(p->Config.Voters, 1)) == 0;
}

// AckedIndex implements IndexLookuper.
auto matchAckIndexer::AckedIndex(matchAckIndexer l, uint64_t id) -> std::tuple<quorum::Index, bool> {
  auto [pr, ok] = eo::map_get_ok(l, id);
  if (!ok) {
    return {quorum::Index{0}, false};
  }
  return {quorum::Index(pr->Match), true};
}

// Committed returns the largest log index known to be committed based on what
// the voting members of the group have acknowledged.
auto ProgressTracker::Committed(ptr<ProgressTracker> p) -> uint64_t {
  return uint64_t(quorum::JointConfig::CommittedIndex(p->Config.Voters, matchAckIndexer(p->Progress)));
}

// Visit invokes the supplied closure for all tracked progresses in stable order.
auto ProgressTracker::Visit(ptr<ProgressTracker> p, fn<func<>(uint64_t, ptr<_eo_package::Progress>)> f) -> func<> {
  auto n = eo::len(p->Progress);
  // We need to sort the IDs and don't want to allocate since this is hot code.
  // The optimization here mirrors that in `(MajorityConfig).CommittedIndex`,
  // see there for details.
  std::array<uint64_t, 7> sl{};
  slice<uint64_t> ids;
  if (int64_t{7} >= n) {
    ids = eo::subslice(ref(sl), 0, n);
  } else {
    ids = eo::make_slice<uint64_t>(n);
  }
  for (auto [id, _eo_range_value] : eo::range(p->Progress)) {
    n--;
    eo::at(ids, n) = id;
  }
  slices::Sort(ids);
  for (auto [_eo_range_key, id] : eo::range(ids)) {
    co_await f(id, eo::map_get(p->Progress, id));
  }
}

// QuorumActive returns true if the quorum is active from the view of the local
// raft state machine. Otherwise, it returns false.
auto ProgressTracker::QuorumActive(ptr<ProgressTracker> p) -> func<bool> {
  auto votes = map<uint64_t, bool>::of({});
  co_await ProgressTracker::Visit(p, [=](uint64_t id, ptr<_eo_package::Progress> pr) mutable {
    if (pr->IsLearner) {
      return;
    }
    eo::map_entry(votes, id) = pr->RecentActive;
  });

  co_return quorum::JointConfig::VoteResult(p->Config.Voters, votes) == quorum::VoteWon;
}

// VoterNodes returns a sorted slice of voters.
auto ProgressTracker::VoterNodes(ptr<ProgressTracker> p) -> slice<uint64_t> {
  auto m = quorum::JointConfig::IDs(p->Config.Voters);
  auto nodes = eo::make_slice<uint64_t>(0, eo::len(m));
  for (auto [id, _eo_range_value] : eo::range(m)) {
    nodes = eo::append(nodes, {id});
  }
  slices::Sort(nodes);
  return nodes;
}

// LearnerNodes returns a sorted slice of learners.
auto ProgressTracker::LearnerNodes(ptr<ProgressTracker> p) -> slice<uint64_t> {
  if (eo::len(p->Config.Learners) == 0) {
    return nullptr;
  }
  auto nodes = eo::make_slice<uint64_t>(0, eo::len(p->Config.Learners));
  for (auto [id, _eo_range_value] : eo::range(p->Config.Learners)) {
    nodes = eo::append(nodes, {id});
  }
  slices::Sort(nodes);
  return nodes;
}

// ResetVotes prepares for a new round of vote counting via recordVote.
void ProgressTracker::ResetVotes(ptr<ProgressTracker> p) {
  p->Votes = map<uint64_t, bool>::of({});
}

// RecordVote records that the node with the given id voted for this Raft
// instance if v == true (and declined it otherwise).
void ProgressTracker::RecordVote(ptr<ProgressTracker> p, uint64_t id, bool v) {
  auto ok = eo::map_get_ok(p->Votes, id).second;
  if (!ok) {
    eo::map_entry(p->Votes, id) = v;
  }
}

// TallyVotes returns the number of granted and rejected Votes, and whether the
// election outcome is known.
auto ProgressTracker::TallyVotes(ptr<ProgressTracker> p) -> std::tuple<int64_t, int64_t, quorum::VoteResult> {
  int64_t granted{};
  int64_t rejected{};
  // Make sure to populate granted/rejected correctly even if the Votes slice
  // contains members no longer part of the configuration. This doesn't really
  // matter in the way the numbers are used (they're informational), but might
  // as well get it right.
  for (auto [id, pr] : eo::range(p->Progress)) {
    if (pr->IsLearner) {
      continue;
    }
    auto [v, voted] = eo::map_get_ok(p->Votes, id);
    if (!voted) {
      continue;
    }
    if (v) {
      granted++;
    } else {
      rejected++;
    }
  }
  auto result = quorum::JointConfig::VoteResult(p->Config.Voters, p->Votes);
  return {granted, rejected, result};
}

} // namespace go_etcd_io_raft_v3_tracker
