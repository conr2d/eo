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

#include "go.etcd.io/raft/v3/quorum/package.h"

namespace go_etcd_io_raft_v3_quorum {

auto JointConfig::String(JointConfig c) -> std::string {
  if (eo::len(eo::at(c, 1)) > 0) {
    auto _eo_call_0 = MajorityConfig::String(eo::at(c, 0));
    auto _eo_call_1 = MajorityConfig::String(eo::at(c, 1));
    return _eo_call_0 + "&&"s + _eo_call_1;
  }
  return MajorityConfig::String(eo::at(c, 0));
}

// IDs returns a newly initialized map representing the set of voters present
// in the joint configuration.
auto JointConfig::IDs(JointConfig c) -> map<uint64_t, eo::empty_struct> {
  auto m = map<uint64_t, eo::empty_struct>::of({});
  for (auto [_eo_range_key, cc] : eo::range(c)) {
    for (auto [id, _eo_range_value] : eo::range(cc)) {
      eo::map_entry(m, id) = eo::empty_struct{};
    }
  }
  return m;
}

// Describe returns a (multi-line) representation of the commit indexes for the
// given lookuper.
auto JointConfig::Describe(JointConfig c, AckedIndexer l) -> std::string {
  return MajorityConfig::Describe(MajorityConfig(JointConfig::IDs(c)), l);
}

// CommittedIndex returns the largest committed index for the given joint
// quorum. An index is jointly committed if it is committed in both constituent
// majorities.
auto JointConfig::CommittedIndex(JointConfig c, AckedIndexer l) -> Index {
  auto idx0 = MajorityConfig::CommittedIndex(eo::at(c, 0), l);
  auto idx1 = MajorityConfig::CommittedIndex(eo::at(c, 1), l);
  if (idx0 < idx1) {
    return idx0;
  }
  return idx1;
}

// VoteResult takes a mapping of voters to yes/no (true/false) votes and returns
// a result indicating whether the vote is pending, lost, or won. A joint quorum
// requires both majority quorums to vote in favor.
auto JointConfig::VoteResult(JointConfig c, map<uint64_t, bool> votes) -> _eo_package::VoteResult {
  auto r1 = MajorityConfig::VoteResult(eo::at(c, 0), votes);
  auto r2 = MajorityConfig::VoteResult(eo::at(c, 1), votes);

  if (r1 == r2) {
    // If they agree, return the agreed state.
    return r1;
  }
  if (r1 == VoteLost || r2 == VoteLost) {
    // If either config has lost, loss is the only possible outcome.
    return VoteLost;
  }
  // One side won, the other one is pending, so the whole outcome is.
  return VotePending;
}

} // namespace go_etcd_io_raft_v3_quorum
