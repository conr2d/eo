//@L bench_test.go:1
#include "go.etcd.io/raft/v3/quorum/package_test.h"

namespace go_etcd_io_raft_v3_quorum {

auto BenchmarkMajorityConfig_CommittedIndex(ptr<testing::B> b) -> func<> {
  // go test -run - -bench . -benchmem ./raft/quorum
  for (auto [_eo_range_key, n] : eo::range(slice<int64_t>::of({1, 3, 5, 7, 9, 11}))) {
    co_await testing::B::Run(b, fmt::Sprintf("voters=%d"s, n), [=](ptr<testing::B> b) mutable -> func<> {
      auto c = MajorityConfig(map<uint64_t, eo::empty_struct>::of({}));
      auto l = mapAckIndexer(map<uint64_t, Index>::of({}));
      for (auto i = uint64_t{0}; i < uint64_t(n); i++) {
        eo::map_entry(c, i + 1) = eo::empty_struct{};
        eo::map_entry(l, i + 1) = Index(math::rand::Int63n(math::MaxInt64));
      }

      for (auto i = int64_t{0}; i < b->N; i++) {
        static_cast<void>(MajorityConfig::CommittedIndex(c, l));
      }
      co_return;
    });
  }
}

} // namespace go_etcd_io_raft_v3_quorum
