//@L log_test.go:1
#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

auto TestFindConflict(ptr<testing::T> t) -> func<> {
  auto previousEnts = index::terms(index{1}, slice<uint64_t>::of({1, 2, 3}));
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> ents{};
    uint64_t wconflict{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{1}, slice<uint64_t>::of({1, 2, 3}));
  auto _eo_call_1 = index::terms(index{2}, slice<uint64_t>::of({2, 3}));
  auto _eo_call_2 = index::terms(index{3}, slice<uint64_t>::of({3}));
  auto _eo_call_3 = index::terms(index{1}, slice<uint64_t>::of({1, 2, 3, 4, 4}));
  auto _eo_call_4 = index::terms(index{2}, slice<uint64_t>::of({2, 3, 4, 5}));
  auto _eo_call_5 = index::terms(index{3}, slice<uint64_t>::of({3, 4, 4}));
  auto _eo_call_6 = index::terms(index{4}, slice<uint64_t>::of({4, 4}));
  auto _eo_call_7 = index::terms(index{1}, slice<uint64_t>::of({4, 4}));
  auto _eo_call_8 = index::terms(index{2}, slice<uint64_t>::of({1, 4, 4}));
  auto _eo_call_9 = index::terms(index{3}, slice<uint64_t>::of({1, 2, 4, 4}));
  auto tests = slice<_eo_struct_0>::of({
    // no conflict, empty ent
    _eo_struct_0{nullptr, 0},
    // no conflict
    _eo_struct_0{_eo_call_0, 0},
    _eo_struct_0{_eo_call_1, 0},
    _eo_struct_0{_eo_call_2, 0},
    // no conflict, but has new entries
    _eo_struct_0{_eo_call_3, 4},
    _eo_struct_0{_eo_call_4, 4},
    _eo_struct_0{_eo_call_5, 4},
    _eo_struct_0{_eo_call_6, 4},
    // conflicts with existing entries
    _eo_struct_0{_eo_call_7, 1},
    _eo_struct_0{_eo_call_8, 2},
    _eo_struct_0{_eo_call_9, 3},
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto raftLog = co_await newLog(NewMemoryStorage(), raftLogger);
      co_await _eo_package::raftLog::append(raftLog, previousEnts);
      require::Equal(t, tt.wconflict, co_await _eo_package::raftLog::findConflict(raftLog, tt.ents), nullptr);
      co_return;
    });
  }
}

auto TestFindConflictByTerm(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> ents{}; // ents[0] contains the (index, term) of the snapshot
    uint64_t index{};
    uint64_t term{};
    uint64_t want{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{0}, slice<uint64_t>::of({0, 2, 2, 5, 5, 5}));
  auto _eo_call_1 = index::terms(index{0}, slice<uint64_t>::of({0, 2, 2, 5, 5, 5}));
  auto _eo_call_2 = index::terms(index{0}, slice<uint64_t>::of({0, 2, 2, 5, 5, 5}));
  auto _eo_call_3 = index::terms(index{0}, slice<uint64_t>::of({0, 2, 2, 5, 5, 5}));
  auto _eo_call_4 = index::terms(index{0}, slice<uint64_t>::of({0, 2, 2, 5, 5, 5}));
  auto _eo_call_5 = index::terms(index{0}, slice<uint64_t>::of({0, 2, 2, 5, 5, 5}));
  auto _eo_call_6 = index::terms(index{0}, slice<uint64_t>::of({0, 2, 2, 5, 5, 5}));
  auto _eo_call_7 = index::terms(index{0}, slice<uint64_t>::of({0, 2, 2, 5, 5, 5}));
  auto _eo_call_8 = index::terms(index{0}, slice<uint64_t>::of({0, 2, 2, 5, 5, 5}));
  auto _eo_call_9 = index::terms(index{10}, slice<uint64_t>::of({3, 3, 3, 4, 4, 4}));
  auto _eo_call_10 = index::terms(index{10}, slice<uint64_t>::of({3, 3, 3, 4, 4, 4}));
  auto _eo_call_11 = index::terms(index{10}, slice<uint64_t>::of({3, 3, 3, 4, 4, 4}));
  auto _eo_call_12 = index::terms(index{10}, slice<uint64_t>::of({3, 3, 3, 4, 4, 4}));
  auto _eo_call_13 = index::terms(index{10}, slice<uint64_t>::of({3, 3, 3, 4, 4, 4}));
  auto _eo_call_14 = index::terms(index{10}, slice<uint64_t>::of({3, 3, 3, 4, 4, 4}));
  auto _eo_call_15 = index::terms(index{10}, slice<uint64_t>::of({3, 3, 3, 4, 4, 4}));
  auto _eo_call_16 = index::terms(index{10}, slice<uint64_t>::of({3, 3, 3, 4, 4, 4}));
  auto _eo_call_17 = index::terms(index{10}, slice<uint64_t>::of({3, 3, 3, 4, 4, 4}));
  auto _eo_call_18 = index::terms(index{10}, slice<uint64_t>::of({3, 3, 3, 4, 4, 4}));
  auto _eo_call_19 = index::terms(index{10}, slice<uint64_t>::of({3, 3, 3, 4, 4, 4}));
  auto _eo_call_20 = index::terms(index{10}, slice<uint64_t>::of({3, 3, 3, 4, 4, 4}));
  for (auto [_eo_range_key, tt] : eo::range(slice<_eo_struct_0>::of({
         // Log starts from index 1.
         _eo_struct_0{.ents = _eo_call_0, .index = 100, .term = 2, .want = 100}, // ErrUnavailable
         _eo_struct_0{.ents = _eo_call_1, .index = 5, .term = 6, .want = 5},
         _eo_struct_0{.ents = _eo_call_2, .index = 5, .term = 5, .want = 5},
         _eo_struct_0{.ents = _eo_call_3, .index = 5, .term = 4, .want = 2},
         _eo_struct_0{.ents = _eo_call_4, .index = 5, .term = 2, .want = 2},
         _eo_struct_0{.ents = _eo_call_5, .index = 5, .term = 1, .want = 0},
         _eo_struct_0{.ents = _eo_call_6, .index = 1, .term = 2, .want = 1},
         _eo_struct_0{.ents = _eo_call_7, .index = 1, .term = 1, .want = 0},
         _eo_struct_0{.ents = _eo_call_8, .index = 0, .term = 0, .want = 0},
         // Log with compacted entries.
         _eo_struct_0{.ents = _eo_call_9, .index = 30, .term = 3, .want = 30}, // ErrUnavailable
         _eo_struct_0{.ents = _eo_call_10, .index = 14, .term = 9, .want = 14},
         _eo_struct_0{.ents = _eo_call_11, .index = 14, .term = 4, .want = 14},
         _eo_struct_0{.ents = _eo_call_12, .index = 14, .term = 3, .want = 12},
         _eo_struct_0{.ents = _eo_call_13, .index = 14, .term = 2, .want = 9},
         _eo_struct_0{.ents = _eo_call_14, .index = 11, .term = 5, .want = 11},
         _eo_struct_0{.ents = _eo_call_15, .index = 10, .term = 5, .want = 10},
         _eo_struct_0{.ents = _eo_call_16, .index = 10, .term = 3, .want = 10},
         _eo_struct_0{.ents = _eo_call_17, .index = 10, .term = 2, .want = 9},
         _eo_struct_0{.ents = _eo_call_18, .index = 9, .term = 2, .want = 9}, // ErrCompacted
         _eo_struct_0{.ents = _eo_call_19, .index = 4, .term = 2, .want = 4}, // ErrCompacted
         _eo_struct_0{.ents = _eo_call_20, .index = 0, .term = 0, .want = 0}, // ErrCompacted
       }))) {
    co_await testing::T::Run(t, ""s, [=](ptr<testing::T> t) mutable -> func<> {
      auto st = NewMemoryStorage();
      require::NotEmpty(t, tt.ents, nullptr);
      auto _eo_call_21 = pb::Entry::GetIndex(eo::at(tt.ents, 0));
      auto _eo_call_22 = pb::Entry::GetTerm(eo::at(tt.ents, 0));
      co_await MemoryStorage::ApplySnapshot(st,
        New<pb::Snapshot>(pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{
                                         .Index = New<uint64_t>(_eo_call_21),
                                         .Term = New<uint64_t>(_eo_call_22),
                                       })}));
      auto l = co_await newLog(st, raftLogger);
      co_await raftLog::append(l, eo::subslice(tt.ents, 1));

      auto [index, term] = co_await raftLog::findConflictByTerm(l, tt.index, tt.term);
      require::Equal(t, tt.want, index, nullptr);
      auto [wantTerm, err] = co_await raftLog::term(l, index);
      wantTerm = raftLog::zeroTermOnOutOfBounds(l, wantTerm, err);
      require::Equal(t, wantTerm, term, nullptr);
      co_return;
    });
  }
}

