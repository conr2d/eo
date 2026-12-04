//@L restore_test.go:1
#include "go.etcd.io/raft/v3/confchange/package_test.h"

namespace go_etcd_io_raft_v3_confchange {

// Generate creates a random (valid) ConfState for use with quickcheck.
auto rndConfChange::Generate(
  ptr<rndConfChange> _eo_receiver, ptr<math::rand::Rand> rand, int64_t _eo_arg_1) -> reflect::Value {
  auto conv = [=](slice<int64_t> sl) mutable -> slice<uint64_t> {
    // We want IDs but the incoming slice is zero-indexed, so add one to
    // each.
    auto out = eo::make_slice<uint64_t>(eo::len(sl));
    for (auto i : eo::range(eo::len(sl))) {
      eo::at(out, i) = uint64_t(eo::at(sl, i) + 1);
    }
    return out;
  };
  auto cs = New<pb::ConfState>(pb::ConfState{});
  // NB: never generate the empty ConfState, that one should be unit tested.
  auto nVoters = 1 + math::rand::Rand::Intn(rand, 5);

  auto nLearners = math::rand::Rand::Intn(rand, 5);
  // The number of voters that are in the outgoing config but not in the
  // incoming one. (We'll additionally retain a random number of the
  // incoming voters below).
  auto nRemovedVoters = math::rand::Rand::Intn(rand, 3);

  // Voters, learners, and removed voters must not overlap. A "removed voter"
  // is one that we have in the outgoing config but not the incoming one.
  auto ids = conv(math::rand::Rand::Perm(rand, 2 * (nVoters + nLearners + nRemovedVoters)));

  cs->Voters = eo::subslice(ids, 0, nVoters);
  ids = eo::subslice(ids, nVoters);

  if (nLearners > 0) {
    cs->Learners = eo::subslice(ids, 0, nLearners);
    ids = eo::subslice(ids, nLearners);
  }

  // Roll the dice on how many of the incoming voters we decide were also
  // previously voters.
  //
  // NB: this code avoids creating non-nil empty slices (here and below).
  auto nOutgoingRetainedVoters = math::rand::Rand::Intn(rand, nVoters + 1);
  if (nOutgoingRetainedVoters > 0 || nRemovedVoters > 0) {
    cs->VotersOutgoing = eo::append_slice(slice<uint64_t>{}, eo::subslice(cs->Voters, 0, nOutgoingRetainedVoters));
    cs->VotersOutgoing = eo::append_slice(cs->VotersOutgoing, eo::subslice(ids, 0, nRemovedVoters));
  }
  // Only outgoing voters that are not also incoming voters can be in
  // LearnersNext (they represent demotions).
  if (nRemovedVoters > 0) {
    if (auto nLearnersNext = math::rand::Rand::Intn(rand, nRemovedVoters + 1); nLearnersNext > 0) {
      cs->LearnersNext = eo::subslice(ids, 0, nLearnersNext);
    }
  }

  cs->AutoLeave = New<bool>(eo::len(cs->VotersOutgoing) > 0 && math::rand::Rand::Intn(rand, 2) == 1);
  return reflect::ValueOf(eo::ptr_cast<rndConfChange>(cs));
}

auto TestRestore(ptr<testing::T> t) -> func<> {
  auto cfg = testing::quick::Config{.MaxCount = 1000};

  auto f = [=](ptr<pb::ConfState> cs) mutable -> bool {
    auto chg = Changer{
      .Tracker = tracker::MakeProgressTracker(20, 0),
      .LastIndex = 10,
    };
    auto [cfg, trk, err] = Restore(chg, cs);
    if (!assert::NoError(t, err, nullptr)) {
      return false;
    }
    chg.Tracker.Config = cfg;
    chg.Tracker.Progress = trk;

    for (auto [_eo_range_key, sl] : eo::range(slice<slice<uint64_t>>::of({
           cs->Voters,
           cs->Learners,
           cs->VotersOutgoing,
           cs->LearnersNext,
         }))) {
      slices::Sort(sl);
    }

    auto cs2 = tracker::ProgressTracker::ConfState(ref(chg.Tracker));
    // NB: cs.Equivalent does the same "sorting" dance internally, but let's
    // test it a bit here instead of relying on it.
    if (assert::Equal(t, cs, cs2, nullptr) && assert::NoError(t, pb::ConfState::Equivalent(cs, cs2), nullptr) &&
      assert::NoError(t, pb::ConfState::Equivalent(cs2, cs), nullptr)) {
      return true; // success
    }
    return false;
  };

  auto ids = [=](slice<uint64_t> sl) mutable -> slice<uint64_t> { return sl; };

  // Unit tests.
  auto _eo_call_0 = ids(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = ids(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_2 = ids(slice<uint64_t>::of({4, 5, 6}));
  auto _eo_call_3 = ids(slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_4 = ids(slice<uint64_t>::of({5}));
  auto _eo_call_5 = ids(slice<uint64_t>::of({1, 2, 4, 6}));
  auto _eo_call_6 = ids(slice<uint64_t>::of({4}));
  for (auto [_eo_range_key, cs] : eo::range(slice<ptr<pb::ConfState>>::of({
         New<pb::ConfState>(pb::ConfState{}),
         New<pb::ConfState>(pb::ConfState{.Voters = _eo_call_0}),
         New<pb::ConfState>(pb::ConfState{.Voters = _eo_call_1, .Learners = _eo_call_2}),
         New<pb::ConfState>(pb::ConfState{.Voters = _eo_call_3,
           .Learners = _eo_call_4,
           .VotersOutgoing = _eo_call_5,
           .LearnersNext = _eo_call_6}),
       }))) {
    pb::EnsureConfState(cs);
    if (!f(cs)) {
      testing::T::FailNow(t); // f() already logged a nice t.Error()
    }
  }

  assert::NoError(t,
    testing::quick::Check([=](ptr<rndConfChange> cs) mutable -> bool { return f(eo::ptr_cast<pb::ConfState>(cs)); },
      ref(cfg)),
    nullptr);
  co_return;
}

} // namespace go_etcd_io_raft_v3_confchange
