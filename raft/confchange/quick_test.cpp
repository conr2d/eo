//@L quick_test.go:1
#include "go.etcd.io/raft/v3/confchange/package_test.h"

namespace go_etcd_io_raft_v3_confchange {

// TestConfChangeQuick uses quickcheck to verify that simple and joint config
// changes arrive at the same result.
auto TestConfChangeQuick(ptr<testing::T> t) -> func<> {
  auto cfg = New<testing::quick::Config>(testing::quick::Config{
    .MaxCount = 1000,
  });

  // Log the first couple of runs to give some indication of things working
  // as intended.
  static constexpr int64_t infoCount = 5;

  auto runWithJoint = [=](ptr<Changer> c, slice<ptr<pb::ConfChangeSingle>> ccs) mutable -> error {
    auto [cfg, trk, err] = Changer::EnterJoint(*c, false /* autoLeave */, ccs);
    if (err != nullptr) {
      return err;
    }
    // Also do this with autoLeave on, just to check that we'd get the same
    // result.
    tracker::Config cfg2a{};
    tracker::ProgressMap trk2a{};
    std::tie(cfg2a, trk2a, err) = Changer::EnterJoint(*c, true /* autoLeave */, ccs);
    if (err != nullptr) {
      return err;
    }
    cfg2a.AutoLeave = false;
    assert::Equal(t, cfg, cfg2a, nullptr);
    assert::Equal(t, trk, trk2a, nullptr);
    c->Tracker.Config = cfg;
    c->Tracker.Progress = trk;
    tracker::Config cfg2b{};
    tracker::ProgressMap trk2b{};
    std::tie(cfg2b, trk2b, err) = Changer::LeaveJoint(*c);
    if (err != nullptr) {
      return err;
    }
    // Reset back to the main branch with autoLeave=false.
    c->Tracker.Config = cfg;
    c->Tracker.Progress = trk;
    std::tie(cfg, trk, err) = Changer::LeaveJoint(*c);
    if (err != nullptr) {
      return err;
    }
    assert::Equal(t, cfg, cfg2b, nullptr);
    assert::Equal(t, trk, trk2b, nullptr);
    c->Tracker.Config = cfg;
    c->Tracker.Progress = trk;
    return nullptr;
  };

  auto runWithSimple = [=](ptr<Changer> c, slice<ptr<pb::ConfChangeSingle>> ccs) mutable -> error {
    for (auto [_eo_range_key, cc] : eo::range(ccs)) {
      auto [cfg, trk, err] = Changer::Simple(*c, slice<ptr<pb::ConfChangeSingle>>::of({cc}));
      if (err != nullptr) {
        return err;
      }
      std::tie(c->Tracker.Config, c->Tracker.Progress) = std::tuple<tracker::Config, tracker::ProgressMap>{cfg, trk};
    }
    return nullptr;
  };

  struct testFunc : eo::defined<testFunc, fn<error(ptr<Changer>, slice<ptr<pb::ConfChangeSingle>>)>> {
    using defined::defined;
    static constexpr auto _eo_name() -> std::string_view {
      return "confchange.testFunc";
    }
  };

  auto wrapper = [=](testFunc invoke) mutable -> fn<std::tuple<ptr<Changer>, error>(initialChanges, confChanges)> {
    return [=](initialChanges setup, confChanges ccs) mutable -> std::tuple<ptr<Changer>, error> {
      auto tr = tracker::MakeProgressTracker(10, 0);
      auto c = New<Changer>(Changer{
        .Tracker = tr,
        .LastIndex = 10,
      });

      if (auto err = runWithSimple(c, setup); err != nullptr) {
        return {nullptr, err};
      }

      auto err = invoke(c, ccs);
      return {c, err};
    };
  };

  auto n = New<int64_t>();
  auto f1 = [=](initialChanges setup, confChanges ccs) mutable -> ptr<Changer> {
    auto [c, err] = wrapper(runWithSimple)(setup, ccs);
    require::NoError(t, err, nullptr);
    if (*n < infoCount) {
      auto _eo_call_0 = Describe(setup);
      testing::T::Log(t, slice<any>::of({"initial setup:"s, _eo_call_0}));
      auto _eo_call_1 = Describe(ccs);
      testing::T::Log(t, slice<any>::of({"changes:"s, _eo_call_1}));
      testing::T::Log(t, slice<any>::of({c->Tracker.Config}));
      testing::T::Log(t, slice<any>::of({c->Tracker.Progress}));
    }
    (*n)++;
    return c;
  };
  auto f2 = [=](initialChanges setup, confChanges ccs) mutable -> ptr<Changer> {
    auto [c, err] = wrapper(runWithJoint)(setup, ccs);
    require::NoError(t, err, nullptr);
    return c;
  };
  auto err = testing::quick::CheckEqual(f1, f2, cfg);
  if (err == nullptr) {
    co_return;
  }
  auto [cErr, ok] = eo::type_assert_ok<ptr<testing::quick::CheckEqualError>>(err);
  require::True(t, ok, slice<any>::of({err}));

  auto _eo_call_2 = Describe(eo::type_assert<slice<ptr<pb::ConfChangeSingle>>>(eo::at(cErr->CheckError.In, 0)));
  testing::T::Error(t, slice<any>::of({"setup:"s, _eo_call_2}));
  auto _eo_call_3 = Describe(eo::type_assert<slice<ptr<pb::ConfChangeSingle>>>(eo::at(cErr->CheckError.In, 1)));
  testing::T::Error(t, slice<any>::of({"ccs:"s, _eo_call_3}));
  testing::T::Errorf(t, "out1: %+v\nout2: %+v"s, slice<any>::of({cErr->Out1, cErr->Out2}));
  co_return;
}

auto genCC(fn<int64_t()> num, fn<uint64_t()> id, fn<pb::ConfChangeType()> typ) -> slice<ptr<pb::ConfChangeSingle>> {
  slice<ptr<pb::ConfChangeSingle>> ccs;
  auto n = num();
  for (auto i = int64_t{0}; i < n; i++) {
    auto _eo_call_0 = typ();
    auto _eo_call_1 = pb::ConfChangeType::Enum(_eo_call_0);
    auto _eo_call_2 = id();
    ccs = eo::append(ccs,
      {New<pb::ConfChangeSingle>(pb::ConfChangeSingle{.Type = _eo_call_1, .NodeId = New<uint64_t>(_eo_call_2)})});
  }
  return ccs;
}

auto confChanges::Generate(confChanges _eo_receiver, ptr<math::rand::Rand> rand, int64_t _eo_arg_1) -> reflect::Value {
  auto num = [=]() mutable -> int64_t { return 1 + math::rand::Rand::Intn(rand, 9); };
  auto id = [=]() mutable -> uint64_t {
    // Note that num() >= 1, so we're never returning 1 from this method,
    // meaning that we'll never touch NodeId one, which is special to avoid
    // voterless configs altogether in this test.
    return 1 + uint64_t(num());
  };
  auto typ = [=]() mutable -> pb::ConfChangeType {
    return pb::ConfChangeType(math::rand::Rand::Intn(rand, eo::len(pb::ConfChangeType_name)));
  };
  return reflect::ValueOf(genCC(num, id, typ));
}

auto initialChanges::Generate(
  initialChanges _eo_receiver, ptr<math::rand::Rand> rand, int64_t _eo_arg_1) -> reflect::Value {
  auto num = [=]() mutable -> int64_t { return 1 + math::rand::Rand::Intn(rand, 5); };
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
  return reflect::ValueOf(ccs);
}

} // namespace go_etcd_io_raft_v3_confchange