auto TestIsUpToDate(ptr<testing::T> t) -> func<> {
  auto previousEnts = index::terms(index{1}, slice<uint64_t>::of({1, 2, 3}));
  auto raftLog = co_await newLog(NewMemoryStorage(), raftLogger);
  co_await _eo_package::raftLog::append(raftLog, previousEnts);
  struct _eo_struct_0 {
    uint64_t lastIndex{};
    uint64_t term{};
    bool wUpToDate{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = co_await _eo_package::raftLog::lastIndex(raftLog);
  auto _eo_call_1 = co_await _eo_package::raftLog::lastIndex(raftLog);
  auto _eo_call_2 = co_await _eo_package::raftLog::lastIndex(raftLog);
  auto _eo_call_3 = co_await _eo_package::raftLog::lastIndex(raftLog);
  auto _eo_call_4 = co_await _eo_package::raftLog::lastIndex(raftLog);
  auto _eo_call_5 = co_await _eo_package::raftLog::lastIndex(raftLog);
  auto _eo_call_6 = co_await _eo_package::raftLog::lastIndex(raftLog);
  auto _eo_call_7 = co_await _eo_package::raftLog::lastIndex(raftLog);
  auto _eo_call_8 = co_await _eo_package::raftLog::lastIndex(raftLog);
  auto tests = slice<_eo_struct_0>::of({
    // greater term, ignore lastIndex
    _eo_struct_0{_eo_call_0 - 1, 4, true},
    _eo_struct_0{_eo_call_1, 4, true},
    _eo_struct_0{_eo_call_2 + 1, 4, true},
    // smaller term, ignore lastIndex
    _eo_struct_0{_eo_call_3 - 1, 2, false},
    _eo_struct_0{_eo_call_4, 2, false},
    _eo_struct_0{_eo_call_5 + 1, 2, false},
    // equal term, equal or lager lastIndex wins
    _eo_struct_0{_eo_call_6 - 1, 3, false},
    _eo_struct_0{_eo_call_7, 3, true},
    _eo_struct_0{_eo_call_8 + 1, 3, true},
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      require::Equal(t,
        tt.wUpToDate,
        co_await _eo_package::raftLog::isUpToDate(raftLog, entryID{.term = tt.term, .index = tt.lastIndex}),
        nullptr);
      co_return;
    });
  }
}

auto TestAppend(ptr<testing::T> t) -> func<> {
  auto previousEnts = index::terms(index{1}, slice<uint64_t>::of({1, 2}));
  struct _eo_struct_0 {
    slice<ptr<pb::Entry>> ents{};
    uint64_t windex{};
    slice<ptr<pb::Entry>> wents{};
    uint64_t wunstable{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index{1}, slice<uint64_t>::of({1, 2}));
  auto _eo_call_1 = index::terms(index{3}, slice<uint64_t>::of({2}));
  auto _eo_call_2 = index::terms(index{1}, slice<uint64_t>::of({1, 2, 2}));
  auto _eo_call_3 = index::terms(index{1}, slice<uint64_t>::of({2}));
  auto _eo_call_4 = index::terms(index{1}, slice<uint64_t>::of({2}));
  auto _eo_call_5 = index::terms(index{2}, slice<uint64_t>::of({3, 3}));
  auto _eo_call_6 = index::terms(index{1}, slice<uint64_t>::of({1, 3, 3}));
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{
      nullptr,
      2,
      _eo_call_0,
      3,
    },
    _eo_struct_0{
      _eo_call_1,
      3,
      _eo_call_2,
      3,
    },
    // conflicts with index 1
    _eo_struct_0{
      _eo_call_3,
      1,
      _eo_call_4,
      1,
    },
    // conflicts with index 2
    _eo_struct_0{
      _eo_call_5,
      3,
      _eo_call_6,
      2,
    },
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto storage = NewMemoryStorage();
      co_await MemoryStorage::Append(storage, previousEnts);
      auto raftLog = co_await newLog(storage, raftLogger);
      require::Equal(t, tt.windex, co_await _eo_package::raftLog::append(raftLog, tt.ents), nullptr);
      auto [g, err] = co_await _eo_package::raftLog::entries(raftLog, 1, entryEncodingSize{18446744073709551615u});
      require::NoError(t, err, nullptr);
      requireEqualEntries(t, tt.wents, g, nullptr);
      require::Equal(t, tt.wunstable, raftLog->unstable.offset, nullptr);
      co_return;
    });
  }
}

