//@L storage_test.go:1
#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

auto TestStorageTerm(ptr<testing::T> t) -> func<> {
  auto ents = index::terms(index{3}, slice<uint64_t>::of({3, 4, 5}));
  struct _eo_struct_0 {
    uint64_t i{};

    error werr{};
    uint64_t wterm{};
    bool wpanic{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{2, ErrCompacted, 0, false},
    _eo_struct_0{3, nullptr, 3, false},
    _eo_struct_0{4, nullptr, 4, false},
    _eo_struct_0{5, nullptr, 5, false},
    _eo_struct_0{6, ErrUnavailable, 0, false},
  });

  for (auto [_eo_range_key, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, ""s, [=](ptr<testing::T> t) mutable -> func<> {
      auto s = New<MemoryStorage>(MemoryStorage{.ents = ents});

      if (tt.wpanic) {
        co_await require::Panics(
          t,
          [=]() mutable -> func<> {
            co_await MemoryStorage::Term(s, tt.i);
            co_return;
          },
          nullptr);
      }
      auto [term, err] = co_await MemoryStorage::Term(s, tt.i);
      require::Equal(t, tt.werr, err, nullptr);
      require::Equal(t, tt.wterm, term, nullptr);
      co_return;
    });
  }
}

auto TestStorageEntries(ptr<testing::T> t) -> func<> {
  auto ents = index::terms(index{3}, slice<uint64_t>::of({3, 4, 5, 6}));
  struct _eo_struct_0 {
    uint64_t lo{}, hi{}, maxsize{};

    error werr{};
    slice<ptr<pb::Entry>> wentries{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{4}, slice<uint64_t>::of({4}));
  auto _eo_call_1 = index::terms(index{4}, slice<uint64_t>::of({4, 5}));
  auto _eo_call_2 = index::terms(index{4}, slice<uint64_t>::of({4, 5, 6}));
  auto _eo_call_3 = index::terms(index{4}, slice<uint64_t>::of({4}));
  auto _eo_call_4 = proto::Size(eo::at(ents, 1));
  auto _eo_call_5 = proto::Size(eo::at(ents, 2));
  auto _eo_call_6 = index::terms(index{4}, slice<uint64_t>::of({4, 5}));
  auto _eo_call_7 = proto::Size(eo::at(ents, 1));
  auto _eo_call_8 = proto::Size(eo::at(ents, 2));
  auto _eo_call_9 = proto::Size(eo::at(ents, 3));
  auto _eo_call_10 = index::terms(index{4}, slice<uint64_t>::of({4, 5}));
  auto _eo_call_11 = proto::Size(eo::at(ents, 1));
  auto _eo_call_12 = proto::Size(eo::at(ents, 2));
  auto _eo_call_13 = proto::Size(eo::at(ents, 3));
  auto _eo_call_14 = index::terms(index{4}, slice<uint64_t>::of({4, 5}));
  auto _eo_call_15 = proto::Size(eo::at(ents, 1));
  auto _eo_call_16 = proto::Size(eo::at(ents, 2));
  auto _eo_call_17 = proto::Size(eo::at(ents, 3));
  auto _eo_call_18 = index::terms(index{4}, slice<uint64_t>::of({4, 5, 6}));
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{2, 6, math::MaxUint64, ErrCompacted, nullptr},
    _eo_struct_0{3, 4, math::MaxUint64, ErrCompacted, nullptr},
    _eo_struct_0{4, 5, math::MaxUint64, nullptr, _eo_call_0},
    _eo_struct_0{4, 6, math::MaxUint64, nullptr, _eo_call_1},
    _eo_struct_0{4, 7, math::MaxUint64, nullptr, _eo_call_2},
    // even if maxsize is zero, the first entry should be returned
    _eo_struct_0{4, 7, 0, nullptr, _eo_call_3},
    // limit to 2
    _eo_struct_0{4, 7, uint64_t(_eo_call_4 + _eo_call_5), nullptr, _eo_call_6},
    // limit to 2
    _eo_struct_0{4, 7, uint64_t(_eo_call_7 + _eo_call_8 + _eo_call_9 / 2), nullptr, _eo_call_10},
    _eo_struct_0{4, 7, uint64_t(_eo_call_11 + _eo_call_12 + _eo_call_13 - 1), nullptr, _eo_call_14},
    // all
    _eo_struct_0{4, 7, uint64_t(_eo_call_15 + _eo_call_16 + _eo_call_17), nullptr, _eo_call_18},
  });

  for (auto [_eo_range_key, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, ""s, [=](ptr<testing::T> t) mutable -> func<> {
      auto s = New<MemoryStorage>(MemoryStorage{.ents = ents});
      auto [entries, err] = co_await MemoryStorage::Entries(s, tt.lo, tt.hi, tt.maxsize);
      require::Equal(t, tt.werr, err, nullptr);
      requireEqualEntries(t, tt.wentries, entries, nullptr);
      co_return;
    });
  }
}

