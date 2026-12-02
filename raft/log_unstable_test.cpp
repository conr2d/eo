//@L log_unstable_test.go:1
#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

auto TestUnstableMaybeFirstIndex(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> entries{};
    uint64_t offset{};
    ptr<pb::Snapshot> snap{};

    bool wok{};
    uint64_t windex{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_1 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto tests = slice<_eo_struct_0>::of({
    // no snapshot
    _eo_struct_0{
      _eo_call_0,
      5,
      nullptr,
      false,
      0,
    },
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({}),
      0,
      nullptr,
      false,
      0,
    },
    // has snapshot
    _eo_struct_0{
      _eo_call_1,
      5,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      true,
      5,
    },
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({}),
      5,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      true,
      5,
    },
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto u = unstable{
        .snapshot = tt.snap,
        .entries = tt.entries,
        .offset = tt.offset,
        .logger = raftLogger,
      };
      auto [index, ok] = unstable::maybeFirstIndex(ref(u));
      require::Equal(t, tt.wok, ok, nullptr);
      require::Equal(t, tt.windex, index, nullptr);
      co_return;
    });
  }
}

auto TestMaybeLastIndex(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> entries{};
    uint64_t offset{};
    ptr<pb::Snapshot> snap{};

    bool wok{};
    uint64_t windex{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_1 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto tests = slice<_eo_struct_0>::of({
    // last in entries
    _eo_struct_0{
      _eo_call_0,
      5,
      nullptr,
      true,
      5,
    },
    _eo_struct_0{
      _eo_call_1,
      5,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      true,
      5,
    },
    // last in snapshot
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({}),
      5,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      true,
      4,
    },
    // empty unstable
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({}),
      0,
      nullptr,
      false,
      0,
    },
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto u = unstable{
        .snapshot = tt.snap,
        .entries = tt.entries,
        .offset = tt.offset,
        .logger = raftLogger,
      };
      auto [index, ok] = unstable::maybeLastIndex(ref(u));
      require::Equal(t, tt.wok, ok, nullptr);
      require::Equal(t, tt.windex, index, nullptr);
      co_return;
    });
  }
}

auto TestUnstableMaybeTerm(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> entries{};
    uint64_t offset{};
    ptr<pb::Snapshot> snap{};
    uint64_t index{};

    bool wok{};
    uint64_t wterm{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_1 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_2 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_3 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_4 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_5 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_6 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto tests = slice<_eo_struct_0>::of({
    // term from entries
    _eo_struct_0{
      _eo_call_0,
      5,
      nullptr,
      5,
      true,
      1,
    },
    _eo_struct_0{
      _eo_call_1,
      5,
      nullptr,
      6,
      false,
      0,
    },
    _eo_struct_0{
      _eo_call_2,
      5,
      nullptr,
      4,
      false,
      0,
    },
    _eo_struct_0{
      _eo_call_3,
      5,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      5,
      true,
      1,
    },
    _eo_struct_0{
      _eo_call_4,
      5,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      6,
      false,
      0,
    },
    // term from snapshot
    _eo_struct_0{
      _eo_call_5,
      5,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      4,
      true,
      1,
    },
    _eo_struct_0{
      _eo_call_6,
      5,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      3,
      false,
      0,
    },
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({}),
      5,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      5,
      false,
      0,
    },
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({}),
      5,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      4,
      true,
      1,
    },
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({}),
      0,
      nullptr,
      5,
      false,
      0,
    },
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto u = unstable{
        .snapshot = tt.snap,
        .entries = tt.entries,
        .offset = tt.offset,
        .logger = raftLogger,
      };
      auto [term, ok] = unstable::maybeTerm(ref(u), tt.index);
      require::Equal(t, tt.wok, ok, nullptr);
      require::Equal(t, tt.wterm, term, nullptr);
      co_return;
    });
  }
}

auto TestUnstableRestore(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto u = unstable{
    .snapshot = New<pb::Snapshot>(
      pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                     pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
    .entries = _eo_call_0,
    .offset = 5,
    .snapshotInProgress = true,
    .offsetInProgress = 6,
    .logger = raftLogger,
  };
  auto s = New<pb::Snapshot>(
    pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                   pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{6}), .Term = New<uint64_t>(uint64_t{2})})});
  unstable::restore(ref(u), s);

  require::Equal(t, pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(s)) + 1, u.offset, nullptr);
  require::Equal(t, pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(s)) + 1, u.offsetInProgress, nullptr);
  require::Zero(t, eo::len(u.entries), nullptr);
  require::Equal(t, s, u.snapshot, nullptr);
  require::False(t, u.snapshotInProgress, nullptr);
  co_return;
}