// TestLogMaybeAppend ensures:
// If the given (index, term) matches with the existing log:
//  1. If an existing entry conflicts with a new one (same index
//     but different terms), delete the existing entry and all that
//     follow it
//     2.Append any new entries not already in the log
//
// If the given (index, term) does not match with the existing log:
//
//	return false
auto TestLogMaybeAppend(ptr<testing::T> t) -> func<> {
  auto previousEnts = index::terms(index{1}, slice<uint64_t>::of({1, 2, 3}));
  auto lastindex = uint64_t{3};
  auto lastterm = uint64_t{3};
  auto commit = uint64_t{1};

  // TODO(pav-kv): clean-up this test.
  struct _eo_struct_0 {
    entryID prev{};
    uint64_t committed{};
    slice<ptr<pb::Entry>> ents{};

    uint64_t wlasti{};
    bool wappend{};
    uint64_t wcommit{};
    bool wpanic{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index(lastindex + 1), slice<uint64_t>::of({4}));
  auto _eo_call_1 = index::terms(index(lastindex + 2), slice<uint64_t>::of({4}));
  auto _eo_call_2 = index::terms(index(lastindex + 1), slice<uint64_t>::of({4}));
  auto _eo_call_3 = index::terms(index(lastindex + 1), slice<uint64_t>::of({4}));
  auto _eo_call_4 = index::terms(index(lastindex + 1), slice<uint64_t>::of({4}));
  auto _eo_call_5 = index::terms(index(lastindex + 1), slice<uint64_t>::of({4, 4}));
  auto _eo_call_6 = index::terms(index(lastindex), slice<uint64_t>::of({4}));
  auto _eo_call_7 = index::terms(index(lastindex - 1), slice<uint64_t>::of({4}));
  auto _eo_call_8 = index::terms(index(lastindex - 2), slice<uint64_t>::of({4}));
  auto _eo_call_9 = index::terms(index(lastindex - 1), slice<uint64_t>::of({4, 4}));
  auto tests = slice<_eo_struct_0>::of({
    // not match: term is different
    _eo_struct_0{
      entryID{.term = lastterm - 1, .index = lastindex},
      lastindex,
      _eo_call_0,
      0,
      false,
      commit,
      false,
    },
    // not match: index out of bound
    _eo_struct_0{
      entryID{.term = lastterm, .index = lastindex + 1},
      lastindex,
      _eo_call_1,
      0,
      false,
      commit,
      false,
    },
    // match with the last existing entry
    _eo_struct_0{
      entryID{.term = lastterm, .index = lastindex},
      lastindex,
      nullptr,
      lastindex,
      true,
      lastindex,
      false,
    },
    _eo_struct_0{
      entryID{.term = lastterm, .index = lastindex},
      lastindex + 1,
      nullptr,
      lastindex,
      true,
      lastindex,
      false, // do not increase commit higher than lastnewi
    },
    _eo_struct_0{
      entryID{.term = lastterm, .index = lastindex},
      lastindex - 1,
      nullptr,
      lastindex,
      true,
      lastindex - 1,
      false, // commit up to the commit in the message
    },
    _eo_struct_0{
      entryID{.term = lastterm, .index = lastindex},
      0,
      nullptr,
      lastindex,
      true,
      commit,
      false, // commit do not decrease
    },
    _eo_struct_0{
      entryID{},
      lastindex,
      nullptr,
      0,
      true,
      commit,
      false, // commit do not decrease
    },
    _eo_struct_0{
      entryID{.term = lastterm, .index = lastindex},
      lastindex,
      _eo_call_2,
      lastindex + 1,
      true,
      lastindex,
      false,
    },
    _eo_struct_0{
      entryID{.term = lastterm, .index = lastindex},
      lastindex + 1,
      _eo_call_3,
      lastindex + 1,
      true,
      lastindex + 1,
      false,
    },
    _eo_struct_0{
      entryID{.term = lastterm, .index = lastindex},
      lastindex + 2,
      _eo_call_4,
      lastindex + 1,
      true,
      lastindex + 1,
      false, // do not increase commit higher than lastnewi
    },
    _eo_struct_0{
      entryID{.term = lastterm, .index = lastindex},
      lastindex + 2,
      _eo_call_5,
      lastindex + 2,
      true,
      lastindex + 2,
      false,
    },
    // match with the entry in the middle
    _eo_struct_0{
      entryID{.term = lastterm - 1, .index = lastindex - 1},
      lastindex,
      _eo_call_6,
      lastindex,
      true,
      lastindex,
      false,
    },
    _eo_struct_0{
      entryID{.term = lastterm - 2, .index = lastindex - 2},
      lastindex,
      _eo_call_7,
      lastindex - 1,
      true,
      lastindex - 1,
      false,
    },
    _eo_struct_0{
      entryID{.term = lastterm - 3, .index = lastindex - 3},
      lastindex,
      _eo_call_8,
      lastindex - 2,
      true,
      lastindex - 2,
      true, // conflict with existing committed entry
    },
    _eo_struct_0{
      entryID{.term = lastterm - 2, .index = lastindex - 2},
      lastindex,
      _eo_call_9,
      lastindex,
      true,
      lastindex,
      false,
    },
  });

  for (auto [i, tt] : eo::range(tests)) {
    // TODO(pav-kv): for now, we pick a high enough app.term so that it
    // represents a valid append message. The maybeAppend currently ignores it,
    // but it must check that the append does not regress the term.
    auto app = logSlice{
      .term = 100,
      .prev = tt.prev,
      .entries = tt.ents,
    };
    require::NoError(t, logSlice::valid(app), nullptr);

    auto raftLog = co_await newLog(NewMemoryStorage(), raftLogger);
    co_await _eo_package::raftLog::append(raftLog, previousEnts);
    raftLog->committed = commit;

    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      eo_defer_scope;
      try {
        eo_defer([&] {
          if (auto r = recover(); r != nullptr) {
            require::True(t, tt.wpanic, nullptr);
          }
        });
        auto [glasti, gappend] = co_await _eo_package::raftLog::maybeAppend(raftLog, app, tt.committed);
        require::Equal(t, tt.wlasti, glasti, nullptr);
        require::Equal(t, tt.wappend, gappend, nullptr);
        require::Equal(t, tt.wcommit, raftLog->committed, nullptr);
        if (gappend && eo::len(tt.ents) != 0) {
          auto _eo_call_10 = co_await _eo_package::raftLog::lastIndex(raftLog);
          auto _eo_call_11 = co_await _eo_package::raftLog::lastIndex(raftLog);
          auto [gents, err] = co_await _eo_package::raftLog::slice(raftLog,
            _eo_call_10 - uint64_t(eo::len(tt.ents)) + 1,
            _eo_call_11 + 1,
            entryEncodingSize{18446744073709551615u});
          require::NoError(t, err, nullptr);
          require::Equal(t, tt.ents, gents, nullptr);
        }
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
      co_return;
    });
  }
}

// TestCompactionSideEffects ensures that all the log related functionality works correctly after
// a compaction.
auto TestCompactionSideEffects(ptr<testing::T> t) -> func<> {
  // Populate the log with 1000 entries; 750 in stable storage and 250 in unstable.
  auto lastIndex = uint64_t{1000};
  auto unstableIndex = uint64_t{750};
  auto storage = NewMemoryStorage();
  require::NoError(t,
    co_await MemoryStorage::Append(storage, index::termRange(index{1}, 1, unstableIndex + 1)),
    nullptr);
  auto raftLog = co_await newLog(storage, raftLogger);
  co_await _eo_package::raftLog::append(raftLog,
    index::termRange(index(unstableIndex + 1), unstableIndex + 1, lastIndex + 1));

  require::True(t,
    co_await _eo_package::raftLog::maybeCommit(raftLog, co_await _eo_package::raftLog::lastEntryID(raftLog)),
    nullptr);
  _eo_package::raftLog::appliedTo(raftLog, raftLog->committed, entryEncodingSize{0} /* size */);

  auto offset = uint64_t{500};
  require::NoError(t, co_await MemoryStorage::Compact(storage, offset), nullptr);
  require::Equal(t, lastIndex, co_await _eo_package::raftLog::lastIndex(raftLog), nullptr);

  for (auto j = offset; j <= co_await _eo_package::raftLog::lastIndex(raftLog); j++) {
    require::Equal(t, j, std::apply(mustTerm, co_await _eo_package::raftLog::term(raftLog, j)), nullptr);
  }

  for (auto j = offset; j <= co_await _eo_package::raftLog::lastIndex(raftLog); j++) {
    require::True(t, co_await _eo_package::raftLog::matchTerm(raftLog, entryID{.term = j, .index = j}), nullptr);
  }

  auto unstableEnts = _eo_package::raftLog::nextUnstableEnts(raftLog);
  require::Equal(t, int64_t{250}, eo::len(unstableEnts), nullptr);
  require::Equal(t, uint64_t{751}, pb::Entry::GetIndex(eo::at(unstableEnts, 0)), nullptr);

  auto prev = co_await _eo_package::raftLog::lastIndex(raftLog);
  auto _eo_call_0 = co_await _eo_package::raftLog::lastIndex(raftLog);
  auto _eo_call_1 = co_await _eo_package::raftLog::lastIndex(raftLog);
  auto _eo_list_0 = slice<ptr<pb::Entry>>::of(
    {New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(_eo_call_1 + 1), .Index = New<uint64_t>(_eo_call_0 + 1)})});
  co_await _eo_package::raftLog::append(raftLog, _eo_list_0);
  require::Equal(t, prev + 1, co_await _eo_package::raftLog::lastIndex(raftLog), nullptr);

  auto [ents, err] = co_await _eo_package::raftLog::entries(raftLog,
    co_await _eo_package::raftLog::lastIndex(raftLog),
    entryEncodingSize{18446744073709551615u});
  require::NoError(t, err, nullptr);
  require::Equal(t, int64_t{1}, eo::len(ents), nullptr);
}

