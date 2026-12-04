// The test of etcd raft's confchange package:
//
//   - confchange/datadriven_test.go, run on the files of confchange/testdata. The test is in
//     package confchange and this program is not, so the names of the package are qualified. The
//     body of its RunTest closure is the function runCmd, which takes the Changer by pointer, and
//     d.ScanArgs(t, ...) panics instead of calling t.Fatalf;
//   - confchange/quick_test.go and confchange/restore_test.go, whose testing/quick inputs come
//     from a seeded generator instead of math/rand, with the same distributions. Each case prints
//     whether the two runs agree, and the first cases print in full and the rest as a hash.
#include "github.com/conr2d/raft/tests/confchange/package.h"

namespace github_com_conr2d_raft_tests_confchange {

// runCmd runs a directive of a test file on c, as the RunTest closure of TestConfChangeDataDriven.
auto runCmd(ptr<confchange::Changer> c, ptr<datadriven::TestData> d) -> std::string {
  std::string _eo_result_0{};
  eo_defer_scope;
  try {
    eo_defer([&] { c->LastIndex++; });
    slice<ptr<pb::ConfChangeSingle>> ccs;
    auto toks = strings::Split(strings::TrimSpace(d->Input), " "s);
    if (eo::at(toks, 0) == ""s) {
      toks = nullptr;
    }
    for (auto [_eo_range_key, tok] : eo::range(toks)) {
      if (eo::len(tok) < 2) {
        _eo_result_0 = fmt::Sprintf("unknown token %s"s, tok);
        eo_defer_run;
        return _eo_result_0;
      }
      auto cc = New<pb::ConfChangeSingle>(pb::ConfChangeSingle{});
      if (auto _eo_switch = eo::at(tok, 0); _eo_switch == 'v') {
        cc->Type = pb::ConfChangeType::Enum(pb::ConfChangeAddNode);
      } else if (_eo_switch == 'l') {
        cc->Type = pb::ConfChangeType::Enum(pb::ConfChangeAddLearnerNode);
      } else if (_eo_switch == 'r') {
        cc->Type = pb::ConfChangeType::Enum(pb::ConfChangeRemoveNode);
      } else if (_eo_switch == 'u') {
        cc->Type = pb::ConfChangeType::Enum(pb::ConfChangeUpdateNode);
      } else {
        _eo_result_0 = fmt::Sprintf("unknown input: %s"s, tok);
        eo_defer_run;
        return _eo_result_0;
      }
      auto [id, err] = strconv::ParseUint(eo::substr(tok, 1), 10, 64);
      if (err != nullptr) {
        _eo_result_0 = err.Error();
        eo_defer_run;
        return _eo_result_0;
      }
      cc->NodeId = New<uint64_t>(id);
      ccs = eo::append(ccs, {cc});
    }

    tracker::Config cfg;
    tracker::ProgressMap trk;
    error err;
    if (auto _eo_switch = d->Cmd; _eo_switch == "simple"s) {
      std::tie(cfg, trk, err) = confchange::Changer::Simple(*c, ccs);
    } else if (_eo_switch == "enter-joint"s) {
      auto autoLeave = New<bool>();
      if (eo::len(d->CmdArgs) > 0) {
        datadriven::TestData::ScanArgs(d, "autoleave"s, slice<any>::of({autoLeave}));
      }
      std::tie(cfg, trk, err) = confchange::Changer::EnterJoint(*c, *autoLeave, ccs);
    } else if (_eo_switch == "leave-joint"s) {
      if (eo::len(ccs) > 0) {
        err = errors::New("this command takes no input"s);
      } else {
        std::tie(cfg, trk, err) = confchange::Changer::LeaveJoint(*c);
      }
    } else {
      _eo_result_0 = "unknown command"s;
      eo_defer_run;
      return _eo_result_0;
    }
    if (err != nullptr) {
      _eo_result_0 = err.Error() + "\n"s;
      eo_defer_run;
      return _eo_result_0;
    }
    c->Tracker.Config = cfg;
    c->Tracker.Progress = trk;
    _eo_result_0 = fmt::Sprintf("%s\n%s"s, c->Tracker.Config, c->Tracker.Progress);
    eo_defer_run;
    return _eo_result_0;
  } catch (...) {
    eo_defer_panic;
  }
  return _eo_result_0;
}

auto testDataDriven() -> func<int64_t> {
  auto mismatches = int64_t{0};
  for (auto [_eo_range_key, name] : eo::range(slice<std::string>::of({
         "joint_autoleave.txt"s,
         "joint_idempotency.txt"s,
         "joint_learners_next.txt"s,
         "joint_safety.txt"s,
         "simple_idempotency.txt"s,
         "simple_promote_demote.txt"s,
         "simple_safety.txt"s,
         "update.txt"s,
         "zero.txt"s,
       }))) {
    auto tr = tracker::MakeProgressTracker(10, 0);
    auto c = New<confchange::Changer>(confchange::Changer{
      .Tracker = tr,
      .LastIndex = 0, // incremented in this test with each cmd
    });
    mismatches += co_await datadriven::RunFile("../../upstream/raft/confchange/testdata/"s + name,
      name,
      [=](ptr<datadriven::TestData> d) mutable -> std::string { return runCmd(c, d); });
  }
  co_return mismatches;
}

auto rng::next(ptr<rng> r) -> uint64_t {
  r->state = r->state * 6364136223846793005 + 1442695040888963407;
  return r->state >> 11;
}

auto rng::intn(ptr<rng> r, int64_t n) -> int64_t {
  return int64_t(rng::next(r) % uint64_t(n));
}

// perm returns a permutation of [0, n), as rand.Perm does.
auto rng::perm(ptr<rng> r, int64_t n) -> slice<int64_t> {
  auto m = eo::make_slice<int64_t>(n);
  for (auto i = int64_t{0}; i < n; i++) {
    auto j = rng::intn(r, i + 1);
    eo::at(m, i) = eo::at(m, j);
    eo::at(m, j) = i;
  }
  return m;
}

// fnv is FNV-1a over the text of a record.
auto fnv(uint64_t h, std::string s) -> uint64_t {
  for (auto i = int64_t{0}; i < eo::len(s); i++) {
    h ^= uint64_t(eo::at(s, i));
    h *= 1099511628211;
  }
  return h;
}

auto genCC(fn<int64_t()> num, fn<uint64_t()> id, fn<pb::ConfChangeType()> typ) -> slice<ptr<pb::ConfChangeSingle>> {
  slice<ptr<pb::ConfChangeSingle>> ccs;
  auto n = num();
  for (auto i = int64_t{0}; i < n; i++) {
    ccs = eo::append(ccs,
      {New<pb::ConfChangeSingle>(
        pb::ConfChangeSingle{.Type = pb::ConfChangeType::Enum(typ()), .NodeId = New<uint64_t>(id())})});
  }
  return ccs;
}

// genConfChanges is confChanges.Generate.
auto genConfChanges(ptr<rng> r) -> slice<ptr<pb::ConfChangeSingle>> {
  auto num = [=]() mutable -> int64_t { return 1 + rng::intn(r, 9); };
  auto id = [=]() mutable -> uint64_t {
    // Note that num() >= 1, so we're never returning 1 from this method,
    // meaning that we'll never touch NodeId one, which is special to avoid
    // voterless configs altogether in this test.
    return 1 + uint64_t(num());
  };
  auto typ = [=]() mutable -> pb::ConfChangeType {
    return pb::ConfChangeType(rng::intn(r, eo::len(pb::ConfChangeType_name)));
  };
  return genCC(num, id, typ);
}

// genInitialChanges is initialChanges.Generate.
auto genInitialChanges(ptr<rng> r) -> slice<ptr<pb::ConfChangeSingle>> {
  auto num = [=]() mutable -> int64_t { return 1 + rng::intn(r, 5); };
  auto id = [=]() mutable -> uint64_t { return uint64_t(num()); };
  auto typ = [=]() mutable -> pb::ConfChangeType { return pb::ConfChangeAddNode; };
  // NodeId one is special - it's in the initial config and will be a voter
  // always (this is to avoid uninteresting edge cases where the simple conf
  // changes can't easily make progress).
  auto _eo_call_0 = pb::ConfChangeType::Enum(pb::ConfChangeAddNode);
  auto _eo_call_1 = genCC(num, id, typ);
  auto ccs = eo::append_slice(slice<ptr<pb::ConfChangeSingle>>::of({New<pb::ConfChangeSingle>(
                                pb::ConfChangeSingle{.Type = _eo_call_0, .NodeId = New<uint64_t>(uint64_t{1})})}),
    _eo_call_1);
  return ccs;
}

// state prints a Changer's config and progress map, as the test's assert.Equal compares them.
auto state(ptr<confchange::Changer> c) -> std::string {
  return fmt::Sprintf("%s\n%s"s, c->Tracker.Config, c->Tracker.Progress);
}

// show prints a config and a progress map.
auto show(tracker::Config cfg, tracker::ProgressMap trk) -> std::string {
  return fmt::Sprintf("%s\n%s"s, cfg, trk);
}

auto runWithSimple(ptr<confchange::Changer> c, slice<ptr<pb::ConfChangeSingle>> ccs) -> error {
  for (auto [_eo_range_key, cc] : eo::range(ccs)) {
    auto [cfg, trk, err] = confchange::Changer::Simple(*c, slice<ptr<pb::ConfChangeSingle>>::of({cc}));
    if (err != nullptr) {
      return err;
    }
    c->Tracker.Config = cfg;
    c->Tracker.Progress = trk;
  }
  return nullptr;
}

auto runWithJoint(ptr<confchange::Changer> c, slice<ptr<pb::ConfChangeSingle>> ccs) -> error {
  auto [cfg, trk, err] = confchange::Changer::EnterJoint(*c, false /* autoLeave */, ccs);
  if (err != nullptr) {
    return err;
  }
  // Also do this with autoLeave on, just to check that we'd get the same
  // result.
  tracker::Config cfg2a{};
  tracker::ProgressMap trk2a{};
  std::tie(cfg2a, trk2a, err) = confchange::Changer::EnterJoint(*c, true /* autoLeave */, ccs);
  if (err != nullptr) {
    return err;
  }
  cfg2a.AutoLeave = false;
  auto _eo_call_0 = show(cfg, trk);
  auto _eo_call_1 = show(cfg2a, trk2a);
  if (_eo_call_0 != _eo_call_1) {
    return fmt::Errorf("autoLeave differs: %s %s, %s %s"s, cfg, trk, cfg2a, trk2a);
  }
  c->Tracker.Config = cfg;
  c->Tracker.Progress = trk;
  tracker::Config cfg2b{};
  tracker::ProgressMap trk2b{};
  std::tie(cfg2b, trk2b, err) = confchange::Changer::LeaveJoint(*c);
  if (err != nullptr) {
    return err;
  }
  // Reset back to the main branch with autoLeave=false.
  c->Tracker.Config = cfg;
  c->Tracker.Progress = trk;
  std::tie(cfg, trk, err) = confchange::Changer::LeaveJoint(*c);
  if (err != nullptr) {
    return err;
  }
  auto _eo_call_2 = show(cfg, trk);
  auto _eo_call_3 = show(cfg2b, trk2b);
  if (_eo_call_2 != _eo_call_3) {
    return fmt::Errorf("LeaveJoint differs: %s %s, %s %s"s, cfg, trk, cfg2b, trk2b);
  }
  c->Tracker.Config = cfg;
  c->Tracker.Progress = trk;
  return nullptr;
}

auto wrapper(fn<error(ptr<confchange::Changer>, slice<ptr<pb::ConfChangeSingle>>)> invoke,
  slice<ptr<pb::ConfChangeSingle>> setup,
  slice<ptr<pb::ConfChangeSingle>> ccs) -> std::tuple<ptr<confchange::Changer>, error> {
  auto tr = tracker::MakeProgressTracker(10, 0);
  auto c = New<confchange::Changer>(confchange::Changer{
    .Tracker = tr,
    .LastIndex = 10,
  });
  if (auto err = runWithSimple(c, setup); err != nullptr) {
    return {nullptr, err};
  }
  auto err = invoke(c, ccs);
  return {c, err};
}

// testQuick is TestConfChangeQuick: simple and joint config changes arrive at the same result.
void testQuick(uint64_t seed, int64_t n, int64_t full) {
  fmt::Println("== TestConfChangeQuick"s, seed);
  auto r = New<rng>(rng{.state = seed});
  auto h = uint64_t{14695981039346656037u};
  for (auto i = int64_t{0}; i < n; i++) {
    auto setup = genInitialChanges(r);
    auto ccs = genConfChanges(r);
    auto [c1, err1] = wrapper(runWithSimple, setup, ccs);
    auto [c2, err2] = wrapper(runWithJoint, setup, ccs);
    std::string rec;
    if (err1 != nullptr || err2 != nullptr) {
      rec = fmt::Sprintf("%d errors: %v %v"s, i, err1, err2);
    } else {
      auto s1 = state(c1);
      auto s2 = state(c2);
      auto _eo_call_0 = confchange::Describe(setup);
      auto _eo_call_1 = confchange::Describe(ccs);
      rec = fmt::Sprintf("%d equal=%v\ninitial setup: %s\nchanges: %s\n%s"s, i, s1 == s2, _eo_call_0, _eo_call_1, s1);
      if (s1 != s2) {
        rec += "joint:\n"s + s2;
      }
    }
    if (i < full) {
      fmt::Println(rec);
    } else {
      h = fnv(h, rec);
    }
  }
  fmt::Printf("hash %016x\n"s, h);
}

// genConfState is rndConfChange.Generate.
auto genConfState(ptr<rng> r) -> ptr<pb::ConfState> {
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
  auto nVoters = 1 + rng::intn(r, 5);

  auto nLearners = rng::intn(r, 5);
  // The number of voters that are in the outgoing config but not in the
  // incoming one. (We'll additionally retain a random number of the
  // incoming voters below).
  auto nRemovedVoters = rng::intn(r, 3);

  // Voters, learners, and removed voters must not overlap. A "removed voter"
  // is one that we have in the outgoing config but not the incoming one.
  auto ids = conv(rng::perm(r, 2 * (nVoters + nLearners + nRemovedVoters)));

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
  auto nOutgoingRetainedVoters = rng::intn(r, nVoters + 1);
  if (nOutgoingRetainedVoters > 0 || nRemovedVoters > 0) {
    cs->VotersOutgoing = eo::append_slice(slice<uint64_t>{}, eo::subslice(cs->Voters, 0, nOutgoingRetainedVoters));
    cs->VotersOutgoing = eo::append_slice(cs->VotersOutgoing, eo::subslice(ids, 0, nRemovedVoters));
  }
  // Only outgoing voters that are not also incoming voters can be in
  // LearnersNext (they represent demotions).
  if (nRemovedVoters > 0) {
    if (auto nLearnersNext = rng::intn(r, nRemovedVoters + 1); nLearnersNext > 0) {
      cs->LearnersNext = eo::subslice(ids, 0, nLearnersNext);
    }
  }

  cs->AutoLeave = New<bool>(eo::len(cs->VotersOutgoing) > 0 && rng::intn(r, 2) == 1);
  return cs;
}

auto printConfState(ptr<pb::ConfState> cs) -> std::string {
  return fmt::Sprintf("voters=%v learners=%v outgoing=%v learners_next=%v autoleave=%v nil=%v,%v,%v,%v,%v"s,
    cs->Voters,
    cs->Learners,
    cs->VotersOutgoing,
    cs->LearnersNext,
    pb::ConfState::GetAutoLeave(cs),
    cs->Voters == nullptr,
    cs->Learners == nullptr,
    cs->VotersOutgoing == nullptr,
    cs->LearnersNext == nullptr,
    cs->AutoLeave == nullptr);
}

// restore is the function f of TestRestore. It returns the record of a case.
auto restore(ptr<pb::ConfState> cs) -> std::string {
  auto chg = confchange::Changer{
    .Tracker = tracker::MakeProgressTracker(20, 0),
    .LastIndex = 10,
  };
  auto in = printConfState(cs);
  auto [cfg, trk, err] = confchange::Restore(chg, cs);
  if (err != nullptr) {
    return fmt::Sprintf("%s\nerror: %v"s, in, err);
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
  auto _eo_call_0 = printConfState(cs2);
  auto _eo_call_1 = printConfState(cs);
  auto _eo_call_2 = printConfState(cs2);
  auto _eo_call_3 = pb::ConfState::Equivalent(cs, cs2);
  auto _eo_call_4 = pb::ConfState::Equivalent(cs2, cs);
  return fmt::Sprintf("%s\n%s\n%s\n%sequal=%v equivalent=%v,%v"s,
    in,
    _eo_call_0,
    chg.Tracker.Config,
    chg.Tracker.Progress,
    _eo_call_1 == _eo_call_2,
    _eo_call_3,
    _eo_call_4);
}

auto ids(slice<uint64_t> sl) -> slice<uint64_t> {
  return sl;
}

// testRestore is TestRestore.
void testRestore(uint64_t seed, int64_t n, int64_t full) {
  fmt::Println("== TestRestore"s, seed);
  if (seed == 1) {
    // Unit tests.
    for (auto [_eo_range_key, cs] : eo::range(slice<ptr<pb::ConfState>>::of({
           New<pb::ConfState>(pb::ConfState{}),
           New<pb::ConfState>(pb::ConfState{.Voters = ids(slice<uint64_t>::of({1, 2, 3}))}),
           New<pb::ConfState>(pb::ConfState{.Voters = ids(slice<uint64_t>::of({1, 2, 3})),
             .Learners = ids(slice<uint64_t>::of({4, 5, 6}))}),
           New<pb::ConfState>(pb::ConfState{
             .Voters = ids(slice<uint64_t>::of({1, 2, 3})),
             .Learners = ids(slice<uint64_t>::of({5})),
             .VotersOutgoing = ids(slice<uint64_t>::of({1, 2, 4, 6})),
             .LearnersNext = ids(slice<uint64_t>::of({4})),
           }),
           // A learner without voters fails, and so does Restore.
           New<pb::ConfState>(pb::ConfState{.Learners = ids(slice<uint64_t>::of({1}))}),
         }))) {
      pb::EnsureConfState(cs);
      fmt::Println(restore(cs));
    }
  }
  auto r = New<rng>(rng{.state = seed});
  auto h = uint64_t{14695981039346656037u};
  for (auto i = int64_t{0}; i < n; i++) {
    auto rec = fmt::Sprint(i, " "s, restore(genConfState(r)));
    if (i < full) {
      fmt::Println(rec);
    } else {
      h = fnv(h, rec);
    }
  }
  fmt::Printf("hash %016x\n"s, h);
}

// set returns a set of IDs.
auto set(slice<uint64_t> ids) -> map<uint64_t, eo::empty_struct> {
  auto m = map<uint64_t, eo::empty_struct>::of({});
  for (auto [_eo_range_key, id] : eo::range(ids)) {
    eo::map_entry(m, id) = eo::empty_struct{};
  }
  return m;
}

// progress returns a progress map with the given voters and learners.
auto progress(slice<uint64_t> voters, slice<uint64_t> learners) -> tracker::ProgressMap {
  auto m = tracker::ProgressMap(map<uint64_t, ptr<tracker::Progress>>::of({}));
  for (auto [_eo_range_key, id] : eo::range(voters)) {
    eo::map_entry(m, id) = New<tracker::Progress>(tracker::Progress{});
  }
  for (auto [_eo_range_key, id] : eo::range(learners)) {
    eo::map_entry(m, id) = New<tracker::Progress>(tracker::Progress{.IsLearner = true});
  }
  return m;
}

// checkTracker prints the error of a change on a Changer whose tracker has the given config and
// progress, which is the error of checkInvariants on them.
void checkTracker(int64_t i, tracker::Config cfg, tracker::ProgressMap trk) {
  auto c =
    New<confchange::Changer>(confchange::Changer{.Tracker = tracker::MakeProgressTracker(10, 0), .LastIndex = 10});
  c->Tracker.Config = cfg;
  c->Tracker.Progress = trk;
  auto err = std::get<2>(confchange::Changer::Simple(*c, nullptr));
  fmt::Println(i, err);
}

// testInvariants checks that a Changer rejects a tracker whose config and progress disagree.
void testInvariants() {
  fmt::Println("== checkInvariants"s);
  checkTracker(0,
    tracker::Config{
      .Voters = quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{set(slice<uint64_t>::of({1}))})},
    progress(nullptr, nullptr));
  checkTracker(1,
    tracker::Config{.Voters = quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{set(slice<uint64_t>::of({1})),
                      set(slice<uint64_t>::of({2}))}),
      .Learners = set(slice<uint64_t>::of({2}))},
    progress(slice<uint64_t>::of({1}), slice<uint64_t>::of({2})));
  checkTracker(2,
    tracker::Config{.Voters =
                      quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{set(slice<uint64_t>::of({1, 2}))}),
      .Learners = set(slice<uint64_t>::of({2}))},
    progress(slice<uint64_t>::of({1}), slice<uint64_t>::of({2})));
  checkTracker(3,
    tracker::Config{.Voters = quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{set(slice<uint64_t>::of({1}))}),
      .Learners = set(slice<uint64_t>::of({2}))},
    progress(slice<uint64_t>::of({1, 2}), nullptr));
  checkTracker(4,
    tracker::Config{.Voters = quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{set(slice<uint64_t>::of({1})),
                      set(slice<uint64_t>::of({1}))}),
      .LearnersNext = set(slice<uint64_t>::of({2}))},
    progress(slice<uint64_t>::of({1, 2}), nullptr));
  checkTracker(5,
    tracker::Config{.Voters = quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{set(slice<uint64_t>::of({1})),
                      set(slice<uint64_t>::of({1, 2}))}),
      .LearnersNext = set(slice<uint64_t>::of({2}))},
    progress(slice<uint64_t>::of({1}), slice<uint64_t>::of({2})));
  checkTracker(6,
    tracker::Config{.Voters = quorum::JointConfig(
                      std::array<quorum::MajorityConfig, 2>{set(slice<uint64_t>::of({1})), set(nullptr)})},
    progress(slice<uint64_t>::of({1}), nullptr));
  checkTracker(7,
    tracker::Config{.Voters = quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{set(slice<uint64_t>::of({1}))}),
      .LearnersNext = set(nullptr)},
    progress(slice<uint64_t>::of({1}), nullptr));
  checkTracker(8,
    tracker::Config{.Voters = quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{set(slice<uint64_t>::of({1}))}),
      .AutoLeave = true},
    progress(slice<uint64_t>::of({1}), nullptr));
  checkTracker(9,
    tracker::Config{.Voters = quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{set(slice<uint64_t>::of({1}))}),
      .Learners = set(slice<uint64_t>::of({2}))},
    progress(slice<uint64_t>::of({1}), slice<uint64_t>::of({2})));
}

func<> eo_main() {
  auto mismatches = co_await testDataDriven();
  fmt::Println("mismatches:"s, mismatches);
  testQuick(1, 1000, 5);
  testQuick(2, 3000, 0);
  testRestore(1, 1000, 20);
  testRestore(2, 3000, 0);
  testInvariants();
  if (mismatches != 0) {
    os::Exit(1);
  }
  co_return;
}

} // namespace github_com_conr2d_raft_tests_confchange

func<> eo_init() {
  co_await github_com_conr2d_raft_tests_datadriven::eo_init();
  co_await go_etcd_io_raft_v3_quorum::eo_init();
  co_await go_etcd_io_raft_v3_raftpb::eo_init();
  co_await go_etcd_io_raft_v3_tracker::eo_init();
  co_await go_etcd_io_raft_v3_confchange::eo_init();
  co_await github_com_conr2d_raft_tests_confchange::eo_init();
}

func<> eo_main() {
  co_await github_com_conr2d_raft_tests_confchange::eo_main();
}
