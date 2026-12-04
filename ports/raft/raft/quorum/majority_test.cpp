//@L majority_test.go:1
#include "go.etcd.io/raft/v3/quorum/package_test.h"

namespace go_etcd_io_raft_v3_quorum {

auto TestDescribe(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    std::string name{};
    MajorityConfig c{};
    mapAckIndexer indexer{};
    std::string expectedResult{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto testCases = slice<_eo_struct_0>::of({
    _eo_struct_0{
      .name = "different commit index for each voter"s,
      .c = MajorityConfig(map<uint64_t, eo::empty_struct>::of({
        {1, eo::empty_struct{}},
        {2, eo::empty_struct{}},
        {3, eo::empty_struct{}},
      })),
      .indexer = mapAckIndexer(map<uint64_t, Index>::of({
        {1, Index{101}},
        {2, Index{102}},
        {3, Index{103}},
      })),
      .expectedResult = R"(       idx
>      101    (id=1)
x>     102    (id=2)
xx>    103    (id=3)
)"s,
    },
    _eo_struct_0{
      .name = "same commit index for all voters"s,
      .c = MajorityConfig(map<uint64_t, eo::empty_struct>::of({
        {1, eo::empty_struct{}},
        {2, eo::empty_struct{}},
        {3, eo::empty_struct{}},
      })),
      .indexer = mapAckIndexer(map<uint64_t, Index>::of({
        {1, Index{100}},
        {2, Index{100}},
        {3, Index{100}},
      })),
      .expectedResult = R"(       idx
>      100    (id=1)
>      100    (id=2)
>      100    (id=3)
)"s,
    },
    _eo_struct_0{
      .name = "same commit index for part of the voters"s,
      .c = MajorityConfig(map<uint64_t, eo::empty_struct>::of({
        {1, eo::empty_struct{}},
        {2, eo::empty_struct{}},
        {3, eo::empty_struct{}},
      })),
      .indexer = mapAckIndexer(map<uint64_t, Index>::of({
        {1, Index{100}},
        {2, Index{102}},
        {3, Index{102}},
      })),
      .expectedResult = R"(       idx
>      100    (id=1)
x>     102    (id=2)
x>     102    (id=3)
)"s,
    },
    _eo_struct_0{
      .name = "missing some commit indexes"s,
      .c = MajorityConfig(map<uint64_t, eo::empty_struct>::of({
        {1, eo::empty_struct{}},
        {2, eo::empty_struct{}},
        {3, eo::empty_struct{}},
      })),
      .indexer = mapAckIndexer(map<uint64_t, Index>::of({
        {1, Index{101}},
        {3, Index{103}},
      })),
      .expectedResult = R"(       idx
x>     101    (id=1)
?        0    (id=2)
xx>    103    (id=3)
)"s,
    },
  });

  for (auto [_eo_range_key, tc] : eo::range(testCases)) {
    co_await testing::T::Run(t, tc.name, [=](ptr<testing::T> t) mutable -> func<> {
      auto actualResult = MajorityConfig::Describe(tc.c, tc.indexer);
      require::Equal(t, tc.expectedResult, actualResult, nullptr);
      co_return;
    });
  }
}

} // namespace go_etcd_io_raft_v3_quorum