auto TestHasNextCommittedEnts(ptr<testing::T> t) -> func<> {
  auto snap = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(
      pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{3}), .Term = New<uint64_t>(uint64_t{1})}),
  });
  auto ents = index::terms(index{4}, slice<uint64_t>::of({1, 1, 1}));
  struct _eo_struct_0 {
    uint64_t applied{};
    uint64_t applying{};
    bool allowUnstable{};
    bool paused{};
    bool snap{};
    bool whasNext{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{.applied = 3, .applying = 3, .allowUnstable = true, .whasNext = true},
    _eo_struct_0{.applied = 3, .applying = 4, .allowUnstable = true, .whasNext = true},
    _eo_struct_0{.applied = 3, .applying = 5, .allowUnstable = true, .whasNext = false},
    _eo_struct_0{.applied = 4, .applying = 4, .allowUnstable = true, .whasNext = true},
    _eo_struct_0{.applied = 4, .applying = 5, .allowUnstable = true, .whasNext = false},
    _eo_struct_0{.applied = 5, .applying = 5, .allowUnstable = true, .whasNext = false},
    // Don't allow unstable entries.
    _eo_struct_0{.applied = 3, .applying = 3, .allowUnstable = false, .whasNext = true},
    _eo_struct_0{.applied = 3, .applying = 4, .allowUnstable = false, .whasNext = false},
    _eo_struct_0{.applied = 3, .applying = 5, .allowUnstable = false, .whasNext = false},
    _eo_struct_0{.applied = 4, .applying = 4, .allowUnstable = false, .whasNext = false},
    _eo_struct_0{.applied = 4, .applying = 5, .allowUnstable = false, .whasNext = false},
    _eo_struct_0{.applied = 5, .applying = 5, .allowUnstable = false, .whasNext = false},
    // Paused.
    _eo_struct_0{.applied = 3, .applying = 3, .allowUnstable = true, .paused = true, .whasNext = false},
    // With snapshot.
    _eo_struct_0{.applied = 3, .applying = 3, .allowUnstable = true, .snap = true, .whasNext = false},
  });
  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto storage = NewMemoryStorage();
      require::NoError(t, co_await MemoryStorage::ApplySnapshot(storage, snap), nullptr);
      require::NoError(t, co_await MemoryStorage::Append(storage, eo::subslice(ents, 0, 1)), nullptr);

      auto raftLog = co_await newLog(storage, raftLogger);
      co_await _eo_package::raftLog::append(raftLog, ents);
      _eo_package::raftLog::stableTo(raftLog, entryID{.term = 1, .index = 4});
      co_await _eo_package::raftLog::maybeCommit(raftLog, entryID{.term = 1, .index = 5});
      _eo_package::raftLog::appliedTo(raftLog, tt.applied, entryEncodingSize{0} /* size */);
      _eo_package::raftLog::acceptApplying(raftLog, tt.applying, entryEncodingSize{0} /* size */, tt.allowUnstable);
      raftLog->applyingEntsPaused = tt.paused;
      if (tt.snap) {
        auto newSnap = snap;
        newSnap->Metadata->Index =
          New<uint64_t>(pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(newSnap)) + 1);
        _eo_package::raftLog::restore(raftLog, newSnap);
      }
      require::Equal(t, tt.whasNext, _eo_package::raftLog::hasNextCommittedEnts(raftLog, tt.allowUnstable), nullptr);
      co_return;
    });
  }
}

auto TestNextCommittedEnts(ptr<testing::T> t) -> func<> {
  auto snap = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(
      pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{3}), .Term = New<uint64_t>(uint64_t{1})}),
  });
  auto ents = index::terms(index{4}, slice<uint64_t>::of({1, 1, 1}));
  struct _eo_struct_0 {
    uint64_t applied{};
    uint64_t applying{};
    bool allowUnstable{};
    bool paused{};
    bool snap{};
    slice<ptr<pb::Entry>> wents{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{.applied = 3, .applying = 3, .allowUnstable = true, .wents = eo::subslice(ents, 0, 2)},
    _eo_struct_0{.applied = 3, .applying = 4, .allowUnstable = true, .wents = eo::subslice(ents, 1, 2)},
    _eo_struct_0{.applied = 3, .applying = 5, .allowUnstable = true, .wents = nullptr},
    _eo_struct_0{.applied = 4, .applying = 4, .allowUnstable = true, .wents = eo::subslice(ents, 1, 2)},
    _eo_struct_0{.applied = 4, .applying = 5, .allowUnstable = true, .wents = nullptr},
    _eo_struct_0{.applied = 5, .applying = 5, .allowUnstable = true, .wents = nullptr},
    // Don't allow unstable entries.
    _eo_struct_0{.applied = 3, .applying = 3, .allowUnstable = false, .wents = eo::subslice(ents, 0, 1)},
    _eo_struct_0{.applied = 3, .applying = 4, .allowUnstable = false, .wents = nullptr},
    _eo_struct_0{.applied = 3, .applying = 5, .allowUnstable = false, .wents = nullptr},
    _eo_struct_0{.applied = 4, .applying = 4, .allowUnstable = false, .wents = nullptr},
    _eo_struct_0{.applied = 4, .applying = 5, .allowUnstable = false, .wents = nullptr},
    _eo_struct_0{.applied = 5, .applying = 5, .allowUnstable = false, .wents = nullptr},
    // Paused.
    _eo_struct_0{.applied = 3, .applying = 3, .allowUnstable = true, .paused = true, .wents = nullptr},
    // With snapshot.
    _eo_struct_0{.applied = 3, .applying = 3, .allowUnstable = true, .snap = true, .wents = nullptr},
  });
  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto storage = NewMemoryStorage();
      require::NoError(t, co_await MemoryStorage::ApplySnapshot(storage, snap), nullptr);
      require::NoError(t, co_await MemoryStorage::Append(storage, eo::subslice(ents, 0, 1)), nullptr);

      auto raftLog = co_await newLog(storage, raftLogger);
      co_await _eo_package::raftLog::append(raftLog, ents);
      _eo_package::raftLog::stableTo(raftLog, entryID{.term = 1, .index = 4});
      co_await _eo_package::raftLog::maybeCommit(raftLog, entryID{.term = 1, .index = 5});
      _eo_package::raftLog::appliedTo(raftLog, tt.applied, entryEncodingSize{0} /* size */);
      _eo_package::raftLog::acceptApplying(raftLog, tt.applying, entryEncodingSize{0} /* size */, tt.allowUnstable);
      raftLog->applyingEntsPaused = tt.paused;
      if (tt.snap) {
        auto newSnap = snap;
        newSnap->Metadata->Index =
          New<uint64_t>(pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(newSnap)) + 1);
        _eo_package::raftLog::restore(raftLog, newSnap);
      }
      require::Equal(t, tt.wents, co_await _eo_package::raftLog::nextCommittedEnts(raftLog, tt.allowUnstable), nullptr);
      co_return;
    });
  }
}

auto TestAcceptApplying(ptr<testing::T> t) -> func<> {
  auto maxSize = entryEncodingSize{100};
  auto snap = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(
      pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{3}), .Term = New<uint64_t>(uint64_t{1})}),
  });
  auto ents = index::terms(index{4}, slice<uint64_t>::of({1, 1, 1}));
  struct _eo_struct_0 {
    uint64_t index{};
    bool allowUnstable{};
    entryEncodingSize size{};
    bool wpaused{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{.index = 3, .allowUnstable = true, .size = maxSize - entryEncodingSize{1}, .wpaused = true},
    _eo_struct_0{.index = 3, .allowUnstable = true, .size = maxSize, .wpaused = true},
    _eo_struct_0{.index = 3, .allowUnstable = true, .size = maxSize + entryEncodingSize{1}, .wpaused = true},
    _eo_struct_0{.index = 4, .allowUnstable = true, .size = maxSize - entryEncodingSize{1}, .wpaused = true},
    _eo_struct_0{.index = 4, .allowUnstable = true, .size = maxSize, .wpaused = true},
    _eo_struct_0{.index = 4, .allowUnstable = true, .size = maxSize + entryEncodingSize{1}, .wpaused = true},
    _eo_struct_0{.index = 5, .allowUnstable = true, .size = maxSize - entryEncodingSize{1}, .wpaused = false},
    _eo_struct_0{.index = 5, .allowUnstable = true, .size = maxSize, .wpaused = true},
    _eo_struct_0{.index = 5, .allowUnstable = true, .size = maxSize + entryEncodingSize{1}, .wpaused = true},
    // Don't allow unstable entries.
    _eo_struct_0{.index = 3, .allowUnstable = false, .size = maxSize - entryEncodingSize{1}, .wpaused = true},
    _eo_struct_0{.index = 3, .allowUnstable = false, .size = maxSize, .wpaused = true},
    _eo_struct_0{.index = 3, .allowUnstable = false, .size = maxSize + entryEncodingSize{1}, .wpaused = true},
    _eo_struct_0{.index = 4, .allowUnstable = false, .size = maxSize - entryEncodingSize{1}, .wpaused = false},
    _eo_struct_0{.index = 4, .allowUnstable = false, .size = maxSize, .wpaused = true},
    _eo_struct_0{.index = 4, .allowUnstable = false, .size = maxSize + entryEncodingSize{1}, .wpaused = true},
    _eo_struct_0{.index = 5, .allowUnstable = false, .size = maxSize - entryEncodingSize{1}, .wpaused = false},
    _eo_struct_0{.index = 5, .allowUnstable = false, .size = maxSize, .wpaused = true},
    _eo_struct_0{.index = 5, .allowUnstable = false, .size = maxSize + entryEncodingSize{1}, .wpaused = true},
  });
  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto storage = NewMemoryStorage();
      require::NoError(t, co_await MemoryStorage::ApplySnapshot(storage, snap), nullptr);
      require::NoError(t, co_await MemoryStorage::Append(storage, eo::subslice(ents, 0, 1)), nullptr);

      auto raftLog = co_await newLogWithSize(storage, raftLogger, maxSize);
      co_await _eo_package::raftLog::append(raftLog, ents);
      _eo_package::raftLog::stableTo(raftLog, entryID{.term = 1, .index = 4});
      co_await _eo_package::raftLog::maybeCommit(raftLog, entryID{.term = 1, .index = 5});
      _eo_package::raftLog::appliedTo(raftLog, 3, entryEncodingSize{0} /* size */);

      _eo_package::raftLog::acceptApplying(raftLog, tt.index, tt.size, tt.allowUnstable);
      require::Equal(t, tt.wpaused, raftLog->applyingEntsPaused, nullptr);
      co_return;
    });
  }
}

