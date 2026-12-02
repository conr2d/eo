//@L storage.go:1
#include "go.etcd.io/raft/v3/package.h"

namespace go_etcd_io_raft_v3 {

auto Storage::InitialState() const -> std::tuple<ptr<pb::HardState>, ptr<pb::ConfState>, error> {
  return _eo_call<&Storage::InitialState>();
}

auto Storage::Entries(
  uint64_t lo, uint64_t hi, uint64_t maxSize) const -> func<std::tuple<slice<ptr<pb::Entry>>, error>> {
  return _eo_call<&Storage::Entries>(lo, hi, maxSize);
}

auto Storage::Term(uint64_t i) const -> func<std::tuple<uint64_t, error>> {
  return _eo_call<&Storage::Term>(i);
}

auto Storage::LastIndex() const -> func<std::tuple<uint64_t, error>> {
  return _eo_call<&Storage::LastIndex>();
}

auto Storage::FirstIndex() const -> func<std::tuple<uint64_t, error>> {
  return _eo_call<&Storage::FirstIndex>();
}

auto Storage::Snapshot() const -> func<std::tuple<ptr<pb::Snapshot>, error>> {
  return _eo_call<&Storage::Snapshot>();
}

auto MemoryStorage::Lock(ptr<MemoryStorage> _eo_receiver) -> func<> {
  return _eo_receiver->Mutex.Lock();
}

auto MemoryStorage::TryLock(ptr<MemoryStorage> _eo_receiver) -> bool {
  return _eo_receiver->Mutex.TryLock();
}

void MemoryStorage::Unlock(ptr<MemoryStorage> _eo_receiver) {
  return _eo_receiver->Mutex.Unlock();
}

//@doc NewMemoryStorage
auto NewMemoryStorage() -> ptr<MemoryStorage> {
  auto ms = New<MemoryStorage>(MemoryStorage{
    //@L storage.go:121
    .ents = slice<ptr<pb::Entry>>::of({New<pb::Entry>(pb::Entry{})}),
  });
  ms->snapshot = pb::EnsureSnapshot(ms->snapshot);
  return ms;
}

//@doc MemoryStorage.InitialState
auto MemoryStorage::InitialState(ptr<MemoryStorage> ms) -> std::tuple<ptr<pb::HardState>, ptr<pb::ConfState>, error> {
  ms->callStats.initialState++;
  auto cs = pb::SnapshotMetadata::GetConfState(pb::Snapshot::GetMetadata(ms->snapshot));
  cs = pb::EnsureConfState(cs);
  return {ms->hardState, cs, nullptr};
}

//@doc MemoryStorage.SetHardState
auto MemoryStorage::SetHardState(ptr<MemoryStorage> ms, ptr<pb::HardState> st) -> func<error> {
  error _eo_result_0{};
  eo_defer_scope;
  co_await ms->Mutex.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(ms, &ms->Mutex);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });
    ms->hardState = st;
    _eo_result_0 = nullptr;
    eo_defer_run;
    co_return _eo_result_0;
  } catch (...) {
    eo_defer_panic;
  }
  co_return _eo_result_0;
}

//@doc MemoryStorage.Entries
auto MemoryStorage::Entries(
  ptr<MemoryStorage> ms, uint64_t lo, uint64_t hi, uint64_t maxSize) -> func<std::tuple<slice<ptr<pb::Entry>>, error>> {
  slice<ptr<pb::Entry>> _eo_result_0{};
  error _eo_result_1{};
  eo_defer_scope;
  co_await ms->Mutex.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(ms, &ms->Mutex);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });
    ms->callStats.entries++;
    auto offset = pb::Entry::GetIndex(eo::at(ms->ents, 0));
    if (lo <= offset) {
      std::tie(_eo_result_0, _eo_result_1) = std::tuple<slice<ptr<pb::Entry>>, error>{nullptr, ErrCompacted};
      eo_defer_run;
      co_return std::tuple<slice<ptr<pb::Entry>>, error>{_eo_result_0, _eo_result_1};
    }
    if (hi > MemoryStorage::lastIndex(ms) + 1) {
      auto _eo_call_0 = getLogger();
      auto _eo_call_1 = MemoryStorage::lastIndex(ms);
      _eo_call_0.Panicf("entries' hi(%d) is out of bound lastindex(%d)"s, slice<any>::of({hi, _eo_call_1}));
    }
    //@L storage.go:156
    if (eo::len(ms->ents) == 1) {
      std::tie(_eo_result_0, _eo_result_1) = std::tuple<slice<ptr<pb::Entry>>, error>{nullptr, ErrUnavailable};
      eo_defer_run;
      co_return std::tuple<slice<ptr<pb::Entry>>, error>{_eo_result_0, _eo_result_1};
    }

    auto ents = limitSize(eo::subslice(ms->ents, lo - offset, hi - offset), entryEncodingSize(maxSize));
    //@L storage.go:162
    std::tie(_eo_result_0, _eo_result_1) =
      std::tuple<slice<ptr<pb::Entry>>, error>{eo::subslice(ents, 0, eo::len(ents), eo::len(ents)), nullptr};
    eo_defer_run;
    co_return std::tuple<slice<ptr<pb::Entry>>, error>{_eo_result_0, _eo_result_1};
  } catch (...) {
    eo_defer_panic;
  }
  co_return std::tuple<slice<ptr<pb::Entry>>, error>{_eo_result_0, _eo_result_1};
}