auto TestUnstableNextEntries(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> entries{};
    uint64_t offset{};
    uint64_t offsetInProgress{};

    slice<ptr<pb::Entry>> wentries{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_1 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_2 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_3 = index::terms(index{6}, slice<uint64_t>::of({1}));
  auto _eo_call_4 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto tests = slice<_eo_struct_0>::of({
    // nothing in progress
    _eo_struct_0{
      _eo_call_0,
      5,
      5,
      _eo_call_1,
    },
    // partially in progress
    _eo_struct_0{
      _eo_call_2,
      5,
      6,
      _eo_call_3,
    },
    // everything in progress
    _eo_struct_0{
      _eo_call_4,
      5,
      7,
      nullptr, // nil, not empty slice
    },
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto u = unstable{
        .entries = tt.entries,
        .offset = tt.offset,
        .offsetInProgress = tt.offsetInProgress,
        .logger = raftLogger,
      };
      auto res = unstable::nextEntries(ref(u));
      require::Equal(t, tt.wentries, res, nullptr);
      co_return;
    });
  }
}

auto TestUnstableNextSnapshot(ptr<testing::T> t) -> func<> {
  auto s = New<pb::Snapshot>(
    pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                   pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})});
  struct _eo_struct_0 {
    ptr<pb::Snapshot> snapshot{};
    bool snapshotInProgress{};

    ptr<pb::Snapshot> wsnapshot{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    // snapshot not unstable
    _eo_struct_0{
      nullptr,
      false,
      nullptr,
    },
    // snapshot not in progress
    _eo_struct_0{
      s,
      false,
      s,
    },
    // snapshot in progress
    _eo_struct_0{
      s,
      true,
      nullptr,
    },
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto u = unstable{
        .snapshot = tt.snapshot,
        .snapshotInProgress = tt.snapshotInProgress,
      };
      auto res = unstable::nextSnapshot(ref(u));
      require::Equal(t, tt.wsnapshot, res, nullptr);
      co_return;
    });
  }
}

auto TestUnstableAcceptInProgress(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> entries{};
    ptr<pb::Snapshot> snapshot{};
    uint64_t offsetInProgress{};
    bool snapshotInProgress{};

    uint64_t woffsetInProgress{};
    bool wsnapshotInProgress{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_1 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_2 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_3 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_4 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_5 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_6 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_7 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_8 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_9 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_10 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_11 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({}),
      nullptr,
      5, // no entries
      false, // snapshot not already in progress
      5,
      false,
    },
    _eo_struct_0{
      _eo_call_0,
      nullptr,
      5, // entries not in progress
      false, // snapshot not already in progress
      6,
      false,
    },
    _eo_struct_0{
      _eo_call_1,
      nullptr,
      5, // entries not in progress
      false, // snapshot not already in progress
      7,
      false,
    },
    _eo_struct_0{
      _eo_call_2,
      nullptr,
      6, // in-progress to the first entry
      false, // snapshot not already in progress
      7,
      false,
    },
    _eo_struct_0{
      _eo_call_3,
      nullptr,
      7, // in-progress to the second entry
      false, // snapshot not already in progress
      7,
      false,
    },
    // with snapshot
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({}),
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      5, // no entries
      false, // snapshot not already in progress
      5,
      true,
    },
    _eo_struct_0{
      _eo_call_4,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      5, // entries not in progress
      false, // snapshot not already in progress
      6,
      true,
    },
    _eo_struct_0{
      _eo_call_5,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      5, // entries not in progress
      false, // snapshot not already in progress
      7,
      true,
    },
    _eo_struct_0{
      _eo_call_6,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      6, // in-progress to the first entry
      false, // snapshot not already in progress
      7,
      true,
    },
    _eo_struct_0{
      _eo_call_7,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      7, // in-progress to the second entry
      false, // snapshot not already in progress
      7,
      true,
    },
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({}),
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      5, // entries not in progress
      true, // snapshot already in progress
      5,
      true,
    },
    _eo_struct_0{
      _eo_call_8,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      5, // entries not in progress
      true, // snapshot already in progress
      6,
      true,
    },
    _eo_struct_0{
      _eo_call_9,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      5, // entries not in progress
      true, // snapshot already in progress
      7,
      true,
    },
    _eo_struct_0{
      _eo_call_10,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      6, // in-progress to the first entry
      true, // snapshot already in progress
      7,
      true,
    },
    _eo_struct_0{
      _eo_call_11,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      7, // in-progress to the second entry
      true, // snapshot already in progress
      7,
      true,
    },
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto u = unstable{
        .snapshot = tt.snapshot,
        .entries = tt.entries,
        .snapshotInProgress = tt.snapshotInProgress,
        .offsetInProgress = tt.offsetInProgress,
      };
      unstable::acceptInProgress(ref(u));
      require::Equal(t, tt.woffsetInProgress, u.offsetInProgress, nullptr);
      require::Equal(t, tt.wsnapshotInProgress, u.snapshotInProgress, nullptr);
      co_return;
    });
  }
}