auto TestAppliedTo(ptr<testing::T> t) -> func<> {
  auto maxSize = entryEncodingSize{100};
  auto overshoot = entryEncodingSize{5};
  auto snap = New<pb::Snapshot>(pb::Snapshot{
    .Metadata = New<pb::SnapshotMetadata>(
      pb::SnapshotMetadata{.Index = New<uint64_t>(uint64_t{3}), .Term = New<uint64_t>(uint64_t{1})}),
  });
  auto ents = index::terms(index{4}, slice<uint64_t>::of({1, 1, 1}));
  struct _eo_struct_0 {
    uint64_t index{};
    entryEncodingSize size{};
    entryEncodingSize wapplyingSize{};
    bool wpaused{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    // Apply some of in-progress entries (applying = 5 below).
    _eo_struct_0{.index = 4,
      .size = overshoot - entryEncodingSize{1},
      .wapplyingSize = maxSize + entryEncodingSize{1},
      .wpaused = true},
    _eo_struct_0{.index = 4, .size = overshoot, .wapplyingSize = maxSize, .wpaused = true},
    _eo_struct_0{.index = 4,
      .size = overshoot + entryEncodingSize{1},
      .wapplyingSize = maxSize - entryEncodingSize{1},
      .wpaused = false},
    // Apply all of in-progress entries.
    _eo_struct_0{.index = 5,
      .size = overshoot - entryEncodingSize{1},
      .wapplyingSize = maxSize + entryEncodingSize{1},
      .wpaused = true},
    _eo_struct_0{.index = 5, .size = overshoot, .wapplyingSize = maxSize, .wpaused = true},
    _eo_struct_0{.index = 5,
      .size = overshoot + entryEncodingSize{1},
      .wapplyingSize = maxSize - entryEncodingSize{1},
      .wpaused = false},
    // Apply all of outstanding bytes.
    _eo_struct_0{.index = 4, .size = maxSize + overshoot, .wapplyingSize = entryEncodingSize{0}, .wpaused = false},
    // Apply more than outstanding bytes.
    // Incorrect accounting doesn't underflow applyingSize.
    _eo_struct_0{.index = 4,
      .size = maxSize + overshoot + entryEncodingSize{1},
      .wapplyingSize = entryEncodingSize{0},
      .wpaused = false},
  });
  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto storage = NewMemoryStorage();
      require::NoError(t, co_await MemoryStorage::ApplySnapshot(storage, snap), nullptr);
      require::NoError(t, co_await MemoryStorage::Append(storage, eo::subslice(ents, 0, 1)), nullptr);

      auto raftLog = co_await newLogWithSize(storage, raftLogger, maxSize);
      co_await _eo_package::raftLog::append(raftLog, ents);
      _eo_package::raftLog::stableTo(raftLog, entryID{.term = 1, .index = 4});
      co_await _eo_package::raftLog::maybeCommit(raftLog, entryID{.term = 1, .index = 5});
      _eo_package::raftLog::appliedTo(raftLog, 3, entryEncodingSize{0} /* size */);
      _eo_package::raftLog::acceptApplying(raftLog, 5, maxSize + overshoot, false /* allowUnstable */);

      _eo_package::raftLog::appliedTo(raftLog, tt.index, tt.size);
      require::Equal(t, tt.index, raftLog->applied, nullptr);
      require::Equal(t, uint64_t{5}, raftLog->applying, nullptr);
      require::Equal(t, tt.wapplyingSize, raftLog->applyingEntsSize, nullptr);
      require::Equal(t, tt.wpaused, raftLog->applyingEntsPaused, nullptr);
      co_return;
    });
  }
}

// TestNextUnstableEnts ensures unstableEntries returns the unstable part of the
// entries correctly.
auto TestNextUnstableEnts(ptr<testing::T> t) -> func<> {
  auto previousEnts = index::terms(index{1}, slice<uint64_t>::of({1, 2}));
  struct _eo_struct_0 {
    uint64_t unstable{};
    slice<ptr<pb::Entry>> wents{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{3, nullptr},
    _eo_struct_0{1, previousEnts},
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      // append stable entries to storage
      auto storage = NewMemoryStorage();
      require::NoError(t,
        co_await MemoryStorage::Append(storage, eo::subslice(previousEnts, 0, tt.unstable - 1)),
        nullptr);

      // append unstable entries to raftlog
      auto raftLog = co_await newLog(storage, raftLogger);
      co_await _eo_package::raftLog::append(raftLog, eo::subslice(previousEnts, tt.unstable - 1));

      auto ents = _eo_package::raftLog::nextUnstableEnts(raftLog);
      if (auto l = eo::len(ents); l > 0) {
        _eo_package::raftLog::stableTo(raftLog, pbEntryID(eo::at(ents, l - 1)));
      }
      require::Equal(t, tt.wents, ents, nullptr);
      require::Equal(t,
        pb::Entry::GetIndex(eo::at(previousEnts, eo::len(previousEnts) - 1)) + 1,
        raftLog->unstable.offset,
        nullptr);
      co_return;
    });
  }
}

auto TestCommitTo(ptr<testing::T> t) -> func<> {
  auto previousEnts = index::terms(index{1}, slice<uint64_t>::of({1, 2, 3}));
  auto commit = uint64_t{2};
  struct _eo_struct_0 {
    uint64_t commit{};
    uint64_t wcommit{};
    bool wpanic{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{3, 3, false},
    _eo_struct_0{1, 2, false}, // never decrease
    _eo_struct_0{4, 0, true}, // commit out of range -> panic
  });
  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      eo_defer_scope;
      try {
        eo_defer([&] {
          if (auto r = recover(); r != nullptr) {
            require::True(t, tt.wpanic, nullptr);
          }
        });
        auto raftLog = co_await newLog(NewMemoryStorage(), raftLogger);
        co_await _eo_package::raftLog::append(raftLog, previousEnts);
        raftLog->committed = commit;
        co_await _eo_package::raftLog::commitTo(raftLog, tt.commit);
        require::Equal(t, tt.wcommit, raftLog->committed, nullptr);
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
      co_return;
    });
  }
}

auto TestStableTo(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    uint64_t stablei{};
    uint64_t stablet{};
    uint64_t wunstable{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{1, 1, 2},
    _eo_struct_0{2, 2, 3},
    _eo_struct_0{2, 1, 1}, // bad term
    _eo_struct_0{3, 1, 1}, // bad index
  });
  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto raftLog = co_await newLog(NewMemoryStorage(), raftLogger);
      auto _eo_list_0 = slice<uint64_t>::of({1, 2});
      co_await _eo_package::raftLog::append(raftLog, index::terms(index{1}, _eo_list_0));
      _eo_package::raftLog::stableTo(raftLog, entryID{.term = tt.stablet, .index = tt.stablei});
      require::Equal(t, tt.wunstable, raftLog->unstable.offset, nullptr);
      co_return;
    });
  }
}