//@doc MemoryStorage.Term
auto MemoryStorage::Term(ptr<MemoryStorage> ms, uint64_t i) -> func<std::tuple<uint64_t, error>> {
  uint64_t _eo_result_0{};
  error _eo_result_1{};
  eo_defer_scope;
  co_await ms->Mutex.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(ms, &ms->Mutex);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });
    ms->callStats.term++;
    auto offset = pb::Entry::GetIndex(eo::at(ms->ents, 0));
    if (i < offset) {
      std::tie(_eo_result_0, _eo_result_1) = std::tuple<uint64_t, error>{0, ErrCompacted};
      eo_defer_run;
      co_return std::tuple<uint64_t, error>{_eo_result_0, _eo_result_1};
    }
    if (int64_t(i - offset) >= eo::len(ms->ents)) {
      std::tie(_eo_result_0, _eo_result_1) = std::tuple<uint64_t, error>{0, ErrUnavailable};
      eo_defer_run;
      co_return std::tuple<uint64_t, error>{_eo_result_0, _eo_result_1};
    }
    std::tie(_eo_result_0, _eo_result_1) =
      std::tuple<uint64_t, error>{pb::Entry::GetTerm(eo::at(ms->ents, i - offset)), nullptr};
    eo_defer_run;
    co_return std::tuple<uint64_t, error>{_eo_result_0, _eo_result_1};
  } catch (...) {
    eo_defer_panic;
  }
  co_return std::tuple<uint64_t, error>{_eo_result_0, _eo_result_1};
}

//@doc MemoryStorage.LastIndex
auto MemoryStorage::LastIndex(ptr<MemoryStorage> ms) -> func<std::tuple<uint64_t, error>> {
  uint64_t _eo_result_0{};
  error _eo_result_1{};
  eo_defer_scope;
  co_await ms->Mutex.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(ms, &ms->Mutex);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });
    ms->callStats.lastIndex++;
    std::tie(_eo_result_0, _eo_result_1) = std::tuple<uint64_t, error>{MemoryStorage::lastIndex(ms), nullptr};
    eo_defer_run;
    co_return std::tuple<uint64_t, error>{_eo_result_0, _eo_result_1};
  } catch (...) {
    eo_defer_panic;
  }
  co_return std::tuple<uint64_t, error>{_eo_result_0, _eo_result_1};
}

auto MemoryStorage::lastIndex(ptr<MemoryStorage> ms) -> uint64_t {
  auto _eo_call_0 = pb::Entry::GetIndex(eo::at(ms->ents, 0));
  return _eo_call_0 + uint64_t(eo::len(ms->ents)) - 1;
}

//@doc MemoryStorage.FirstIndex
auto MemoryStorage::FirstIndex(ptr<MemoryStorage> ms) -> func<std::tuple<uint64_t, error>> {
  uint64_t _eo_result_0{};
  error _eo_result_1{};
  eo_defer_scope;
  co_await ms->Mutex.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(ms, &ms->Mutex);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });
    ms->callStats.firstIndex++;
    std::tie(_eo_result_0, _eo_result_1) = std::tuple<uint64_t, error>{MemoryStorage::firstIndex(ms), nullptr};
    eo_defer_run;
    co_return std::tuple<uint64_t, error>{_eo_result_0, _eo_result_1};
  } catch (...) {
    eo_defer_panic;
  }
  co_return std::tuple<uint64_t, error>{_eo_result_0, _eo_result_1};
}

