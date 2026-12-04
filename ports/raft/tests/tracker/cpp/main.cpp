// The test of etcd raft's tracker package:
//
//   - the tests of tracker/progress_test.go, with assert as printed results;
//   - the tests of tracker/inflights_test.go. They are in package tracker and build an Inflights
//     from its unexported fields, which this program cannot, so it builds them with NewInflights
//     and Add, and prints the unexported fields with %+v where the tests compare them;
//   - the ProgressTracker on fixed configurations: its String, ConfState, IsSingleton, Committed,
//     QuorumActive, VoterNodes, LearnerNodes, Visit, votes, and Clone;
//   - a random test of Progress, which applies a seeded sequence of every method, including the
//     ones that panic, and prints the Progress and its Inflights after each step;
//   - a random test of ProgressTracker, on seeded configurations, progress maps, and votes.
//
// The first records of a random test print in full and the rest as a hash.
#include "github.com/conr2d/raft/tests/tracker/package.h"

namespace github_com_conr2d_raft_tests_tracker {

void emit(std::string s) {
  out.WriteString(s);
  out.WriteByte(10);
}

void flush() {
  fmt::Print(out.String());
  out.Reset();
}

auto rng::next(ptr<rng> r) -> uint64_t {
  r->state = r->state * 6364136223846793005 + 1442695040888963407;
  return r->state >> 11;
}

auto rng::intn(ptr<rng> r, int64_t n) -> int64_t {
  return int64_t(rng::next(r) % uint64_t(n));
}

// fnv is FNV-1a over the text of a record.
auto fnv(uint64_t h, std::string s) -> uint64_t {
  for (auto i = int64_t{0}; i < eo::len(s); i++) {
    h ^= uint64_t(eo::at(s, i));
    h *= 1099511628211;
  }
  return h;
}

// attempt calls f and records the value of a panic.
auto attempt(std::string name, fn<func<>()> f) -> func<> {
  eo_defer_scope;
  try {
    eo_defer([&] {
      if (auto r = recover(); r != nullptr) {
        emit(name + " panic: "s + fmt::Sprint(r));
      }
    });
    co_await f();
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

// dump prints a Progress with its unexported fields, and its Inflights.
auto dump(ptr<tracker::Progress> pr) -> std::string {
  auto c = *pr;
  c.Inflights = nullptr;
  if (pr->Inflights == nullptr) {
    return fmt::Sprintf("%+v"s, c);
  }
  return fmt::Sprintf("%+v %+v"s, c, *pr->Inflights);
}

void testProgress() {
  emit("== TestProgressString"s);
  auto ins = tracker::NewInflights(1, 0);
  tracker::Inflights::Add(ins, 123, 1);
  auto pr = New<tracker::Progress>(tracker::Progress{
    .Match = 1,
    .Next = 2,
    .State = tracker::StateSnapshot,
    .PendingSnapshot = 123,
    .RecentActive = false,
    .MsgAppFlowPaused = true,
    .Inflights = ins,
    .IsLearner = true,
  });
  emit(tracker::Progress::String(pr));

  emit("== TestProgressIsPaused"s);
  struct pausedCase {
    tracker::StateType state{};
    bool paused{};
    bool w{};

    auto operator==(const pausedCase&) const -> bool = default;
  };
  auto pausedCases = slice<pausedCase>::of({
    pausedCase{tracker::StateProbe, false, false},
    pausedCase{tracker::StateProbe, true, true},
    pausedCase{tracker::StateReplicate, false, false},
    pausedCase{tracker::StateReplicate, true, true},
    pausedCase{tracker::StateSnapshot, false, true},
    pausedCase{tracker::StateSnapshot, true, true},
  });
  for (auto [i, tt] : eo::range(pausedCases)) {
    auto p = New<tracker::Progress>(tracker::Progress{
      .State = tt.state,
      .MsgAppFlowPaused = tt.paused,
      .Inflights = tracker::NewInflights(256, 0),
    });
    emit(fmt::Sprint(i, tt.w, tracker::Progress::IsPaused(p)));
  }

  emit("== TestProgressResume"s);
  auto p = New<tracker::Progress>(tracker::Progress{
    .Next = 2,
    .MsgAppFlowPaused = true,
  });
  tracker::Progress::MaybeDecrTo(p, 1, 1);
  emit(fmt::Sprint(p->MsgAppFlowPaused));
  p->MsgAppFlowPaused = true;
  tracker::Progress::MaybeUpdate(p, 2);
  emit(fmt::Sprint(p->MsgAppFlowPaused));

  emit("== TestProgressBecomeProbe"s);
  auto match = uint64_t{1};
  struct probeCase {
    ptr<tracker::Progress> p{};
    uint64_t wnext{};

    auto operator==(const probeCase&) const -> bool = default;
  };
  auto probeCases = slice<probeCase>::of({
    probeCase{
      New<tracker::Progress>(tracker::Progress{.Match = match,
        .Next = 5,
        .State = tracker::StateReplicate,
        .Inflights = tracker::NewInflights(256, 0)}),
      2,
    },
    probeCase{
      // snapshot finish
      New<tracker::Progress>(tracker::Progress{.Match = match,
        .Next = 5,
        .State = tracker::StateSnapshot,
        .PendingSnapshot = 10,
        .Inflights = tracker::NewInflights(256, 0)}),
      11,
    },
    probeCase{
      // snapshot failure
      New<tracker::Progress>(tracker::Progress{.Match = match,
        .Next = 5,
        .State = tracker::StateSnapshot,
        .PendingSnapshot = 0,
        .Inflights = tracker::NewInflights(256, 0)}),
      2,
    },
  });
  for (auto [i, tt] : eo::range(probeCases)) {
    tracker::Progress::BecomeProbe(tt.p);
    emit(fmt::Sprint(i, tt.p->State, tt.p->Match, tt.wnext, tt.p->Next));
  }

  emit("== TestProgressBecomeReplicate"s);
  p = New<tracker::Progress>(
    tracker::Progress{.Match = 1, .Next = 5, .State = tracker::StateProbe, .Inflights = tracker::NewInflights(256, 0)});
  tracker::Progress::BecomeReplicate(p);
  emit(fmt::Sprint(p->State, p->Match, p->Next));

  emit("== TestProgressBecomeSnapshot"s);
  p = New<tracker::Progress>(
    tracker::Progress{.Match = 1, .Next = 5, .State = tracker::StateProbe, .Inflights = tracker::NewInflights(256, 0)});
  tracker::Progress::BecomeSnapshot(p, 10);
  emit(fmt::Sprint(p->State, p->Match, p->PendingSnapshot));

  emit("== TestProgressUpdate"s);
  auto prevM = uint64_t{3};
  auto prevN = uint64_t{5};
  struct updateCase {
    uint64_t update{};
    uint64_t wm{};
    uint64_t wn{};
    bool wok{};

    auto operator==(const updateCase&) const -> bool = default;
  };
  auto updateCases = slice<updateCase>::of({
    updateCase{prevM - 1, prevM, prevN, false}, // do not decrease match, next
    updateCase{prevM, prevM, prevN, false}, // do not decrease next
    updateCase{prevM + 1, prevM + 1, prevN, true}, // increase match, do not decrease next
    updateCase{prevM + 2, prevM + 2, prevN + 1, true}, // increase match, next
  });
  for (auto [i, tt] : eo::range(updateCases)) {
    auto p = New<tracker::Progress>(tracker::Progress{
      .Match = prevM,
      .Next = prevN,
    });
    auto ok = tracker::Progress::MaybeUpdate(p, tt.update);
    emit(fmt::Sprint(i, tt.wok, ok, tt.wm, p->Match, tt.wn, p->Next));
  }

  emit("== TestProgressMaybeDecr"s);
  struct decrCase {
    tracker::StateType state{};
    uint64_t m{};
    uint64_t n{};
    uint64_t rejected{};
    uint64_t last{};
    bool w{};
    uint64_t wn{};

    auto operator==(const decrCase&) const -> bool = default;
  };
  auto decrCases = slice<decrCase>::of({
    decrCase{tracker::StateReplicate, 5, 10, 5, 5, false, 10},
    decrCase{tracker::StateReplicate, 5, 10, 4, 4, false, 10},
    decrCase{tracker::StateReplicate, 5, 10, 9, 9, true, 6},
    decrCase{tracker::StateProbe, 0, 0, 0, 0, false, 0},
    decrCase{tracker::StateProbe, 0, 10, 5, 5, false, 10},
    decrCase{tracker::StateProbe, 0, 10, 9, 9, true, 9},
    decrCase{tracker::StateProbe, 0, 2, 1, 1, true, 1},
    decrCase{tracker::StateProbe, 0, 1, 0, 0, true, 1},
    decrCase{tracker::StateProbe, 0, 10, 9, 2, true, 3},
    decrCase{tracker::StateProbe, 0, 10, 9, 0, true, 1},
  });
  for (auto [i, tt] : eo::range(decrCases)) {
    auto p = New<tracker::Progress>(tracker::Progress{
      .Match = tt.m,
      .Next = tt.n,
      .State = tt.state,
    });
    auto ok = tracker::Progress::MaybeDecrTo(p, tt.rejected, tt.last);
    emit(fmt::Sprint(i, tt.w, ok, tt.m, p->Match, tt.wn, p->Next));
  }

  emit("== Progress.String"s);
  for (auto [_eo_range_key, ps] : eo::range(slice<uint64_t>::of({0, 1, 2}))) {
    auto p = New<tracker::Progress>(
      tracker::Progress{.Next = 1, .PendingSnapshot = ps, .Inflights = tracker::NewInflights(1, 0)});
    emit(tracker::Progress::String(p));
  }
}

auto testInflights() -> func<> {
  emit("== TestInflightsAdd"s);
  auto in = tracker::NewInflights(10, 0);
  for (auto i = int64_t{0}; i < 5; i++) {
    tracker::Inflights::Add(in, uint64_t(i), uint64_t(100 + i));
  }
  emit(fmt::Sprintf("%+v"s, *in));
  for (auto i = int64_t{5}; i < 10; i++) {
    tracker::Inflights::Add(in, uint64_t(i), uint64_t(100 + i));
  }
  emit(fmt::Sprintf("%+v"s, *in));

  // The rotating case: start at 5, as the test sets it.
  auto in2 = tracker::NewInflights(10, 0);
  for (auto i = int64_t{0}; i < 6; i++) {
    tracker::Inflights::Add(in2, uint64_t(i), 1);
  }
  tracker::Inflights::FreeLE(in2, 4);
  tracker::Inflights::FreeLE(in2, 5);
  emit(fmt::Sprintf("%+v"s, *in2));
  for (auto i = int64_t{0}; i < 5; i++) {
    tracker::Inflights::Add(in2, uint64_t(i), uint64_t(100 + i));
  }
  emit(fmt::Sprintf("%+v"s, *in2));
  auto in3 = tracker::NewInflights(10, 0);
  for (auto i = int64_t{0}; i < 6; i++) {
    tracker::Inflights::Add(in3, uint64_t(i), 1);
  }
  tracker::Inflights::FreeLE(in3, 4);
  for (auto i = int64_t{1}; i < 10; i++) {
    tracker::Inflights::Add(in3, uint64_t(10 + i), uint64_t(100 + i));
  }
  emit(fmt::Sprintf("%+v %v"s, *in3, tracker::Inflights::Full(in3)));

  emit("== TestInflightFreeTo"s);
  in = tracker::NewInflights(10, 0);
  for (auto i = int64_t{0}; i < 10; i++) {
    tracker::Inflights::Add(in, uint64_t(i), uint64_t(100 + i));
  }
  tracker::Inflights::FreeLE(in, 0);
  emit(fmt::Sprintf("%+v"s, *in));
  tracker::Inflights::FreeLE(in, 4);
  emit(fmt::Sprintf("%+v"s, *in));
  tracker::Inflights::FreeLE(in, 8);
  emit(fmt::Sprintf("%+v"s, *in));
  // rotating case
  for (auto i = int64_t{10}; i < 15; i++) {
    tracker::Inflights::Add(in, uint64_t(i), uint64_t(100 + i));
  }
  tracker::Inflights::FreeLE(in, 12);
  emit(fmt::Sprintf("%+v"s, *in));
  tracker::Inflights::FreeLE(in, 14);
  emit(fmt::Sprintf("%+v"s, *in));
  tracker::Inflights::FreeLE(in, 3);
  emit(fmt::Sprintf("%+v"s, *in));

  emit("== TestInflightsFull"s);
  struct fullCase {
    std::string name{};
    int64_t size{};
    uint64_t maxBytes{};
    int64_t fullAt{};
    uint64_t freeLE{};
    int64_t againAt{};

    auto operator==(const fullCase&) const -> bool = default;
  };
  auto fullCases = slice<fullCase>::of({
    fullCase{.name = "always-full"s, .size = 0, .fullAt = 0},
    fullCase{.name = "single-entry"s, .size = 1, .fullAt = 1, .freeLE = 1, .againAt = 2},
    fullCase{.name = "single-entry-overflow"s, .size = 1, .maxBytes = 10, .fullAt = 1, .freeLE = 1, .againAt = 2},
    fullCase{.name = "multi-entry"s, .size = 15, .fullAt = 15, .freeLE = 6, .againAt = 22},
    fullCase{.name = "slight-overflow"s, .size = 8, .maxBytes = 400, .fullAt = 4, .freeLE = 2, .againAt = 7},
    fullCase{.name = "exact-max-bytes"s, .size = 8, .maxBytes = 406, .fullAt = 4, .freeLE = 3, .againAt = 8},
    fullCase{.name = "larger-overflow"s, .size = 15, .maxBytes = 408, .fullAt = 5, .freeLE = 1, .againAt = 6},
  });
  for (auto [_eo_range_key, tc] : eo::range(fullCases)) {
    auto in = tracker::NewInflights(tc.size, tc.maxBytes);
    auto addUntilFull = [=](int64_t begin, int64_t end) mutable {
      for (auto i = begin; i < end; i++) {
        if (tracker::Inflights::Full(in)) {
          emit(fmt::Sprintf("%s: full at %d, want %d"s, tc.name, i, end));
        }
        tracker::Inflights::Add(in, uint64_t(i), uint64_t(100 + i));
      }
      emit(fmt::Sprint(tc.name, " full at "s, end, ": "s, tracker::Inflights::Full(in)));
    };
    addUntilFull(0, tc.fullAt);
    tracker::Inflights::FreeLE(in, tc.freeLE);
    addUntilFull(tc.fullAt, tc.againAt);
    co_await attempt(tc.name, [=]() mutable { tracker::Inflights::Add(in, 100, 1024); });
    emit(fmt::Sprintf("%+v"s, *in));
  }

  emit("== TestInflightsReset"s);
  auto pr = New<tracker::Progress>(tracker::Progress{.Inflights = tracker::NewInflights(10, 1000)});
  auto index = uint64_t{0};
  for (auto epoch = int64_t{0}; epoch < 100; epoch++) {
    // ResetState resets the Inflights, as the test's in.reset() does.
    tracker::Progress::ResetState(pr, tracker::StateReplicate);
    for (auto i = int64_t{0}; i < 5; i++) {
      if (tracker::Inflights::Full(pr->Inflights)) {
        emit(fmt::Sprint("full at "s, epoch, i));
      }
      index++;
      tracker::Inflights::Add(pr->Inflights, index, 16);
    }
    tracker::Inflights::FreeLE(pr->Inflights, index - 2);
    if (tracker::Inflights::Full(pr->Inflights) || tracker::Inflights::Count(pr->Inflights) != 2) {
      emit(fmt::Sprint("epoch "s, epoch, ": "s, dump(pr)));
    }
  }
  emit(dump(pr));
  tracker::Inflights::FreeLE(pr->Inflights, index);
  emit(fmt::Sprint(tracker::Inflights::Count(pr->Inflights)));

  emit("== Inflights.Clone"s);
  in = tracker::NewInflights(4, 0);
  tracker::Inflights::Add(in, 1, 10);
  tracker::Inflights::Add(in, 2, 20);
  auto c = tracker::Inflights::Clone(in);
  tracker::Inflights::Add(c, 3, 30);
  tracker::Inflights::FreeLE(c, 1);
  tracker::Inflights::Add(in, 7, 70);
  emit(fmt::Sprintf("%+v"s, *in));
  emit(fmt::Sprintf("%+v"s, *c));
  auto empty = tracker::Inflights::Clone(tracker::NewInflights(3, 0));
  emit(fmt::Sprintf("%+v %v"s, *empty, tracker::Inflights::Full(empty)));

  // A clone that adds without growing its buffer writes into a buffer of its own.
  in = tracker::NewInflights(4, 0);
  for (auto i = int64_t{1}; i <= 4; i++) {
    tracker::Inflights::Add(in, uint64_t(i), uint64_t(10 * i));
  }
  tracker::Inflights::FreeLE(in, 2);
  c = tracker::Inflights::Clone(in);
  tracker::Inflights::Add(c, 5, 50);
  emit(fmt::Sprintf("%+v"s, *in));
  emit(fmt::Sprintf("%+v"s, *c));
}

auto set(slice<uint64_t> ids) -> map<uint64_t, eo::empty_struct> {
  auto m = map<uint64_t, eo::empty_struct>::of({});
  for (auto [_eo_range_key, id] : eo::range(ids)) {
    eo::map_entry(m, id) = eo::empty_struct{};
  }
  return m;
}

auto describe(ptr<tracker::ProgressTracker> p) -> func<> {
  emit(tracker::Config::String(p->Config));
  emit(tracker::Config::String(p->Config));
  emit(tracker::ProgressMap::String(p->Progress));
  auto cs = tracker::ProgressTracker::ConfState(p);
  emit(fmt::Sprint("ConfState "s,
    cs->Voters,
    cs->Voters == nullptr,
    cs->VotersOutgoing,
    cs->VotersOutgoing == nullptr,
    cs->Learners,
    cs->Learners == nullptr,
    cs->LearnersNext,
    cs->LearnersNext == nullptr,
    *cs->AutoLeave));
  auto _eo_call_0 = tracker::ProgressTracker::IsSingleton(p);
  auto _eo_call_1 = tracker::ProgressTracker::Committed(p);
  auto _eo_call_2 = co_await tracker::ProgressTracker::QuorumActive(p);
  emit(fmt::Sprint("IsSingleton "s, _eo_call_0, " Committed "s, _eo_call_1, " QuorumActive "s, _eo_call_2));
  auto voters = tracker::ProgressTracker::VoterNodes(p);
  auto learners = tracker::ProgressTracker::LearnerNodes(p);
  emit(fmt::Sprint("VoterNodes "s, voters, voters == nullptr, " LearnerNodes "s, learners, learners == nullptr));
  slice<std::string> visited;
  co_await tracker::ProgressTracker::Visit(p, [=, &visited](uint64_t id, ptr<tracker::Progress> pr) mutable {
    visited = eo::append(visited, {fmt::Sprintf("%d:%d"s, id, pr->Match)});
  });
  emit(fmt::Sprint("Visit "s, visited));
  auto [granted, rejected, result] = tracker::ProgressTracker::TallyVotes(p);
  emit(fmt::Sprint("TallyVotes "s, granted, rejected, result));
}

auto testProgressTracker() -> func<> {
  emit("== ProgressTracker"s);
  auto p = tracker::MakeProgressTracker(3, 100);
  co_await describe(ref(p));
  emit(fmt::Sprint(p.MaxInflight,
    p.MaxInflightBytes,
    p.Votes == nullptr,
    p.Config.Learners == nullptr,
    eo::at(p.Config.Voters, 1) == nullptr));

  eo::map_entry(eo::at(p.Config.Voters, 0), 1) = eo::empty_struct{};
  eo::map_entry(p.Progress, 1) = New<tracker::Progress>(
    tracker::Progress{.Match = 4, .Next = 5, .RecentActive = true, .Inflights = tracker::NewInflights(3, 0)});
  co_await describe(ref(p));

  for (auto id = uint64_t{2}; id <= 5; id++) {
    eo::map_entry(eo::at(p.Config.Voters, 0), id) = eo::empty_struct{};
    eo::map_entry(p.Progress, id) = New<tracker::Progress>(tracker::Progress{.Match = id * 3,
      .Next = id * 3 + 1,
      .RecentActive = id % 2 == 0,
      .Inflights = tracker::NewInflights(3, 0)});
  }
  eo::at(p.Config.Voters, 1) = quorum::MajorityConfig(set(slice<uint64_t>::of({1, 2, 6})));
  eo::map_entry(p.Progress, 6) = New<tracker::Progress>(
    tracker::Progress{.Match = 2, .Next = 3, .RecentActive = true, .Inflights = tracker::NewInflights(3, 0)});
  p.Config.Learners = set(slice<uint64_t>::of({7}));
  p.Config.LearnersNext = set(slice<uint64_t>::of({8, 9}));
  eo::map_entry(p.Progress, 7) = New<tracker::Progress>(tracker::Progress{.Match = 100,
    .Next = 101,
    .RecentActive = true,
    .Inflights = tracker::NewInflights(3, 0),
    .IsLearner = true});
  p.Config.AutoLeave = true;
  tracker::ProgressTracker::RecordVote(ref(p), 1, true);
  tracker::ProgressTracker::RecordVote(ref(p), 2, false);
  tracker::ProgressTracker::RecordVote(ref(p), 2, true);
  tracker::ProgressTracker::RecordVote(ref(p), 7, true);
  tracker::ProgressTracker::RecordVote(ref(p), 42, false);
  co_await describe(ref(p));

  tracker::ProgressTracker::ResetVotes(ref(p));
  for (auto id = uint64_t{1}; id <= 6; id++) {
    tracker::ProgressTracker::RecordVote(ref(p), id, id != 3);
  }
  co_await describe(ref(p));

  auto clone = tracker::Config::Clone(ref(p.Config));
  eo::map_entry(eo::at(clone.Voters, 0), 10) = eo::empty_struct{};
  eo::map_entry(clone.Learners, 11) = eo::empty_struct{};
  eo::delete_(eo::at(clone.Voters, 1), 6);
  emit(tracker::Config::String(clone));
  emit(tracker::Config::String(p.Config));
  p.Config.Learners = map<uint64_t, eo::empty_struct>::of({});
  p.Config.LearnersNext = nullptr;
  eo::at(p.Config.Voters, 1) = nullptr;
  clone = tracker::Config::Clone(ref(p.Config));
  emit(fmt::Sprint(tracker::Config::String(clone),
    " "s,
    clone.Learners == nullptr,
    clone.LearnersNext == nullptr,
    eo::at(clone.Voters, 1) == nullptr));
  co_await describe(ref(p));

  // More than seven progresses, which Visit sorts in a slice it allocates.
  for (auto id = uint64_t{10}; id < 20; id++) {
    eo::map_entry(p.Progress, id) =
      New<tracker::Progress>(tracker::Progress{.Match = id, .Next = id + 1, .Inflights = tracker::NewInflights(3, 0)});
  }
  co_await describe(ref(p));

  // A nil Votes map, a missing Inflights, and a nil Progress in the map.
  tracker::ProgressTracker z;
  auto _eo_call_0 = tracker::ProgressTracker::IsSingleton(ref(z));
  auto _eo_call_1 = tracker::ProgressTracker::Committed(ref(z));
  auto _eo_call_2 = tracker::ProgressTracker::VoterNodes(ref(z));
  auto _eo_call_3 = tracker::ProgressTracker::LearnerNodes(ref(z));
  emit(fmt::Sprint(_eo_call_0, _eo_call_1, _eo_call_2, _eo_call_3 == nullptr));
  auto [g, r, res] = tracker::ProgressTracker::TallyVotes(ref(z));
  emit(fmt::Sprint(g, r, res));
  co_await attempt("RecordVote on nil Votes"s,
    [=, &z]() mutable { tracker::ProgressTracker::RecordVote(ref(z), 1, true); });
  co_await attempt("ConfState"s,
    [=, &z]() mutable { emit(fmt::Sprint(*tracker::ProgressTracker::ConfState(ref(z))->AutoLeave)); });
  eo::map_entry(p.Progress, 30) = nullptr;
  co_await attempt("Visit with a nil Progress"s, [=, &p]() mutable -> func<> {
    co_await tracker::ProgressTracker::Visit(ref(p), [=](uint64_t id, ptr<tracker::Progress> pr) mutable {
      if (pr == nullptr) {
        emit(fmt::Sprint("nil progress "s, id));
      }
    });
  });
  co_await attempt("Committed with a nil Progress"s, [=, &p]() mutable {
    eo::map_entry(eo::at(p.Config.Voters, 0), 30) = eo::empty_struct{};
    emit(fmt::Sprint(tracker::ProgressTracker::Committed(ref(p))));
  });
  co_await attempt("ProgressMap.String with a nil Progress"s,
    [=, &p]() mutable { emit(tracker::ProgressMap::String(p.Progress)); });
  co_await attempt("Progress.String with nil Inflights"s,
    [=]() mutable { emit(tracker::Progress::String(New<tracker::Progress>(tracker::Progress{}))); });
  co_await attempt("ResetState with nil Inflights"s,
    [=]() mutable { tracker::Progress::ResetState(New<tracker::Progress>(tracker::Progress{}), tracker::StateProbe); });
  co_await attempt("SentEntries in StateSnapshot"s, [=]() mutable {
    tracker::Progress::SentEntries(New<tracker::Progress>(tracker::Progress{.State = tracker::StateSnapshot}), 1, 1);
  });
  co_await attempt("SentEntries in StateType(7)"s, [=]() mutable {
    tracker::Progress::SentEntries(New<tracker::Progress>(tracker::Progress{.State = tracker::StateType{7}}), 0, 0);
  });
  co_await attempt("IsPaused in StateType(3)"s, [=]() mutable {
    tracker::Progress::IsPaused(New<tracker::Progress>(tracker::Progress{.State = tracker::StateType{3}}));
  });
  co_await attempt("StateType(3).String"s, [=]() mutable { emit(tracker::StateType::String(tracker::StateType{3})); });
  emit(fmt::Sprint(tracker::StateProbe, tracker::StateReplicate, tracker::StateSnapshot));
  emit(fmt::Sprintf("%v %d %T"s, tracker::StateReplicate, tracker::StateSnapshot, tracker::StateProbe));
}

// randomProgress applies n seeded steps to a Progress and prints it after each of the first full.
auto randomProgress(uint64_t seed, int64_t n, int64_t full) -> func<> {
  emit(fmt::Sprint("== random Progress "s, seed));
  auto r = New<rng>(rng{.state = seed});
  auto h = uint64_t{14695981039346656037u};
  auto _eo_call_0 = rng::intn(r, 4);
  auto _eo_call_1 = rng::intn(r, 6);
  auto _eo_call_2 = rng::intn(r, 3);
  auto pr = New<tracker::Progress>(tracker::Progress{
    .Match = uint64_t(_eo_call_0),
    .Inflights = tracker::NewInflights(1 + _eo_call_1, uint64_t(_eo_call_2 * 50)),
  });
  pr->Next = pr->Match + 1;
  auto small = [=]() mutable -> uint64_t {
    if (rng::intn(r, 8) == 0) {
      return uint64_t(rng::intn(r, 1 << 20));
    }
    return pr->Match + uint64_t(rng::intn(r, 12)) - 3;
  };
  for (auto i = int64_t{0}; i < n; i++) {
    auto before = out.Len();
    auto op = rng::intn(r, 16);
    std::string rec;
    if (auto _eo_switch = op; _eo_switch == 0) {
      tracker::Progress::BecomeProbe(pr);
      rec = "BecomeProbe"s;
    } else if (_eo_switch == 1) {
      tracker::Progress::BecomeReplicate(pr);
      rec = "BecomeReplicate"s;
    } else if (_eo_switch == 2) {
      auto s = small();
      tracker::Progress::BecomeSnapshot(pr, s);
      rec = fmt::Sprint("BecomeSnapshot "s, s);
    } else if (_eo_switch == 3 || _eo_switch == 4 || _eo_switch == 5) {
      auto entries = rng::intn(r, 4);
      auto bytes = uint64_t(rng::intn(r, 60));
      rec = fmt::Sprint("SentEntries "s, entries, " "s, bytes);
      co_await attempt(rec, [=]() mutable { tracker::Progress::SentEntries(pr, entries, bytes); });
    } else if (_eo_switch == 6) {
      auto idx = small();
      rec = fmt::Sprint("CanBumpCommit "s, idx, " "s, tracker::Progress::CanBumpCommit(pr, idx));
    } else if (_eo_switch == 7) {
      auto c = small();
      tracker::Progress::SentCommit(pr, c);
      rec = fmt::Sprint("SentCommit "s, c);
    } else if (_eo_switch == 8 || _eo_switch == 9) {
      auto m = small();
      rec = fmt::Sprint("MaybeUpdate "s, m, " "s, tracker::Progress::MaybeUpdate(pr, m));
    } else if (_eo_switch == 10 || _eo_switch == 11) {
      auto rejected = pr->Next - 1;
      if (rng::intn(r, 3) == 0) {
        rejected = small();
      }
      auto hint = small();
      rec =
        fmt::Sprint("MaybeDecrTo "s, rejected, " "s, hint, " "s, tracker::Progress::MaybeDecrTo(pr, rejected, hint));
    } else if (_eo_switch == 12) {
      auto to = small();
      tracker::Inflights::FreeLE(pr->Inflights, to);
      rec = fmt::Sprint("FreeLE "s, to);
    } else if (_eo_switch == 13) {
      auto c = tracker::Inflights::Clone(pr->Inflights);
      tracker::Inflights::FreeLE(c, pr->Next);
      pr->Inflights = c;
      rec = fmt::Sprint("Clone "s, tracker::Inflights::Count(c));
    } else if (_eo_switch == 14) {
      pr->RecentActive = !pr->RecentActive;
      pr->IsLearner = rng::intn(r, 2) == 0;
      rec = "flags"s;
    } else {
      pr->MsgAppFlowPaused = !pr->MsgAppFlowPaused;
      rec = "flip"s;
    }
    auto _eo_call_3 = tracker::Progress::String(pr);
    auto _eo_call_4 = tracker::Progress::IsPaused(pr);
    auto _eo_call_5 = tracker::Inflights::Full(pr->Inflights);
    auto _eo_call_6 = tracker::Inflights::Count(pr->Inflights);
    auto _eo_call_7 = dump(pr);
    rec = fmt::Sprint(i,
      " "s,
      rec,
      " | "s,
      _eo_call_3,
      " | "s,
      _eo_call_4,
      " "s,
      _eo_call_5,
      " "s,
      _eo_call_6,
      " | "s,
      _eo_call_7);
    if (i < full) {
      emit(rec);
    } else {
      // A record of a step past full is only hashed, with any panic it emitted.
      h = fnv(h, eo::substr(out.String(), before));
      h = fnv(h, rec);
      auto s = eo::substr(out.String(), 0, before);
      out.Reset();
      out.WriteString(s);
    }
  }
  emit(fmt::Sprintf("hash %016x"s, h));
}

// randomTracker builds n seeded ProgressTrackers and prints the results of each of the first full.
auto randomTracker(uint64_t seed, int64_t n, int64_t full) -> func<> {
  emit(fmt::Sprint("== random ProgressTracker "s, seed));
  auto r = New<rng>(rng{.state = seed});
  auto h = uint64_t{14695981039346656037u};
  auto subset = [=](bool nilOK) mutable -> map<uint64_t, eo::empty_struct> {
    if (nilOK && rng::intn(r, 4) == 0) {
      return nullptr;
    }
    auto m = map<uint64_t, eo::empty_struct>::of({});
    auto k = rng::intn(r, 6);
    for (auto j = int64_t{0}; j < k; j++) {
      eo::map_entry(m, uint64_t(1 + rng::intn(r, 12))) = eo::empty_struct{};
    }
    return m;
  };
  for (auto i = int64_t{0}; i < n; i++) {
    auto before = out.Len();
    auto _eo_call_0 = rng::intn(r, 5);
    auto _eo_call_1 = rng::intn(r, 1000);
    auto p = tracker::MakeProgressTracker(1 + _eo_call_0, uint64_t(_eo_call_1));
    eo::at(p.Config.Voters, 0) = quorum::MajorityConfig(subset(false));
    eo::at(p.Config.Voters, 1) = quorum::MajorityConfig(subset(true));
    p.Config.Learners = subset(true);
    p.Config.LearnersNext = subset(true);
    p.Config.AutoLeave = rng::intn(r, 2) == 0;
    auto k = rng::intn(r, 14);
    for (auto j = int64_t{0}; j < k; j++) {
      auto id = uint64_t(1 + rng::intn(r, 14));
      auto pr = New<tracker::Progress>(tracker::Progress{
        .Match = uint64_t(rng::intn(r, 20)),
        .RecentActive = rng::intn(r, 3) != 0,
        .Inflights = tracker::NewInflights(2, 0),
        .IsLearner = rng::intn(r, 5) == 0,
      });
      pr->Next = pr->Match + 1 + uint64_t(rng::intn(r, 3));
      eo::map_entry(p.Progress, id) = pr;
    }
    k = rng::intn(r, 10);
    for (auto j = int64_t{0}; j < k; j++) {
      auto _eo_call_2 = rng::intn(r, 14);
      auto _eo_call_3 = rng::intn(r, 2);
      tracker::ProgressTracker::RecordVote(ref(p), uint64_t(1 + _eo_call_2), _eo_call_3 == 0);
    }
    if (rng::intn(r, 6) == 0) {
      tracker::ProgressTracker::ResetVotes(ref(p));
    }
    co_await describe(ref(p));
    if (i >= full) {
      h = fnv(h, eo::substr(out.String(), before));
      auto s = eo::substr(out.String(), 0, before);
      out.Reset();
      out.WriteString(s);
    }
  }
  emit(fmt::Sprintf("hash %016x"s, h));
}

func<> eo_main() {
  testProgress();
  co_await testInflights();
  flush();
  co_await testProgressTracker();
  flush();
  co_await randomProgress(1, 20000, 400);
  co_await randomProgress(2, 20000, 0);
  co_await randomProgress(3, 20000, 0);
  flush();
  co_await randomTracker(1, 3000, 150);
  co_await randomTracker(2, 3000, 0);
  flush();
  os::Exit(0);
  co_return;
}

} // namespace github_com_conr2d_raft_tests_tracker

func<> eo_init() {
  co_await go_etcd_io_raft_v3_quorum::eo_init();
  co_await go_etcd_io_raft_v3_raftpb::eo_init();
  co_await go_etcd_io_raft_v3_tracker::eo_init();
  co_await github_com_conr2d_raft_tests_tracker::eo_init();
}

func<> eo_main() {
  co_await github_com_conr2d_raft_tests_tracker::eo_main();
}
