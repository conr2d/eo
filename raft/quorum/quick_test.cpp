//@L quick_test.go:1
#include "go.etcd.io/raft/v3/quorum/package_test.h"

namespace go_etcd_io_raft_v3_quorum {

auto idxMap::Generate(idxMap _eo_receiver, ptr<math::rand::Rand> rand, int64_t size) -> reflect::Value {
  auto m = smallRandIdxMap(rand, size);
  return reflect::ValueOf(m);
}

auto memberMap::Generate(memberMap _eo_receiver, ptr<math::rand::Rand> rand, int64_t size) -> reflect::Value {
  auto m = smallRandIdxMap(rand, size);
  auto mm = map<uint64_t, eo::empty_struct>::of({});
  for (auto [id, _eo_range_value] : eo::range(m)) {
    eo::map_entry(mm, id) = eo::empty_struct{};
  }
  return reflect::ValueOf(mm);
}

// TestQuick uses quickcheck to heuristically assert that the main
// implementation of (MajorityConfig).CommittedIndex agrees with a "dumb"
// alternative version.
auto TestQuick(ptr<testing::T> t) -> func<> {
  auto cfg = New<testing::quick::Config>(testing::quick::Config{
    .MaxCount = 50000,
  });

  co_await testing::T::Run(t, "majority_commit"s, [=](ptr<testing::T> t) mutable -> func<> {
    auto fn1 = [=](memberMap c, idxMap l) mutable -> uint64_t {
      return uint64_t(MajorityConfig::CommittedIndex(MajorityConfig(c), mapAckIndexer(l)));
    };
    auto fn2 = [=](memberMap c, idxMap l) mutable -> uint64_t {
      return uint64_t(alternativeMajorityCommittedIndex(MajorityConfig(c), mapAckIndexer(l)));
    };
    require::NoError(t, testing::quick::CheckEqual(fn1, fn2, cfg), nullptr);
    co_return;
  });
}

// smallRandIdxMap returns a reasonably sized map of ids to commit indexes.
auto smallRandIdxMap(ptr<math::rand::Rand> rand, int64_t _eo_arg_1) -> map<uint64_t, Index> {
  // Hard-code a reasonably small size here (quick will hard-code 50, which
  // is not useful here).
  auto size = int64_t{10};

  auto n = math::rand::Rand::Intn(rand, size);
  auto _eo_call_0 = math::rand::Rand::Perm(rand, 2 * n);
  auto ids = eo::subslice(_eo_call_0, 0, n);
  auto idxs = eo::make_slice<int64_t>(eo::len(ids));
  for (auto i : eo::range(eo::len(idxs))) {
    eo::at(idxs, i) = math::rand::Rand::Intn(rand, n);
  }

  auto m = map<uint64_t, Index>::of({});
  for (auto i : eo::range(eo::len(ids))) {
    eo::map_entry(m, uint64_t(eo::at(ids, i))) = Index(eo::at(idxs, i));
  }
  return m;
}

// This is an alternative implementation of (MajorityConfig).CommittedIndex(l).
auto alternativeMajorityCommittedIndex(MajorityConfig c, AckedIndexer l) -> Index {
  if (eo::len(c) == 0) {
    return Index{18446744073709551615u};
  }

  auto idToIdx = map<uint64_t, Index>::of({});
  for (auto [id, _eo_range_value] : eo::range(c)) {
    if (auto [idx, ok] = l.AckedIndex(id); ok) {
      eo::map_entry(idToIdx, id) = idx;
    }
  }

  // Build a map from index to voters who have acked that or any higher index.
  auto idxToVotes = map<Index, int64_t>::of({});
  for (auto [_eo_range_key, idx] : eo::range(idToIdx)) {
    eo::map_entry(idxToVotes, idx) = 0;
  }

  for (auto [_eo_range_key, idx] : eo::range(idToIdx)) {
    for (auto [idy, _eo_range_value] : eo::range(idxToVotes)) {
      if (idy > idx) {
        continue;
      }
      eo::map_entry(idxToVotes, idy)++;
    }
  }

  // Find the maximum index that has achieved quorum.
  auto q = eo::len(c) / 2 + 1;
  Index maxQuorumIdx{};
  for (auto [idx, n] : eo::range(idxToVotes)) {
    if (n >= q && idx > maxQuorumIdx) {
      maxQuorumIdx = idx;
    }
  }

  return maxQuorumIdx;
}

} // namespace go_etcd_io_raft_v3_quorum