auto MemoryStorage::firstIndex(ptr<MemoryStorage> ms) -> uint64_t {
  return pb::Entry::GetIndex(eo::at(ms->ents, 0)) + 1;
}

//@doc MemoryStorage.Snapshot
auto MemoryStorage::Snapshot(ptr<MemoryStorage> ms) -> func<std::tuple<ptr<pb::Snapshot>, error>> {
  ptr<pb::Snapshot> _eo_result_0{};
  error _eo_result_1{};
  eo_defer_scope;
  co_await ms->Mutex.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(ms, &ms->Mutex);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });
    ms->callStats.snapshot++;
    ms->snapshot = pb::EnsureSnapshot(ms->snapshot);
    std::tie(_eo_result_0, _eo_result_1) =
      std::tuple<ptr<pb::Snapshot>, error>{eo::type_assert<ptr<pb::Snapshot>>(proto::Clone(ms->snapshot)), nullptr};
    eo_defer_run;
    co_return std::tuple<ptr<pb::Snapshot>, error>{_eo_result_0, _eo_result_1};
  } catch (...) {
    eo_defer_panic;
  }
  co_return std::tuple<ptr<pb::Snapshot>, error>{_eo_result_0, _eo_result_1};
}

//@doc MemoryStorage.ApplySnapshot
auto MemoryStorage::ApplySnapshot(ptr<MemoryStorage> ms, ptr<pb::Snapshot> snap) -> func<error> {
  error _eo_result_0{};
  eo_defer_scope;
  co_await ms->Mutex.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(ms, &ms->Mutex);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });

    snap = pb::EnsureSnapshot(snap);

    //@L storage.go:224
    auto msIndex = pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(ms->snapshot));
    auto snapIndex = pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(snap));
    //@L storage.go:227
    if (msIndex != 0 && msIndex >= snapIndex) {
      _eo_result_0 = ErrSnapOutOfDate;
      eo_defer_run;
      co_return _eo_result_0;
    }

    ms->snapshot = eo::type_assert<ptr<pb::Snapshot>>(proto::Clone(snap));
    auto _eo_call_0 = pb::Snapshot::GetMetadata(snap);
    auto _eo_call_1 = pb::SnapshotMetadata::GetTerm(_eo_call_0);
    auto _eo_call_2 = pb::Snapshot::GetMetadata(snap);
    auto _eo_call_3 = pb::SnapshotMetadata::GetIndex(_eo_call_2);
    ms->ents = slice<ptr<pb::Entry>>::of(
      {New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(_eo_call_1), .Index = New<uint64_t>(_eo_call_3)})});
    _eo_result_0 = nullptr;
    eo_defer_run;
    co_return _eo_result_0;
  } catch (...) {
    eo_defer_panic;
  }
  co_return _eo_result_0;
}

//@doc MemoryStorage.CreateSnapshot
auto MemoryStorage::CreateSnapshot(ptr<MemoryStorage> ms,
  uint64_t i,
  ptr<pb::ConfState> cs,
  slice<uint8_t> data) -> func<std::tuple<ptr<pb::Snapshot>, error>> {
  ptr<pb::Snapshot> _eo_result_0{};
  error _eo_result_1{};
  eo_defer_scope;
  co_await ms->Mutex.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(ms, &ms->Mutex);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });
    if (i <= pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(ms->snapshot))) {
      std::tie(_eo_result_0, _eo_result_1) = std::tuple<ptr<pb::Snapshot>, error>{nullptr, ErrSnapOutOfDate};
      eo_defer_run;
      co_return std::tuple<ptr<pb::Snapshot>, error>{_eo_result_0, _eo_result_1};
    }

    auto offset = pb::Entry::GetIndex(eo::at(ms->ents, 0));
    if (i > MemoryStorage::lastIndex(ms)) {
      auto _eo_call_0 = getLogger();
      auto _eo_call_1 = MemoryStorage::lastIndex(ms);
      _eo_call_0.Panicf("snapshot %d is out of bound lastindex(%d)"s, slice<any>::of({i, _eo_call_1}));
    }

    ms->snapshot = pb::EnsureSnapshot(ms->snapshot);
    ms->snapshot->Metadata->Index = New<uint64_t>(i);
    ms->snapshot->Metadata->Term = New<uint64_t>(pb::Entry::GetTerm(eo::at(ms->ents, i - offset)));
    if (cs != nullptr) {
      ms->snapshot->Metadata->ConfState = eo::type_assert<ptr<pb::ConfState>>(proto::Clone(cs));
    }
    ms->snapshot->Data = data;
    std::tie(_eo_result_0, _eo_result_1) =
      std::tuple<ptr<pb::Snapshot>, error>{eo::type_assert<ptr<pb::Snapshot>>(proto::Clone(ms->snapshot)), nullptr};
    eo_defer_run;
    co_return std::tuple<ptr<pb::Snapshot>, error>{_eo_result_0, _eo_result_1};
  } catch (...) {
    eo_defer_panic;
  }
  co_return std::tuple<ptr<pb::Snapshot>, error>{_eo_result_0, _eo_result_1};
}

