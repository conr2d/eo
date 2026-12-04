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

auto MajorityConfig::String(MajorityConfig c) -> std::string {
  auto sl = eo::make_slice<uint64_t>(0, eo::len(c));
  for (auto [id, _eo_range_value] : eo::range(c)) {
    sl = eo::append(sl, {id});
  }
  slices::Sort(sl);
  auto buf = New<strings::Builder>();
  buf->WriteByte(40);
  for (auto i : eo::range(eo::len(sl))) {
    if (i > 0) {
      buf->WriteByte(32);
    }
    fmt::Fprintf(buf, "%x"s, eo::at(sl, i));
  }
  buf->WriteByte(41);
  return buf->String();
}

// Describe returns a (multi-line) representation of the commit indexes for the
// given lookuper.
auto MajorityConfig::Describe(MajorityConfig c, AckedIndexer l) -> std::string {
  if (eo::len(c) == 0) {
    return "<empty majority quorum>"s;
  }
  struct tup {
    uint64_t id{};
    Index idx{};
    bool ok{}; // idx found?
    int64_t bar{}; // length of bar displayed for this tup

    auto operator==(const tup&) const -> bool = default;
  };

  // Below, populate .bar so that the i-th largest commit index has bar i (we
  // plot this as sort of a progress bar). The actual code is a bit more
  // complicated and also makes sure that equal index => equal bar.

  auto n = eo::len(c);
  auto info = eo::make_slice<tup>(0, n);
  for (auto [id, _eo_range_value] : eo::range(c)) {
    auto [idx, ok] = l.AckedIndex(id);
    info = eo::append(info, {tup{.id = id, .idx = idx, .ok = ok}});
  }

  // Sort by index
  slices::SortFunc(info, [=](tup a, tup b) mutable -> int64_t {
    if (auto n = cmp::Compare(a.idx, b.idx); n != 0) {
      return n;
    }
    return cmp::Compare(a.id, b.id);
  });

  // Populate .bar.
  for (auto i = int64_t{1}; i < eo::len(info); i++) {
    if (eo::at(info, i - 1).idx < eo::at(info, i).idx) {
      eo::at(info, i).bar = i;
    } else {
      eo::at(info, i).bar = eo::at(info, i - 1).bar;
    }
  }

  // Sort by ID.
  slices::SortFunc(info, [=](tup a, tup b) mutable -> int64_t { return cmp::Compare(a.id, b.id); });

  auto buf = New<strings::Builder>();

  // Print.
  fmt::Fprint(buf, strings::Repeat(" "s, n) + "    idx\n"s);
  for (auto i : eo::range(eo::len(info))) {
    auto bar = eo::at(info, i).bar;
    if (!eo::at(info, i).ok) {
      fmt::Fprint(buf, "?"s + strings::Repeat(" "s, n));
    } else {
      auto _eo_call_0 = strings::Repeat("x"s, bar);
      auto _eo_call_1 = strings::Repeat(" "s, n - bar);
      fmt::Fprint(buf, _eo_call_0 + ">"s + _eo_call_1);
    }
    fmt::Fprintf(buf, " %5d    (id=%x)\n"s, eo::at(info, i).idx, eo::at(info, i).id);
  }
  return buf->String();
}

// Slice returns the MajorityConfig as a sorted slice.
auto MajorityConfig::Slice(MajorityConfig c) -> slice<uint64_t> {
  slice<uint64_t> sl;
  for (auto [id, _eo_range_value] : eo::range(c)) {
    sl = eo::append(sl, {id});
  }
  slices::Sort(sl);
  return sl;
}

// CommittedIndex computes the committed index from those supplied via the
// provided AckedIndexer (for the active config).
auto MajorityConfig::CommittedIndex(MajorityConfig c, AckedIndexer l) -> Index {
  auto n = eo::len(c);
  if (n == 0) {
    // This plays well with joint quorums which, when one half is the zero
    // MajorityConfig, should behave like the other half.
    return Index{math::MaxUint64};
  }

  // Use an on-stack slice to collect the committed indexes when n <= 7
  // (otherwise we alloc). The alternative is to stash a slice on
  // MajorityConfig, but this impairs usability (as is, MajorityConfig is just
  // a map, and that's nice). The assumption is that running with a
  // replication factor of >7 is rare, and in cases in which it happens
  // performance is a lesser concern (additionally the performance
  // implications of an allocation here are far from drastic).
  std::array<uint64_t, 7> stk{};
  slice<uint64_t> srt;
  if (eo::len(stk) >= n) {
    srt = eo::subslice(ref(stk), 0, n);
  } else {
    srt = eo::make_slice<uint64_t>(n);
  }

  {
    // Fill the slice with the indexes observed. Any unused slots will be
    // left as zero; these correspond to voters that may report in, but
    // haven't yet. We fill from the right (since the zeroes will end up on
    // the left after sorting below anyway).
    auto i = n - 1;
    for (auto [id, _eo_range_value] : eo::range(c)) {
      if (auto [idx, ok] = l.AckedIndex(id); ok) {
        eo::at(srt, i) = uint64_t(idx);
        i--;
      }
    }
  }
  slices::Sort(srt);

  // The smallest index into the array for which the value is acked by a
  // quorum. In other words, from the end of the slice, move n/2+1 to the
  // left (accounting for zero-indexing).
  auto pos = n - (n / 2 + 1);
  return Index(eo::at(srt, pos));
}

// VoteResult takes a mapping of voters to yes/no (true/false) votes and returns
// a result indicating whether the vote is pending (i.e. neither a quorum of
// yes/no has been reached), won (a quorum of yes has been reached), or lost (a
// quorum of no has been reached).
auto MajorityConfig::VoteResult(MajorityConfig c, map<uint64_t, bool> votes) -> _eo_package::VoteResult {
  if (eo::len(c) == 0) {
    // By convention, the elections on an empty config win. This comes in
    // handy with joint quorums because it'll make a half-populated joint
    // quorum behave like a majority quorum.
    return VoteWon;
  }

  int64_t votedCnt{}; //vote counts for yes.
  int64_t missing{};
  for (auto [id, _eo_range_value] : eo::range(c)) {
    auto [v, ok] = eo::map_get_ok(votes, id);
    if (!ok) {
      missing++;
      continue;
    }
    if (v) {
      votedCnt++;
    }
  }

  auto q = eo::len(c) / 2 + 1;
  if (votedCnt >= q) {
    return VoteWon;
  }
  if (votedCnt + missing >= q) {
    return VotePending;
  }
  return VoteLost;
}

} // namespace go_etcd_io_raft_v3_quorum