auto TestStableToWithSnap(ptr<testing::T> t) -> func<> {
  auto snapi = uint64_t{5};
  auto snapt = uint64_t{2};
  struct _eo_struct_0 {
    uint64_t stablei{};
    uint64_t stablet{};
    slice<ptr<pb::Entry>> newEnts{};

    uint64_t wunstable{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = index::terms(index(snapi + 1), slice<uint64_t>::of({snapt}));
  auto _eo_call_1 = index::terms(index(snapi + 1), slice<uint64_t>::of({snapt}));
  auto _eo_call_2 = index::terms(index(snapi + 1), slice<uint64_t>::of({snapt}));
  auto _eo_call_3 = index::terms(index(snapi + 1), slice<uint64_t>::of({snapt}));
  auto _eo_call_4 = index::terms(index(snapi + 1), slice<uint64_t>::of({snapt}));
  auto _eo_call_5 = index::terms(index(snapi + 1), slice<uint64_t>::of({snapt}));
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{snapi + 1, snapt, nullptr, snapi + 1},
    _eo_struct_0{snapi, snapt, nullptr, snapi + 1},
    _eo_struct_0{snapi - 1, snapt, nullptr, snapi + 1},

    _eo_struct_0{snapi + 1, snapt + 1, nullptr, snapi + 1},
    _eo_struct_0{snapi, snapt + 1, nullptr, snapi + 1},
    _eo_struct_0{snapi - 1, snapt + 1, nullptr, snapi + 1},

    _eo_struct_0{snapi + 1, snapt, _eo_call_0, snapi + 2},
    _eo_struct_0{snapi, snapt, _eo_call_1, snapi + 1},
    _eo_struct_0{snapi - 1, snapt, _eo_call_2, snapi + 1},

    _eo_struct_0{snapi + 1, snapt + 1, _eo_call_3, snapi + 1},
    _eo_struct_0{snapi, snapt + 1, _eo_call_4, snapi + 1},
    _eo_struct_0{snapi - 1, snapt + 1, _eo_call_5, snapi + 1},
  });
  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto s = NewMemoryStorage();
      require::NoError(t,
        co_await MemoryStorage::ApplySnapshot(s,
          New<pb::Snapshot>(
            pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                           pb::SnapshotMetadata{.Index = New<uint64_t>(snapi), .Term = New<uint64_t>(snapt)})})),
        nullptr);
      auto raftLog = co_await newLog(s, raftLogger);
      co_await _eo_package::raftLog::append(raftLog, tt.newEnts);
      _eo_package::raftLog::stableTo(raftLog, entryID{.term = tt.stablet, .index = tt.stablei});
      require::Equal(t, tt.wunstable, raftLog->unstable.offset, nullptr);
      co_return;
    });
  }
}

// TestCompaction ensures that the number of log entries is correct after compactions.
auto TestCompaction(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    uint64_t lastIndex{};
    slice<uint64_t> compact{};
    slice<int64_t> wleft{};
    bool wallow{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    // out of upper bound
    _eo_struct_0{1000, slice<uint64_t>::of({1001}), slice<int64_t>::of({-1}), false},
    _eo_struct_0{1000, slice<uint64_t>::of({300, 500, 800, 900}), slice<int64_t>::of({700, 500, 200, 100}), true},
    // out of lower bound
    _eo_struct_0{1000, slice<uint64_t>::of({300, 299}), slice<int64_t>::of({700, -1}), false},
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      eo_defer_scope;
      try {
        eo_defer([&] {
          if (auto r = recover(); r != nullptr) {
            require::False(t, tt.wallow, nullptr);
          }
        });
        auto storage = NewMemoryStorage();
        require::NoError(t,
          co_await MemoryStorage::Append(storage, index::termRange(index{1}, 1, tt.lastIndex + 1)),
          nullptr);
        auto raftLog = co_await newLog(storage, raftLogger);
        co_await _eo_package::raftLog::maybeCommit(raftLog,
          entryID{.term = 0, .index = tt.lastIndex}); // TODO(pav-kv): this is a no-op

        _eo_package::raftLog::appliedTo(raftLog, raftLog->committed, entryEncodingSize{0} /* size */);
        for (auto j = int64_t{0}; j < eo::len(tt.compact); j++) {
          auto err = co_await MemoryStorage::Compact(storage, eo::at(tt.compact, j));
          if (err != nullptr) {
            require::False(t, tt.wallow, nullptr);
            continue;
          }
          auto _eo_call_0 = co_await _eo_package::raftLog::allEntries(raftLog);
          require::Equal(t, eo::at(tt.wleft, j), eo::len(_eo_call_0), nullptr);
        }
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
      co_return;
    });
  }
}

auto TestLogRestore(ptr<testing::T> t) -> func<> {
  auto index = uint64_t{1000};
  auto term = uint64_t{1000};
  auto storage = NewMemoryStorage();
  co_await MemoryStorage::ApplySnapshot(storage,
    New<pb::Snapshot>(
      pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                     pb::SnapshotMetadata{.Index = New<uint64_t>(index), .Term = New<uint64_t>(term)})}));
  auto raftLog = co_await newLog(storage, raftLogger);

  auto _eo_call_0 = co_await _eo_package::raftLog::allEntries(raftLog);
  require::Zero(t, eo::len(_eo_call_0), nullptr);
  require::Equal(t, index + 1, co_await _eo_package::raftLog::firstIndex(raftLog), nullptr);
  require::Equal(t, index, raftLog->committed, nullptr);
  require::Equal(t, index + 1, raftLog->unstable.offset, nullptr);
  require::Equal(t, term, std::apply(mustTerm, co_await _eo_package::raftLog::term(raftLog, index)), nullptr);
}

auto TestIsOutOfBounds(ptr<testing::T> t) -> func<> {
  auto offset = uint64_t{100};
  auto num = uint64_t{100};
  auto storage = NewMemoryStorage();
  co_await MemoryStorage::ApplySnapshot(storage,
    New<pb::Snapshot>(
      pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{.Index = New<uint64_t>(offset)})}));
  auto l = co_await newLog(storage, raftLogger);
  co_await raftLog::append(l, index::termRange(index(offset + 1), offset + 1, offset + num + 1));

  auto first = offset + 1;
  struct _eo_struct_0 {
    uint64_t lo{}, hi{};
    bool wpanic{};
    bool wErrCompacted{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{
      first - 2,
      first + 1,
      false,
      true,
    },
    _eo_struct_0{
      first - 1,
      first + 1,
      false,
      true,
    },
    _eo_struct_0{
      first,
      first,
      false,
      false,
    },
    _eo_struct_0{
      first + num / 2,
      first + num / 2,
      false,
      false,
    },
    _eo_struct_0{
      first + num - 1,
      first + num - 1,
      false,
      false,
    },
    _eo_struct_0{
      first + num,
      first + num,
      false,
      false,
    },
    _eo_struct_0{
      first + num,
      first + num + 1,
      true,
      false,
    },
    _eo_struct_0{
      first + num + 1,
      first + num + 1,
      true,
      false,
    },
  });

  for (auto [i, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      eo_defer_scope;
      try {
        eo_defer([&] {
          if (auto r = recover(); r != nullptr) {
            require::True(t, tt.wpanic, nullptr);
          }
        });
        auto err = co_await raftLog::mustCheckOutOfBounds(l, tt.lo, tt.hi);
        require::False(t, tt.wpanic, nullptr);
        require::False(t, tt.wErrCompacted && err != ErrCompacted, nullptr);
        require::False(t, !tt.wErrCompacted && err != nullptr, nullptr);
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
      co_return;
    });
  }
}

auto TestTerm(ptr<testing::T> t) -> func<> {
  auto offset = uint64_t{100};
  auto num = uint64_t{100};

  auto storage = NewMemoryStorage();
  co_await MemoryStorage::ApplySnapshot(storage,
    New<pb::Snapshot>(
      pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                     pb::SnapshotMetadata{.Index = New<uint64_t>(offset), .Term = New<uint64_t>(uint64_t{1})})}));
  auto l = co_await newLog(storage, raftLogger);
  co_await raftLog::append(l, index::termRange(index(offset + 1), 1, num));

  struct _eo_struct_0 {
    uint64_t idx{};
    uint64_t term{};
    error err{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  for (auto [i, tt] : eo::range(slice<_eo_struct_0>::of({
         _eo_struct_0{.idx = offset - 1, .err = ErrCompacted},
         _eo_struct_0{.idx = offset, .term = 1},
         _eo_struct_0{.idx = offset + num / 2, .term = num / 2},
         _eo_struct_0{.idx = offset + num - 1, .term = num - 1},
         _eo_struct_0{.idx = offset + num, .err = ErrUnavailable},
       }))) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto [term, err] = co_await raftLog::term(l, tt.idx);
      require::Equal(t, tt.term, term, nullptr);
      require::Equal(t, tt.err, err, nullptr);
      co_return;
    });
  }
}

