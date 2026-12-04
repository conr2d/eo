//@L confstate_test.go:1
#include "go.etcd.io/raft/v3/raftpb/package_test.h"

namespace go_etcd_io_raft_v3_raftpb {

auto TestConfState_Equivalent(ptr<testing::T> t) -> func<> {
  struct testCase {
    ptr<ConfState> cs{}, cs2{};
    bool ok{};

    auto operator==(const testCase&) const -> bool = default;
  };

  auto testCases = slice<testCase>::of({
    // Reordered voters and learners.
    testCase{New<ConfState>(ConfState{
               .Voters = slice<uint64_t>::of({1, 2, 3}),
               .Learners = slice<uint64_t>::of({5, 4, 6}),
               .VotersOutgoing = slice<uint64_t>::of({9, 8, 7}),
               .LearnersNext = slice<uint64_t>::of({10, 20, 15}),
             }),
      New<ConfState>(ConfState{
        .Voters = slice<uint64_t>::of({1, 2, 3}),
        .Learners = slice<uint64_t>::of({4, 5, 6}),
        .VotersOutgoing = slice<uint64_t>::of({7, 9, 8}),
        .LearnersNext = slice<uint64_t>::of({20, 10, 15}),
      }),
      true},
    // Not sensitive to nil vs empty slice.
    testCase{New<ConfState>(ConfState{.Voters = slice<uint64_t>::of({})}),
      New<ConfState>(ConfState{.Voters = slice<uint64_t>{}}),
      true},
    // Non-equivalent voters.
    testCase{New<ConfState>(ConfState{.Voters = slice<uint64_t>::of({1, 2, 3, 4})}),
      New<ConfState>(ConfState{.Voters = slice<uint64_t>::of({2, 1, 3})}),
      false},
    testCase{New<ConfState>(ConfState{.Voters = slice<uint64_t>::of({1, 4, 3})}),
      New<ConfState>(ConfState{.Voters = slice<uint64_t>::of({2, 1, 3})}),
      false},
    // Non-equivalent learners.
    testCase{New<ConfState>(ConfState{.Voters = slice<uint64_t>::of({1, 2, 3, 4})}),
      New<ConfState>(ConfState{.Voters = slice<uint64_t>::of({2, 1, 3})}),
      false},
    // Sensitive to AutoLeave flag.
    testCase{New<ConfState>(ConfState{.AutoLeave = New<bool>(true)}), New<ConfState>(ConfState{}), false},
  });

  for (auto [_eo_range_key, tc] : eo::range(testCases)) {
    co_await testing::T::Run(t, ""s, [=](ptr<testing::T> t) mutable -> func<> {
      auto cs = EnsureConfState(tc.cs);
      auto cs2 = EnsureConfState(tc.cs2);
      require::Equal(t, tc.ok, ConfState::Equivalent(cs, cs2) == nullptr, nullptr);
      co_return;
    });
  }
}

} // namespace go_etcd_io_raft_v3_raftpb