auto TestStorageLastIndex(ptr<testing::T> t) -> func<> {
  auto ents = index::terms(index{3}, slice<uint64_t>::of({3, 4, 5}));
  auto s = New<MemoryStorage>(MemoryStorage{.ents = ents});

  auto [last, err] = co_await MemoryStorage::LastIndex(s);
  require::NoError(t, err, nullptr);
  require::Equal(t, uint64_t{5}, last, nullptr);

  auto _eo_list_0 = slice<uint64_t>::of({5});
  require::NoError(t, co_await MemoryStorage::Append(s, index::terms(index{6}, _eo_list_0)), nullptr);
  std::tie(last, err) = co_await MemoryStorage::LastIndex(s);
  require::NoError(t, err, nullptr);
  require::Equal(t, uint64_t{6}, last, nullptr);
}

auto TestStorageFirstIndex(ptr<testing::T> t) -> func<> {
  auto ents = index::terms(index{3}, slice<uint64_t>::of({3, 4, 5}));
  auto s = New<MemoryStorage>(MemoryStorage{.ents = ents});

  auto [first, err] = co_await MemoryStorage::FirstIndex(s);
  require::NoError(t, err, nullptr);
  require::Equal(t, uint64_t{4}, first, nullptr);

  require::NoError(t, co_await MemoryStorage::Compact(s, 4), nullptr);
  std::tie(first, err) = co_await MemoryStorage::FirstIndex(s);
  require::NoError(t, err, nullptr);
  require::Equal(t, uint64_t{5}, first, nullptr);
}

auto TestStorageCompact(ptr<testing::T> t) -> func<> {
  auto ents = index::terms(index{3}, slice<uint64_t>::of({3, 4, 5}));
  struct _eo_struct_0 {
    uint64_t i{};

    error werr{};
    uint64_t windex{};
    uint64_t wterm{};
    int64_t wlen{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{2, ErrCompacted, 3, 3, 3},
    _eo_struct_0{3, ErrCompacted, 3, 3, 3},
    _eo_struct_0{4, nullptr, 4, 4, 2},
    _eo_struct_0{5, nullptr, 5, 5, 1},
  });

  for (auto [_eo_range_key, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, ""s, [=](ptr<testing::T> t) mutable -> func<> {
      auto s = New<MemoryStorage>(MemoryStorage{.ents = ents});
      require::Equal(t, tt.werr, co_await MemoryStorage::Compact(s, tt.i), nullptr);
      require::Equal(t, tt.windex, pb::Entry::GetIndex(eo::at(s->ents, 0)), nullptr);
      require::Equal(t, tt.wterm, pb::Entry::GetTerm(eo::at(s->ents, 0)), nullptr);
      require::Equal(t, tt.wlen, eo::len(s->ents), nullptr);
      co_return;
    });
  }
}

auto TestStorageCreateSnapshot(ptr<testing::T> t) -> func<> {
  auto ents = index::terms(index{3}, slice<uint64_t>::of({3, 4, 5}));
  auto cs = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2, 3})});
  auto data = eo::bytes_from_string("data"s);

  struct _eo_struct_0 {
    uint64_t i{};

    error werr{};
    ptr<pb::Snapshot> wsnap{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{4,
      nullptr,
      New<pb::Snapshot>(pb::Snapshot{.Data = data,
        .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
          .ConfState = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2, 3})}),
          .Index = New<uint64_t>(uint64_t{4}),
          .Term = New<uint64_t>(uint64_t{4}),
        })})},
    _eo_struct_0{5,
      nullptr,
      New<pb::Snapshot>(pb::Snapshot{.Data = data,
        .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
          .ConfState = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2, 3})}),
          .Index = New<uint64_t>(uint64_t{5}),
          .Term = New<uint64_t>(uint64_t{5}),
        })})},
  });

  for (auto [_eo_range_key, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, ""s, [=](ptr<testing::T> t) mutable -> func<> {
      auto s = New<MemoryStorage>(MemoryStorage{.ents = ents});
      auto [snap, err] = co_await MemoryStorage::CreateSnapshot(s, tt.i, cs, data);
      require::Equal(t, tt.werr, err, nullptr);
      require::True(t, proto::Equal(tt.wsnap, snap), nullptr);
      co_return;
    });
  }
}

