//@L types_test.go:1
#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

auto TestEntryID(ptr<testing::T> t) -> func<> {
  // Some obvious checks first.
  require::Equal(t, entryID{.term = 5, .index = 10}, entryID{.term = 5, .index = 10}, nullptr);
  require::NotEqual(t, entryID{.term = 4, .index = 10}, entryID{.term = 5, .index = 10}, nullptr);
  require::NotEqual(t, entryID{.term = 5, .index = 9}, entryID{.term = 5, .index = 10}, nullptr);

  struct _eo_struct_0 {
    ptr<pb::Entry> entry{};
    entryID want{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  for (auto [_eo_range_key, tt] : eo::range(slice<_eo_struct_0>::of({
         _eo_struct_0{.entry = New<pb::Entry>(pb::Entry{}), .want = entryID{.term = 0, .index = 0}},
         _eo_struct_0{.entry = New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
                        .Index = New<uint64_t>(uint64_t{2}),
                        .Data = eo::bytes_from_string("data"s)}),
           .want = entryID{.term = 1, .index = 2}},
         _eo_struct_0{.entry = New<pb::Entry>(
                        pb::Entry{.Term = New<uint64_t>(uint64_t{10}), .Index = New<uint64_t>(uint64_t{123})}),
           .want = entryID{.term = 10, .index = 123}},
       }))) {
    require::Equal(t, tt.want, pbEntryID(tt.entry), nullptr);
  }
  co_return;
}