auto TestUnstableStableTo(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> entries{};
    uint64_t offset{};
    uint64_t offsetInProgress{};
    ptr<pb::Snapshot> snap{};
    uint64_t index{}, term{};

    uint64_t woffset{};
    uint64_t woffsetInProgress{};
    int64_t wlen{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_1 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_2 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_3 = index::terms(index{6}, slice<uint64_t>::of({2}));
  auto _eo_call_4 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_5 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_6 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_7 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_8 = index::terms(index{5}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_9 = index::terms(index{6}, slice<uint64_t>::of({2}));
  auto _eo_call_10 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_11 = index::terms(index{5}, slice<uint64_t>::of({2}));
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{
      slice<ptr<pb::Entry>>::of({}),
      0,
      0,
      nullptr,
      5,
      1,
      0,
      0,
      0,
    },
    _eo_struct_0{
      _eo_call_0,
      5,
      6,
      nullptr,
      5,
      1, // stable to the first entry
      6,
      6,
      0,
    },
    _eo_struct_0{
      _eo_call_1,
      5,
      6,
      nullptr,
      5,
      1, // stable to the first entry
      6,
      6,
      1,
    },
    _eo_struct_0{
      _eo_call_2,
      5,
      7,
      nullptr,
      5,
      1, // stable to the first entry and in-progress ahead
      6,
      7,
      1,
    },
    _eo_struct_0{
      _eo_call_3,
      6,
      7,
      nullptr,
      6,
      1, // stable to the first entry and term mismatch
      6,
      7,
      1,
    },
    _eo_struct_0{
      _eo_call_4,
      5,
      6,
      nullptr,
      4,
      1, // stable to old entry
      5,
      6,
      1,
    },
    _eo_struct_0{
      _eo_call_5,
      5,
      6,
      nullptr,
      4,
      2, // stable to old entry
      5,
      6,
      1,
    },
    // with snapshot
    _eo_struct_0{
      _eo_call_6,
      5,
      6,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      5,
      1, // stable to the first entry
      6,
      6,
      0,
    },
    _eo_struct_0{
      _eo_call_7,
      5,
      6,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      5,
      1, // stable to the first entry
      6,
      6,
      1,
    },
    _eo_struct_0{
      _eo_call_8,
      5,
      7,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      5,
      1, // stable to the first entry and in-progress ahead
      6,
      7,
      1,
    },
    _eo_struct_0{
      _eo_call_9,
      6,
      7,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{5}), .Term = New<uint64_t>(uint64_t{1})})}),
      6,
      1, // stable to the first entry and term mismatch
      6,
      7,
      1,
    },
    _eo_struct_0{
      _eo_call_10,
      5,
      6,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{1})})}),
      4,
      1, // stable to snapshot
      5,
      6,
      1,
    },
    _eo_struct_0{
      _eo_call_11,
      5,
      6,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                       pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{4}), .Term = New<uint64_t>(uint64_t{2})})}),
      4,
      1, // stable to old entry
      5,
      6,
      1,
    },
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto u = unstable{
        .snapshot = tt.snap,
        .entries = tt.entries,
        .offset = tt.offset,
        .offsetInProgress = tt.offsetInProgress,
        .logger = raftLogger,
      };
      unstable::stableTo(ref(u), entryID{.term = tt.term, .index = tt.index});
      require::Equal(t, tt.woffset, u.offset, nullptr);
      require::Equal(t, tt.woffsetInProgress, u.offsetInProgress, nullptr);
      require::Equal(t, tt.wlen, eo::len(u.entries), nullptr);
      co_return;
    });
  }
}

