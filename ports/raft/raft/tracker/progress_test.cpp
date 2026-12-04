//@L progress_test.go:1
#include "go.etcd.io/raft/v3/tracker/package_test.h"

namespace go_etcd_io_raft_v3_tracker {

auto TestProgressString(ptr<testing::T> t) -> func<> {
  auto ins = NewInflights(1, 0);
  Inflights::Add(ins, 123, 1);
  auto pr = New<Progress>(Progress{
    .Match = 1,
    .Next = 2,
    .State = StateSnapshot,
    .PendingSnapshot = 123,
    .RecentActive = false,
    .MsgAppFlowPaused = true,
    .Inflights = ins,
    .IsLearner = true,
  });
  static const std::string exp =
    "StateSnapshot match=1 next=2 learner paused pendingSnap=123 inactive inflight=1[full]"s;
  assert::Equal(t, exp, Progress::String(pr), nullptr);
  co_return;
}

auto TestProgressIsPaused(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    StateType state{};
    bool paused{};

    bool w{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{StateProbe, false, false},
    _eo_struct_0{StateProbe, true, true},
    _eo_struct_0{StateReplicate, false, false},
    _eo_struct_0{StateReplicate, true, true},
    _eo_struct_0{StateSnapshot, false, true},
    _eo_struct_0{StateSnapshot, true, true},
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto p = New<Progress>(Progress{
      .State = tt.state,
      .MsgAppFlowPaused = tt.paused,
      .Inflights = NewInflights(256, 0),
    });
    auto _eo_call_0 = Progress::IsPaused(p);
    assert::Equal(t, tt.w, _eo_call_0, slice<any>::of({i}));
  }
  co_return;
}

// TestProgressResume ensures that MaybeUpdate and MaybeDecrTo will reset
// MsgAppFlowPaused.
auto TestProgressResume(ptr<testing::T> t) -> func<> {
  auto p = New<Progress>(Progress{
    .Next = 2,
    .MsgAppFlowPaused = true,
  });
  Progress::MaybeDecrTo(p, 1, 1);
  assert::False(t, p->MsgAppFlowPaused, nullptr);
  p->MsgAppFlowPaused = true;
  Progress::MaybeUpdate(p, 2);
  assert::False(t, p->MsgAppFlowPaused, nullptr);
  co_return;
}

auto TestProgressBecomeProbe(ptr<testing::T> t) -> func<> {
  auto match = uint64_t{1};
  struct _eo_struct_0 {
    ptr<Progress> p{};
    uint64_t wnext{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = NewInflights(256, 0);
  auto _eo_call_1 = NewInflights(256, 0);
  auto _eo_call_2 = NewInflights(256, 0);
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{
      New<Progress>(Progress{.Match = match, .Next = 5, .State = StateReplicate, .Inflights = _eo_call_0}),
      2,
    },
    _eo_struct_0{
      // snapshot finish
      New<Progress>(
        Progress{.Match = match, .Next = 5, .State = StateSnapshot, .PendingSnapshot = 10, .Inflights = _eo_call_1}),
      11,
    },
    _eo_struct_0{
      // snapshot failure
      New<Progress>(
        Progress{.Match = match, .Next = 5, .State = StateSnapshot, .PendingSnapshot = 0, .Inflights = _eo_call_2}),
      2,
    },
  });
  for (auto [i, tt] : eo::range(tests)) {
    Progress::BecomeProbe(tt.p);
    assert::Equal(t, StateProbe, tt.p->State, slice<any>::of({i}));
    assert::Equal(t, match, tt.p->Match, slice<any>::of({i}));
    assert::Equal(t, tt.wnext, tt.p->Next, slice<any>::of({i}));
  }
  co_return;
}

auto TestProgressBecomeReplicate(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = NewInflights(256, 0);
  auto p = New<Progress>(Progress{.Match = 1, .Next = 5, .State = StateProbe, .Inflights = _eo_call_0});
  Progress::BecomeReplicate(p);
  assert::Equal(t, StateReplicate, p->State, nullptr);
  assert::Equal(t, uint64_t{1}, p->Match, nullptr);
  assert::Equal(t, p->Match + 1, p->Next, nullptr);
  co_return;
}

auto TestProgressBecomeSnapshot(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = NewInflights(256, 0);
  auto p = New<Progress>(Progress{.Match = 1, .Next = 5, .State = StateProbe, .Inflights = _eo_call_0});
  Progress::BecomeSnapshot(p, 10);
  assert::Equal(t, StateSnapshot, p->State, nullptr);
  assert::Equal(t, uint64_t{1}, p->Match, nullptr);
  assert::Equal(t, uint64_t{10}, p->PendingSnapshot, nullptr);
  co_return;
}

auto TestProgressUpdate(ptr<testing::T> t) -> func<> {
  auto prevM = uint64_t{3};
  auto prevN = uint64_t{5};
  struct _eo_struct_0 {
    uint64_t update{};

    uint64_t wm{};
    uint64_t wn{};
    bool wok{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{prevM - 1, prevM, prevN, false}, // do not decrease match, next
    _eo_struct_0{prevM, prevM, prevN, false}, // do not decrease next
    _eo_struct_0{prevM + 1, prevM + 1, prevN, true}, // increase match, do not decrease next
    _eo_struct_0{prevM + 2, prevM + 2, prevN + 1, true}, // increase match, next
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto p = New<Progress>(Progress{
      .Match = prevM,
      .Next = prevN,
    });
    auto _eo_call_0 = Progress::MaybeUpdate(p, tt.update);
    assert::Equal(t, tt.wok, _eo_call_0, slice<any>::of({i}));
    assert::Equal(t, tt.wm, p->Match, slice<any>::of({i}));
    assert::Equal(t, tt.wn, p->Next, slice<any>::of({i}));
  }
  co_return;
}

auto TestProgressMaybeDecr(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    StateType state{};
    uint64_t m{};
    uint64_t n{};
    uint64_t rejected{};
    uint64_t last{};

    bool w{};
    uint64_t wn{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{
      // state replicate and rejected is not greater than match
      StateReplicate,
      5,
      10,
      5,
      5,
      false,
      10,
    },
    _eo_struct_0{
      // state replicate and rejected is not greater than match
      StateReplicate,
      5,
      10,
      4,
      4,
      false,
      10,
    },
    _eo_struct_0{
      // state replicate and rejected is greater than match
      // directly decrease to match+1
      StateReplicate,
      5,
      10,
      9,
      9,
      true,
      6,
    },
    _eo_struct_0{
      // next-1 != rejected is always false
      StateProbe,
      0,
      0,
      0,
      0,
      false,
      0,
    },
    _eo_struct_0{
      // next-1 != rejected is always false
      StateProbe,
      0,
      10,
      5,
      5,
      false,
      10,
    },
    _eo_struct_0{
      // next>1 = decremented by 1
      StateProbe,
      0,
      10,
      9,
      9,
      true,
      9,
    },
    _eo_struct_0{
      // next>1 = decremented by 1
      StateProbe,
      0,
      2,
      1,
      1,
      true,
      1,
    },
    _eo_struct_0{
      // next<=1 = reset to 1
      StateProbe,
      0,
      1,
      0,
      0,
      true,
      1,
    },
    _eo_struct_0{
      // decrease to min(rejected, last+1)
      StateProbe,
      0,
      10,
      9,
      2,
      true,
      3,
    },
    _eo_struct_0{
      // rejected < 1, reset to 1
      StateProbe,
      0,
      10,
      9,
      0,
      true,
      1,
    },
  });
  for (auto [i, tt] : eo::range(tests)) {
    auto p = New<Progress>(Progress{
      .Match = tt.m,
      .Next = tt.n,
      .State = tt.state,
    });
    auto _eo_call_0 = Progress::MaybeDecrTo(p, tt.rejected, tt.last);
    assert::Equal(t, tt.w, _eo_call_0, slice<any>::of({i}));
    assert::Equal(t, tt.m, p->Match, slice<any>::of({i}));
    assert::Equal(t, tt.wn, p->Next, slice<any>::of({i}));
  }
  co_return;
}

} // namespace go_etcd_io_raft_v3_tracker