auto TestLogSlice(ptr<testing::T> t) -> func<> {
  auto id = [=](uint64_t index, uint64_t term) mutable -> entryID { return entryID{.term = term, .index = index}; };
  auto e = [=](uint64_t index, uint64_t term) mutable -> ptr<pb::Entry> {
    return New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(term), .Index = New<uint64_t>(index)});
  };
  struct _eo_struct_0 {
    uint64_t term{};
    entryID prev{};
    slice<ptr<pb::Entry>> entries{};

    bool notOk{};
    entryID last{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = id(0, 0);
  auto _eo_call_1 = id(123, 10);
  auto _eo_call_2 = id(123, 10);
  auto _eo_call_3 = id(123, 10);
  auto _eo_call_4 = id(123, 10);
  auto _eo_call_5 = id(123, 10);
  auto _eo_call_6 = id(123, 10);
  auto _eo_call_7 = e(1, 1);
  auto _eo_call_8 = e(1, 1);
  auto _eo_call_9 = id(1, 1);
  auto _eo_call_10 = e(1, 1);
  auto _eo_call_11 = id(1, 1);
  auto _eo_call_12 = e(2, 1);
  auto _eo_call_13 = e(3, 1);
  auto _eo_call_14 = e(4, 2);
  auto _eo_call_15 = id(1, 1);
  auto _eo_call_16 = e(2, 1);
  auto _eo_call_17 = e(3, 1);
  auto _eo_call_18 = e(4, 2);
  auto _eo_call_19 = id(1, 1);
  auto _eo_call_20 = e(2, 1);
  auto _eo_call_21 = e(3, 1);
  auto _eo_call_22 = e(4, 2);
  auto _eo_call_23 = id(4, 2);
  auto _eo_call_24 = id(123, 5);
  auto _eo_call_25 = e(111, 5);
  auto _eo_call_26 = id(123, 5);
  auto _eo_call_27 = e(124, 4);
  auto _eo_call_28 = id(123, 5);
  auto _eo_call_29 = e(234, 6);
  auto _eo_call_30 = id(123, 5);
  auto _eo_call_31 = e(124, 6);
  auto _eo_call_32 = id(124, 6);
  auto _eo_call_33 = id(12, 2);
  auto _eo_call_34 = e(13, 2);
  auto _eo_call_35 = e(12, 2);
  auto _eo_call_36 = id(12, 2);
  auto _eo_call_37 = e(13, 2);
  auto _eo_call_38 = e(15, 2);
  auto _eo_call_39 = id(12, 2);
  auto _eo_call_40 = e(13, 2);
  auto _eo_call_41 = e(14, 1);
  auto _eo_call_42 = id(12, 2);
  auto _eo_call_43 = e(13, 2);
  auto _eo_call_44 = e(14, 3);
  auto _eo_call_45 = id(14, 3);
  for (auto [_eo_range_key, tt] :
    eo::range(slice<_eo_struct_0>::of({
      // Empty "dummy" slice, starting at (0, 0) origin of the log.
      _eo_struct_0{.last = _eo_call_0},
      // Empty slice with a given prev ID. Valid only if term >= prev.term.
      _eo_struct_0{.prev = _eo_call_1, .notOk = true},
      _eo_struct_0{.term = 9, .prev = _eo_call_2, .notOk = true},
      _eo_struct_0{.term = 10, .prev = _eo_call_3, .last = _eo_call_4},
      _eo_struct_0{.term = 11, .prev = _eo_call_5, .last = _eo_call_6},
      // A single entry.
      _eo_struct_0{.term = 0, .entries = slice<ptr<pb::Entry>>::of({_eo_call_7}), .notOk = true},
      _eo_struct_0{.term = 1, .entries = slice<ptr<pb::Entry>>::of({_eo_call_8}), .last = _eo_call_9},
      _eo_struct_0{.term = 2, .entries = slice<ptr<pb::Entry>>::of({_eo_call_10}), .last = _eo_call_11},
      // Multiple entries.
      _eo_struct_0{.term = 2,
        .entries = slice<ptr<pb::Entry>>::of({_eo_call_12, _eo_call_13, _eo_call_14}),
        .notOk = true},
      _eo_struct_0{.term = 1,
        .prev = _eo_call_15,
        .entries = slice<ptr<pb::Entry>>::of({_eo_call_16, _eo_call_17, _eo_call_18}),
        .notOk = true},
      _eo_struct_0{.term = 2,
        .prev = _eo_call_19,
        .entries = slice<ptr<pb::Entry>>::of({_eo_call_20, _eo_call_21, _eo_call_22}),
        .last = _eo_call_23},
      // First entry inconsistent with prev.
      _eo_struct_0{.term = 10, .prev = _eo_call_24, .entries = slice<ptr<pb::Entry>>::of({_eo_call_25}), .notOk = true},
      _eo_struct_0{.term = 10, .prev = _eo_call_26, .entries = slice<ptr<pb::Entry>>::of({_eo_call_27}), .notOk = true},
      _eo_struct_0{.term = 10, .prev = _eo_call_28, .entries = slice<ptr<pb::Entry>>::of({_eo_call_29}), .notOk = true},
      _eo_struct_0{.term = 10,
        .prev = _eo_call_30,
        .entries = slice<ptr<pb::Entry>>::of({_eo_call_31}),
        .last = _eo_call_32},
      // Inconsistent entries.
      _eo_struct_0{.term = 10,
        .prev = _eo_call_33,
        .entries = slice<ptr<pb::Entry>>::of({_eo_call_34, _eo_call_35}),
        .notOk = true},
      _eo_struct_0{.term = 10,
        .prev = _eo_call_36,
        .entries = slice<ptr<pb::Entry>>::of({_eo_call_37, _eo_call_38}),
        .notOk = true},
      _eo_struct_0{.term = 10,
        .prev = _eo_call_39,
        .entries = slice<ptr<pb::Entry>>::of({_eo_call_40, _eo_call_41}),
        .notOk = true},
      _eo_struct_0{.term = 10,
        .prev = _eo_call_42,
        .entries = slice<ptr<pb::Entry>>::of({_eo_call_43, _eo_call_44}),
        .last = _eo_call_45},
    }))) {
    co_await testing::T::Run(t, ""s, [=](ptr<testing::T> t) mutable -> func<> {
      auto s = logSlice{.term = tt.term, .prev = tt.prev, .entries = tt.entries};
      require::Equal(t, tt.notOk, logSlice::valid(s) != nullptr, nullptr);
      if (!tt.notOk) {
        auto last = logSlice::lastEntryID(s);
        require::Equal(t, tt.last, last, nullptr);
        require::Equal(t, last.index, logSlice::lastIndex(s), nullptr);
      }
      co_return;
    });
  }
}

} // namespace go_etcd_io_raft_v3