auto TestTermWithUnstableSnapshot(ptr<testing::T> t) -> func<> {
  auto storagesnapi = uint64_t{100};
  auto unstablesnapi = storagesnapi + 5;

  auto storage = NewMemoryStorage();
  co_await MemoryStorage::ApplySnapshot(storage,
    New<pb::Snapshot>(
      pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(
                     pb::SnapshotMetadata{.Index = New<uint64_t>(storagesnapi), .Term = New<uint64_t>(uint64_t{1})})}));
  auto l = co_await newLog(storage, raftLogger);
  raftLog::restore(l,
    New<pb::Snapshot>(pb::Snapshot{
      .Metadata = New<pb::SnapshotMetadata>(
        pb::SnapshotMetadata{.Index = New<uint64_t>(unstablesnapi), .Term = New<uint64_t>(uint64_t{1})})}));

  struct _eo_struct_0 {
    uint64_t idx{};
    uint64_t term{};
    error err{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  for (auto [i, tt] : eo::range(slice<_eo_struct_0>::of({
         // cannot get term from storage
         _eo_struct_0{.idx = storagesnapi, .err = ErrCompacted},
         // cannot get term from the gap between storage ents and unstable snapshot
         _eo_struct_0{.idx = storagesnapi + 1, .err = ErrCompacted},
         _eo_struct_0{.idx = unstablesnapi - 1, .err = ErrCompacted},
         // get term from unstable snapshot index
         _eo_struct_0{.idx = unstablesnapi, .term = 1},
         // the log beyond the unstable snapshot is empty
         _eo_struct_0{.idx = unstablesnapi + 1, .err = ErrUnavailable},
       }))) {
    co_await testing::T::Run(t, fmt::Sprint(i), [=](ptr<testing::T> t) mutable -> func<> {
      auto [term, err] = co_await raftLog::term(l, tt.idx);
      require::Equal(t, tt.term, term, nullptr);
      require::Equal(t, tt.err, err, nullptr);
      co_return;
    });
  }
}

auto TestSlice(ptr<testing::T> t) -> func<> {
  auto offset = uint64_t{100};
  auto num = uint64_t{100};
  auto last = offset + num;
  auto half = offset + num / 2;
  auto _eo_call_0 = pb::EntryType::Enum(pb::EntryNormal);
  auto halfe = New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(half), .Index = New<uint64_t>(half), .Type = _eo_call_0});

  auto entries = [=](uint64_t from, uint64_t to) mutable -> slice<ptr<pb::Entry>> {
    return index::termRange(index(from), from, to);
  };

  auto storage = NewMemoryStorage();
  require::NoError(t,
    co_await MemoryStorage::ApplySnapshot(storage,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{.Index = New<uint64_t>(offset)})})),
    nullptr);
  require::NoError(t, co_await MemoryStorage::Append(storage, entries(offset + 1, half)), nullptr);
  auto l = co_await newLog(storage, raftLogger);
  co_await raftLog::append(l, entries(half, last));

  struct _eo_struct_0 {
    uint64_t lo{};
    uint64_t hi{};
    uint64_t lim{};

    slice<ptr<pb::Entry>> w{};
    bool wpanic{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_1 = entries(offset + 1, half - 1);
  auto _eo_call_2 = entries(offset + 1, half);
  auto _eo_call_3 = entries(offset + 1, half + 1);
  auto _eo_call_4 = entries(offset + 1, last);
  auto _eo_call_5 = entries(half - 1, half);
  auto _eo_call_6 = entries(half - 1, half + 1);
  auto _eo_call_7 = entries(half - 1, last);
  auto _eo_call_8 = entries(half, half + 1);
  auto _eo_call_9 = entries(half, last);
  auto _eo_call_10 = entries(last - 1, last);
  auto _eo_call_11 = entries(offset + 1, offset + 2);
  auto _eo_call_12 = entries(half - 1, half);
  auto _eo_call_13 = entries(half, half + 1);
  auto _eo_call_14 = entries(half + 1, half + 2);
  auto _eo_call_15 = proto::Size(halfe);
  auto _eo_call_16 = entries(offset + 1, offset + 2);
  auto _eo_call_17 = proto::Size(halfe);
  auto _eo_call_18 = entries(half - 1, half);
  auto _eo_call_19 = proto::Size(halfe);
  auto _eo_call_20 = entries(half, half + 1);
  auto _eo_call_21 = proto::Size(halfe);
  auto _eo_call_22 = entries(offset + 1, offset + 2);
  auto _eo_call_23 = proto::Size(halfe);
  auto _eo_call_24 = entries(half - 1, half);
  auto _eo_call_25 = proto::Size(halfe);
  auto _eo_call_26 = entries(half, half + 1);
  auto _eo_call_27 = proto::Size(halfe);
  auto _eo_call_28 = entries(offset + 1, offset + 2);
  auto _eo_call_29 = proto::Size(halfe);
  auto _eo_call_30 = entries(half - 1, half);
  auto _eo_call_31 = proto::Size(halfe);
  auto _eo_call_32 = entries(half, half + 1);
  auto _eo_call_33 = proto::Size(halfe);
  auto _eo_call_34 = entries(offset + 1, offset + 3);
  auto _eo_call_35 = proto::Size(halfe);
  auto _eo_call_36 = entries(half - 2, half);
  auto _eo_call_37 = proto::Size(halfe);
  auto _eo_call_38 = entries(half - 1, half + 1);
  auto _eo_call_39 = proto::Size(halfe);
  auto _eo_call_40 = entries(half, half + 2);
  auto _eo_call_41 = proto::Size(halfe);
  auto _eo_call_42 = entries(half - 2, half);
  auto _eo_call_43 = proto::Size(halfe);
  auto _eo_call_44 = entries(half - 1, half + 2);
  for (auto [_eo_range_key, tt] : eo::range(slice<_eo_struct_0>::of({
         // ErrCompacted.
         _eo_struct_0{.lo = offset - 1, .hi = offset + 1, .lim = uint64_t{18446744073709551615u}, .w = nullptr},
         _eo_struct_0{.lo = offset, .hi = offset + 1, .lim = uint64_t{18446744073709551615u}, .w = nullptr},
         // panics
         _eo_struct_0{.lo = half, .hi = half - 1, .lim = uint64_t{18446744073709551615u}, .wpanic = true}, // lo and hi
                                                                                                           // inversion
         _eo_struct_0{.lo = last, .hi = last + 1, .lim = uint64_t{18446744073709551615u}, .wpanic = true}, // hi is out
                                                                                                           // of bounds

         // No limit.
         _eo_struct_0{.lo = offset + 1, .hi = offset + 1, .lim = uint64_t{18446744073709551615u}, .w = nullptr},
         _eo_struct_0{.lo = offset + 1, .hi = half - 1, .lim = uint64_t{18446744073709551615u}, .w = _eo_call_1},
         _eo_struct_0{.lo = offset + 1, .hi = half, .lim = uint64_t{18446744073709551615u}, .w = _eo_call_2},
         _eo_struct_0{.lo = offset + 1, .hi = half + 1, .lim = uint64_t{18446744073709551615u}, .w = _eo_call_3},
         _eo_struct_0{.lo = offset + 1, .hi = last, .lim = uint64_t{18446744073709551615u}, .w = _eo_call_4},
         _eo_struct_0{.lo = half - 1, .hi = half, .lim = uint64_t{18446744073709551615u}, .w = _eo_call_5},
         _eo_struct_0{.lo = half - 1, .hi = half + 1, .lim = uint64_t{18446744073709551615u}, .w = _eo_call_6},
         _eo_struct_0{.lo = half - 1, .hi = last, .lim = uint64_t{18446744073709551615u}, .w = _eo_call_7},
         _eo_struct_0{.lo = half, .hi = half + 1, .lim = uint64_t{18446744073709551615u}, .w = _eo_call_8},
         _eo_struct_0{.lo = half, .hi = last, .lim = uint64_t{18446744073709551615u}, .w = _eo_call_9},
         _eo_struct_0{.lo = last - 1, .hi = last, .lim = uint64_t{18446744073709551615u}, .w = _eo_call_10},

         // At least one entry is always returned.
         _eo_struct_0{.lo = offset + 1, .hi = last, .lim = 0, .w = _eo_call_11},
         _eo_struct_0{.lo = half - 1, .hi = half + 1, .lim = 0, .w = _eo_call_12},
         _eo_struct_0{.lo = half, .hi = last, .lim = 0, .w = _eo_call_13},
         _eo_struct_0{.lo = half + 1, .hi = last, .lim = 0, .w = _eo_call_14},
         // Low limit.
         _eo_struct_0{.lo = offset + 1, .hi = last, .lim = uint64_t(_eo_call_15 - 1), .w = _eo_call_16},
         _eo_struct_0{.lo = half - 1, .hi = half + 1, .lim = uint64_t(_eo_call_17 - 1), .w = _eo_call_18},
         _eo_struct_0{.lo = half, .hi = last, .lim = uint64_t(_eo_call_19 - 1), .w = _eo_call_20},
         // Just enough for one limit.
         _eo_struct_0{.lo = offset + 1, .hi = last, .lim = uint64_t(_eo_call_21), .w = _eo_call_22},
         _eo_struct_0{.lo = half - 1, .hi = half + 1, .lim = uint64_t(_eo_call_23), .w = _eo_call_24},
         _eo_struct_0{.lo = half, .hi = last, .lim = uint64_t(_eo_call_25), .w = _eo_call_26},
         // Not enough for two limit.
         _eo_struct_0{.lo = offset + 1, .hi = last, .lim = uint64_t(_eo_call_27 + 1), .w = _eo_call_28},
         _eo_struct_0{.lo = half - 1, .hi = half + 1, .lim = uint64_t(_eo_call_29 + 1), .w = _eo_call_30},
         _eo_struct_0{.lo = half, .hi = last, .lim = uint64_t(_eo_call_31 + 1), .w = _eo_call_32},
         // Enough for two limit.
         _eo_struct_0{.lo = offset + 1, .hi = last, .lim = uint64_t(_eo_call_33 * 2), .w = _eo_call_34},
         _eo_struct_0{.lo = half - 2, .hi = half + 1, .lim = uint64_t(_eo_call_35 * 2), .w = _eo_call_36},
         _eo_struct_0{.lo = half - 1, .hi = half + 1, .lim = uint64_t(_eo_call_37 * 2), .w = _eo_call_38},
         _eo_struct_0{.lo = half, .hi = last, .lim = uint64_t(_eo_call_39 * 2), .w = _eo_call_40},
         // Not enough for three.
         _eo_struct_0{.lo = half - 2, .hi = half + 1, .lim = uint64_t(_eo_call_41 * 3 - 1), .w = _eo_call_42},
         // Enough for three.
         _eo_struct_0{.lo = half - 1, .hi = half + 2, .lim = uint64_t(_eo_call_43 * 3), .w = _eo_call_44},
       }))) {
    co_await testing::T::Run(t, ""s, [=](ptr<testing::T> t) mutable -> func<> {
      eo_defer_scope;
      try {
        eo_defer([&] {
          if (auto r = recover(); r != nullptr) {
            require::True(t, tt.wpanic, nullptr);
          }
        });
        auto [g, err] = co_await raftLog::slice(l, tt.lo, tt.hi, entryEncodingSize(tt.lim));
        require::False(t, tt.lo <= offset && err != ErrCompacted, nullptr);
        require::False(t, tt.lo > offset && err != nullptr, nullptr);
        requireEqualEntries(t, tt.w, g, nullptr);
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
      co_return;
    });
  }
}

auto TestScan(ptr<testing::T> t) -> func<> {
  auto offset = uint64_t{47};
  auto num = uint64_t{20};
  auto last = offset + num;
  auto half = offset + num / 2;
  auto entries = [=](uint64_t from, uint64_t to) mutable -> slice<ptr<pb::Entry>> {
    return index::termRange(index(from), from, to);
  };
  auto entrySize = entsSize(entries(half, half + 1));

  auto storage = NewMemoryStorage();
  require::NoError(t,
    co_await MemoryStorage::ApplySnapshot(storage,
      New<pb::Snapshot>(
        pb::Snapshot{.Metadata = New<pb::SnapshotMetadata>(pb::SnapshotMetadata{.Index = New<uint64_t>(offset)})})),
    nullptr);
  require::NoError(t, co_await MemoryStorage::Append(storage, entries(offset + 1, half)), nullptr);
  auto l = co_await newLog(storage, raftLogger);
  co_await raftLog::append(l, entries(half, last));

  // Test that scan() returns the same entries as slice(), on all inputs.
  for (auto [_eo_range_key, pageSize] : eo::range(slice<entryEncodingSize>::of({entryEncodingSize{0},
         entryEncodingSize{1},
         entryEncodingSize{10},
         entryEncodingSize{100},
         entrySize,
         entrySize + entryEncodingSize{1}}))) {
    for (auto lo = offset + 1; lo < last; lo++) {
      for (auto hi = lo; hi <= last; hi++) {
        slice<ptr<pb::Entry>> got{};
        require::NoError(t,
          co_await raftLog::scan(l,
            lo,
            hi,
            pageSize,
            [=, &pageSize, &got](slice<ptr<pb::Entry>> e) mutable -> error {
              got = eo::append_slice(got, e);
              require::True(t, eo::len(e) == 1 || entsSize(e) <= pageSize, nullptr);
              return nullptr;
            }),
          nullptr);
        auto [want, err] = co_await raftLog::slice(l, lo, hi, entryEncodingSize{18446744073709551615u});
        require::NoError(t, err, nullptr);
        require::Equal(t,
          want,
          got,
          slice<any>::of({"scan() and slice() mismatch on [%d, %d) @ %d"s, lo, hi, pageSize}));
      }
    }
  }

  // Test that the callback error is propagated to the caller.
  auto iters = int64_t{0};
  require::ErrorIs(t,
    errBreak,
    co_await raftLog::scan(l,
      offset + 1,
      half,
      entryEncodingSize{0},
      [=, &iters](slice<ptr<pb::Entry>>) mutable -> error {
        iters++;
        if (iters == 2) {
          return errBreak;
        }
        return nullptr;
      }),
    nullptr);
  require::Equal(t, int64_t{2}, iters, nullptr);

  // Test that we max out the limit, and not just always return a single entry.
  // NB: this test works only because the requested range length is even.
  require::NoError(t,
    co_await raftLog::scan(l,
      offset + 1,
      offset + 11,
      entrySize * entryEncodingSize{2},
      [=](slice<ptr<pb::Entry>> ents) mutable -> error {
        require::Len(t, ents, 2, nullptr);
        require::Equal(t, entrySize * entryEncodingSize{2}, entsSize(ents), nullptr);
        return nullptr;
      }),
    nullptr);
}

auto mustTerm(uint64_t term, error err) -> uint64_t {
  if (err != nullptr) {
    panic(err);
  }
  return term;
}

auto index::terms(index i, slice<uint64_t> terms) -> slice<ptr<pb::Entry>> {
  auto index = uint64_t(i);
  auto entries = eo::make_slice<ptr<pb::Entry>>(0, eo::len(terms));
  for (auto [_eo_range_key, term] : eo::range(terms)) {
    entries =
      eo::append(entries, {New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(term), .Index = New<uint64_t>(index)})});
    index++;
  }
  return entries;
}

auto index::termRange(index i, uint64_t from, uint64_t to) -> slice<ptr<pb::Entry>> {
  auto index = uint64_t(i);
  auto entries = eo::make_slice<ptr<pb::Entry>>(0, to - from);
  for (auto term = from; term < to; term++) {
    auto _eo_call_0 = pb::EntryType::Enum(pb::EntryNormal);
    entries = eo::append(entries,
      {New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(term), .Index = New<uint64_t>(index), .Type = _eo_call_0})});
    index++;
  }
  return entries;
}

} // namespace go_etcd_io_raft_v3