auto TestUnstableTruncateAndAppend(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> entries{};
    uint64_t offset{};
    uint64_t offsetInProgress{};
    ptr<pb::Snapshot> snap{};
    slice<ptr<pb::Entry>> toappend{};

    uint64_t woffset{};
    uint64_t woffsetInProgress{};
    slice<ptr<pb::Entry>> wentries{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_1 = index::terms(index{6}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_2 = index::terms(index{5}, slice<uint64_t>::of({1, 1, 1}));
  auto _eo_call_3 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_4 = index::terms(index{6}, slice<uint64_t>::of({1, 1}));
  auto _eo_call_5 = index::terms(index{5}, slice<uint64_t>::of({1, 1, 1}));
  auto _eo_call_6 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_7 = index::terms(index{5}, slice<uint64_t>::of({2, 2}));
  auto _eo_call_8 = index::terms(index{5}, slice<uint64_t>::of({2, 2}));
  auto _eo_call_9 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_10 = index::terms(index{4}, slice<uint64_t>::of({2, 2, 2}));
  auto _eo_call_11 = index::terms(index{4}, slice<uint64_t>::of({2, 2, 2}));
  auto _eo_call_12 = index::terms(index{5}, slice<uint64_t>::of({1}));
  auto _eo_call_13 = index::terms(index{5}, slice<uint64_t>::of({2, 2}));
  auto _eo_call_14 = index::terms(index{5}, slice<uint64_t>::of({2, 2}));
  auto _eo_call_15 = index::terms(index{5}, slice<uint64_t>::of({1, 1, 1}));
  auto _eo_call_16 = index::terms(index{6}, slice<uint64_t>::of({2}));
  auto _eo_call_17 = index::terms(index{5}, slice<uint64_t>::of({1, 2}));
  auto _eo_call_18 = index::terms(index{5}, slice<uint64_t>::of({1, 1, 1}));
  auto _eo_call_19 = index::terms(index{7}, slice<uint64_t>::of({2, 2}));
  auto _eo_call_20 = index::terms(index{5}, slice<uint64_t>::of({1, 1, 2, 2}));
  auto _eo_call_21 = index::terms(index{5}, slice<uint64_t>::of({1, 1, 1}));
  auto _eo_call_22 = index::terms(index{6}, slice<uint64_t>::of({2}));
  auto _eo_call_23 = index::terms(index{5}, slice<uint64_t>::of({1, 2}));
  auto _eo_call_24 = index::terms(index{5}, slice<uint64_t>::of({1, 1, 1}));
  auto _eo_call_25 = index::terms(index{6}, slice<uint64_t>::of({2}));
  auto _eo_call_26 = index::terms(index{5}, slice<uint64_t>::of({1, 2}));
  auto tests = slice<_eo_struct_0>::of({
    // append to the end
    _eo_struct_0{
      _eo_call_0,
      5,
      5,
      nullptr,
      _eo_call_1,
      5,
      5,
      _eo_call_2,
    },
    _eo_struct_0{
      _eo_call_3,
      5,
      6,
      nullptr,
      _eo_call_4,
      5,
      6,
      _eo_call_5,
    },
    // replace the unstable entries
    _eo_struct_0{
      _eo_call_6,
      5,
      5,
      nullptr,
      _eo_call_7,
      5,
      5,
      _eo_call_8,
    },
    _eo_struct_0{
      _eo_call_9,
      5,
      5,
      nullptr,
      _eo_call_10,
      4,
      4,
      _eo_call_11,
    },
    _eo_struct_0{
      _eo_call_12,
      5,
      6,
      nullptr,
      _eo_call_13,
      5,
      5,
      _eo_call_14,
    },
    // truncate the existing entries and append
    _eo_struct_0{
      _eo_call_15,
      5,
      5,
      nullptr,
      _eo_call_16,
      5,
      5,
      _eo_call_17,
    },
    _eo_struct_0{
      _eo_call_18,
      5,
      5,
      nullptr,
      _eo_call_19,
      5,
      5,
      _eo_call_20,
    },
    _eo_struct_0{
      _eo_call_21,
      5,
      6,
      nullptr,
      _eo_call_22,
      5,
      6,
      _eo_call_23,
    },
    _eo_struct_0{
      _eo_call_24,
      5,
      7,
      nullptr,
      _eo_call_25,
      5,
      6,
      _eo_call_26,
    },
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto u = unstable{
        .snapshot = tt.snap,
        .entries = tt.entries,
        .offset = tt.offset,
        .offsetInProgress = tt.offsetInProgress,
        .logger = raftLogger,
      };
      unstable::truncateAndAppend(ref(u), tt.toappend);
      require::Equal(t, tt.woffset, u.offset, nullptr);
      require::Equal(t, tt.woffsetInProgress, u.offsetInProgress, nullptr);
      require::Equal(t, tt.wentries, u.entries, nullptr);
      co_return;
    });
  }
}

} // namespace go_etcd_io_raft_v3