auto TestStorageAppend(ptr<testing::T> t) -> func<> {
  auto ents = index::terms(index{3}, slice<uint64_t>::of({3, 4, 5}));
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> entries{};

    error werr{};
    slice<ptr<pb::Entry>> wentries{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{1}, slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = index::terms(index{3}, slice<uint64_t>::of({3, 4, 5}));
  auto _eo_call_2 = index::terms(index{3}, slice<uint64_t>::of({3, 4, 5}));
  auto _eo_call_3 = index::terms(index{3}, slice<uint64_t>::of({3, 4, 5}));
  auto _eo_call_4 = index::terms(index{3}, slice<uint64_t>::of({3, 6, 6}));
  auto _eo_call_5 = index::terms(index{3}, slice<uint64_t>::of({3, 6, 6}));
  auto _eo_call_6 = index::terms(index{3}, slice<uint64_t>::of({3, 4, 5, 5}));
  auto _eo_call_7 = index::terms(index{3}, slice<uint64_t>::of({3, 4, 5, 5}));
  auto _eo_call_8 = index::terms(index{2}, slice<uint64_t>::of({3, 3, 5}));
  auto _eo_call_9 = index::terms(index{3}, slice<uint64_t>::of({3, 5}));
  auto _eo_call_10 = index::terms(index{4}, slice<uint64_t>::of({5}));
  auto _eo_call_11 = index::terms(index{3}, slice<uint64_t>::of({3, 5}));
  auto _eo_call_12 = index::terms(index{6}, slice<uint64_t>::of({5}));
  auto _eo_call_13 = index::terms(index{3}, slice<uint64_t>::of({3, 4, 5, 5}));
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{
      _eo_call_0,
      nullptr,
      _eo_call_1,
    },
    _eo_struct_0{
      _eo_call_2,
      nullptr,
      _eo_call_3,
    },
    _eo_struct_0{
      _eo_call_4,
      nullptr,
      _eo_call_5,
    },
    _eo_struct_0{
      _eo_call_6,
      nullptr,
      _eo_call_7,
    },
    // Truncate incoming entries, truncate the existing entries and append.
    _eo_struct_0{
      _eo_call_8,
      nullptr,
      _eo_call_9,
    },
    // Truncate the existing entries and append.
    _eo_struct_0{
      _eo_call_10,
      nullptr,
      _eo_call_11,
    },
    // Direct append.
    _eo_struct_0{
      _eo_call_12,
      nullptr,
      _eo_call_13,
    },
  });

  for (auto [_eo_range_key, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, ""s, [=](ptr<testing::T> t) mutable -> func<> {
      auto s = New<MemoryStorage>(MemoryStorage{.ents = ents});
      require::Equal(t, tt.werr, co_await MemoryStorage::Append(s, tt.entries), nullptr);
      require::Equal(t, tt.wentries, s->ents, nullptr);
      co_return;
    });
  }
}

auto TestStorageApplySnapshot(ptr<testing::T> t) -> func<> {
  auto cs = New<pb::ConfState>(pb::ConfState{.Voters = slice<uint64_t>::of({1, 2, 3})});
  auto data = eo::bytes_from_string("data"s);

  struct _eo_struct_0 {
    std::string name{};
    slice<ptr<pb::Snapshot>> snapshots{};
    error expectedError{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto testCases = slice<_eo_struct_0>::of({
    _eo_struct_0{
      .name = "normal case"s,
      .snapshots = slice<ptr<pb::Snapshot>>::of({
        New<pb::Snapshot>(pb::Snapshot{.Data = data,
          .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{.ConfState = cs,
            .Index = New<uint64_t>(uint64_t{4}),
            .Term = New<uint64_t>(uint64_t{4})})}),
      }),
      .expectedError = nullptr,
    },
    _eo_struct_0{
      .name = "snapshot out of date"s,
      .snapshots = slice<ptr<pb::Snapshot>>::of({
        New<pb::Snapshot>(pb::Snapshot{.Data = data,
          .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{.ConfState = cs,
            .Index = New<uint64_t>(uint64_t{4}),
            .Term = New<uint64_t>(uint64_t{4})})}),
        New<pb::Snapshot>(pb::Snapshot{.Data = data,
          .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{.ConfState = cs,
            .Index = New<uint64_t>(uint64_t{3}),
            .Term = New<uint64_t>(uint64_t{3})})}),
      }),
      .expectedError = ErrSnapOutOfDate,
    },
    _eo_struct_0{
      .name = "bootstrap with confState"s,
      .snapshots = slice<ptr<pb::Snapshot>>::of({
        New<pb::Snapshot>(
          pb::Snapshot{.Data = data, .Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{.ConfState = cs})}),
      }),
      .expectedError = nullptr,
    },
  });

  for (auto [_eo_range_key, tt] : eo::range(testCases)) {
    co_await testing::T::Run(t, tt.name, [=](ptr<testing::T> t) mutable -> func<> {
      auto s = NewMemoryStorage();
      error err{};
      for (auto [_eo_range_key, sn] : eo::range(tt.snapshots)) {
        err = co_await MemoryStorage::ApplySnapshot(s, sn);
      }
      if (tt.expectedError != nullptr) {
        require::Equal(t, tt.expectedError, err, nullptr);
      } else {
        require::NoError(t, err, nullptr);
      }
      co_return;
    });
  }
}

} // namespace go_etcd_io_raft_v3