//@doc MemoryStorage.Compact
auto MemoryStorage::Compact(ptr<MemoryStorage> ms, uint64_t compactIndex) -> func<error> {
  error _eo_result_0{};
  eo_defer_scope;
  co_await ms->Mutex.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(ms, &ms->Mutex);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });
    auto offset = pb::Entry::GetIndex(eo::at(ms->ents, 0));
    if (compactIndex <= offset) {
      _eo_result_0 = ErrCompacted;
      eo_defer_run;
      co_return _eo_result_0;
    }
    if (compactIndex > MemoryStorage::lastIndex(ms)) {
      auto _eo_call_0 = getLogger();
      auto _eo_call_1 = MemoryStorage::lastIndex(ms);
      _eo_call_0.Panicf("compact %d is out of bound lastindex(%d)"s, slice<any>::of({compactIndex, _eo_call_1}));
    }

    auto i = compactIndex - offset;
    //@L storage.go:280
    auto ents = eo::make_slice<ptr<pb::Entry>>(1, uint64_t(eo::len(ms->ents)) - i);
    auto _eo_call_2 = pb::Entry::GetIndex(eo::at(ms->ents, i));
    auto _eo_call_3 = pb::Entry::GetTerm(eo::at(ms->ents, i));
    eo::at(ents, 0) = New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(_eo_call_3), .Index = New<uint64_t>(_eo_call_2)});
    ents = eo::append_slice(ents, eo::subslice(ms->ents, i + 1));
    ms->ents = ents;
    _eo_result_0 = nullptr;
    eo_defer_run;
    co_return _eo_result_0;
  } catch (...) {
    eo_defer_panic;
  }
  co_return _eo_result_0;
}

//@doc MemoryStorage.Append
auto MemoryStorage::Append(ptr<MemoryStorage> ms, slice<ptr<pb::Entry>> entries) -> func<error> {
  error _eo_result_0{};
  if (eo::len(entries) == 0) {
    co_return nullptr;
  }

  eo_defer_scope;
  co_await ms->Mutex.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(ms, &ms->Mutex);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });

    auto first = MemoryStorage::firstIndex(ms);
    auto _eo_call_0 = pb::Entry::GetIndex(eo::at(entries, 0));
    auto last = _eo_call_0 + uint64_t(eo::len(entries)) - 1;

    //@L storage.go:304
    if (last < first) {
      _eo_result_0 = nullptr;
      eo_defer_run;
      co_return _eo_result_0;
    }
    //@L storage.go:308
    if (first > pb::Entry::GetIndex(eo::at(entries, 0))) {
      auto _eo_call_1 = pb::Entry::GetIndex(eo::at(entries, 0));
      entries = eo::subslice(entries, first - _eo_call_1);
    }

    auto _eo_call_2 = pb::Entry::GetIndex(eo::at(entries, 0));
    auto _eo_call_3 = pb::Entry::GetIndex(eo::at(ms->ents, 0));
    auto offset = _eo_call_2 - _eo_call_3;
    if (uint64_t(eo::len(ms->ents)) > offset) {
      //@L storage.go:316
      ms->ents = eo::append_slice(eo::subslice(ms->ents, 0, offset, offset), entries);
    } else if (uint64_t(eo::len(ms->ents)) == offset) {
      ms->ents = eo::append_slice(ms->ents, entries);
    } else {
      auto _eo_call_4 = getLogger();
      auto _eo_call_5 = MemoryStorage::lastIndex(ms);
      auto _eo_call_6 = pb::Entry::GetIndex(eo::at(entries, 0));
      _eo_call_4.Panicf("missing log entry [last: %d, append at: %d]"s, slice<any>::of({_eo_call_5, _eo_call_6}));
    }
    _eo_result_0 = nullptr;
    eo_defer_run;
    co_return _eo_result_0;
  } catch (...) {
    eo_defer_panic;
  }
  co_return _eo_result_0;
}

} // namespace go_etcd_io_raft_v3
