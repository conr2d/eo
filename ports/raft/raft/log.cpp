//@L log.go:1
#include "go.etcd.io/raft/v3/package.h"

#include <functional>
#include <memory>
#include <optional>

namespace go_etcd_io_raft_v3 {

namespace {

template<typename Query>
auto tryMemoryStorageQuery(const Storage& storage, Query query)
  -> std::optional<std::invoke_result_t<Query, ptr<MemoryStorage>>> {
  // Only the exact dynamic type can use this path. An embedding Storage may override the method.
  auto [ms, ok] = eo::type_assert_ok<ptr<MemoryStorage>>(storage);
  if (!ok || ms == nullptr || !ms->Mutex.TryLock()) {
    return std::nullopt;
  }
  const auto unlock = std::mem_fn(&sync::Mutex::Unlock);
  const auto lock = std::unique_ptr<sync::Mutex, decltype(unlock)>{&ms->Mutex, unlock};
  return query(eo::borrow(ms));
}

} // namespace

//@doc newLog
auto newLog(Storage storage, Logger logger) -> func<ptr<raftLog>> {
  co_return co_await newLogWithSize(storage, logger, entryEncodingSize{18446744073709551615u});
}

//@doc newLogWithSize
auto newLogWithSize(Storage storage, Logger logger, entryEncodingSize maxApplyingEntsSize) -> func<ptr<raftLog>> {
  auto [firstIndex, err] = co_await storage.FirstIndex();
  if (err != nullptr) {
    panic(err); // TODO(bdarnell)
  }
  uint64_t lastIndex{};
  std::tie(lastIndex, err) = co_await storage.LastIndex();
  if (err != nullptr) {
    panic(err); // TODO(bdarnell)
  }
  co_return New<raftLog>(raftLog{
    .storage = storage,
    .unstable =
      unstable{
        .offset = lastIndex + 1,
        .offsetInProgress = lastIndex + 1,
        .logger = logger,
      },

    //@L log.go:93
    .committed = firstIndex - 1,
    .applying = firstIndex - 1,
    .applied = firstIndex - 1,

    .logger = logger,
    .maxApplyingEntsSize = maxApplyingEntsSize,
  });
}

auto raftLog::String(ptr<raftLog> l) -> std::string {
  return fmt::Sprintf(
    "committed=%d, applied=%d, applying=%d, unstable.offset=%d, unstable.offsetInProgress=%d, len(unstable.Entries)=%d"s,
    l->committed,
    l->applied,
    l->applying,
    l->unstable.offset,
    l->unstable.offsetInProgress,
    eo::len(l->unstable.entries));
}

//@doc raftLog.maybeAppend
auto raftLog::maybeAppend(ptr<raftLog> l, logSlice a, uint64_t committed) -> func<std::tuple<uint64_t, bool>> {
  uint64_t lastnewi{};
  bool ok{};
  if (!co_await raftLog::matchTerm(l, a.prev)) {
    co_return std::tuple<uint64_t, bool>{0, false};
  }
  //@L log.go:113

  lastnewi = a.prev.index + uint64_t(eo::len(a.entries));
  auto ci = co_await raftLog::findConflict(l, a.entries);
  if (ci == 0) {
  } else if (ci <= l->committed) {
    l->logger.Panicf("entry %d conflict with committed entry [committed(%d)]"s, eo::slice<any>::of({ci, l->committed}));
  } else {
    auto offset = a.prev.index + 1;
    if (ci - offset > uint64_t(eo::len(a.entries))) {
      l->logger.Panicf("index, %d, is out of range [%d]"s, eo::slice<any>::of({ci - offset, eo::len(a.entries)}));
    }
    co_await raftLog::append(l, eo::subslice(a.entries, ci - offset));
  }
  co_await raftLog::commitTo(l, eo::min(committed, lastnewi));
  co_return std::tuple<uint64_t, bool>{lastnewi, true};
}

auto raftLog::append(ptr<raftLog> l, eo::slice<ptr<pb::Entry>> ents) -> func<uint64_t> {
  if (eo::len(ents) == 0) {
    co_return co_await raftLog::lastIndex(l);
  }
  if (auto after = pb::Entry::GetIndex(eo::borrow(eo::at(ents, 0))) - 1; after < l->committed) {
    l->logger.Panicf("after(%d) is out of range [committed(%d)]"s, eo::slice<any>::of({after, l->committed}));
  }
  _eo_package::unstable::truncateAndAppend(ptr(l, &l->unstable), ents);
  co_return co_await raftLog::lastIndex(l);
}

//@doc raftLog.findConflict
auto raftLog::findConflict(ptr<raftLog> l, eo::slice<ptr<pb::Entry>> ents) -> func<uint64_t> {
  for (auto i : eo::range(eo::len(ents))) {
    if (auto id = pbEntryID(eo::at(ents, i)); !co_await raftLog::matchTerm(l, id)) {
      if (id.index <= co_await raftLog::lastIndex(l)) {
        //@L log.go:158
        auto _eo_call_0 = co_await raftLog::term(l, id.index);
        auto _eo_call_1 = std::apply(
          [&](uint64_t _eo_arg_0, error _eo_arg_1) { return raftLog::zeroTermOnOutOfBounds(l, _eo_arg_0, _eo_arg_1); },
          _eo_call_0);
        l->logger.Infof("found conflict at index %d [existing term: %d, conflicting term: %d]"s,
          eo::slice<any>::of({id.index, _eo_call_1, id.term}));
      }
      co_return id.index;
    }
  }
  co_return 0;
}

//@doc raftLog.findConflictByTerm
auto raftLog::findConflictByTerm(
  ptr<raftLog> l, uint64_t index, uint64_t term) -> func<std::tuple<uint64_t, uint64_t>> {
  for (; index > 0; index--) {
    //@L log.go:184
    if (auto [ourTerm, err] = co_await raftLog::term(l, index); err != nullptr) {
      co_return std::tuple<uint64_t, uint64_t>{index, 0};
    } else if (ourTerm <= term) {
      co_return std::tuple<uint64_t, uint64_t>{index, ourTerm};
    }
  }
  co_return std::tuple<uint64_t, uint64_t>{0, 0};
}

//@doc raftLog.nextUnstableEnts
auto raftLog::nextUnstableEnts(ptr<raftLog> l) -> eo::slice<ptr<pb::Entry>> {
  return _eo_package::unstable::nextEntries(ptr(l, &l->unstable));
}

//@doc raftLog.hasNextUnstableEnts
auto raftLog::hasNextUnstableEnts(ptr<raftLog> l) -> bool {
  return eo::len(raftLog::nextUnstableEnts(l)) > 0;
}

//@doc raftLog.hasNextOrInProgressUnstableEnts
auto raftLog::hasNextOrInProgressUnstableEnts(ptr<raftLog> l) -> bool {
  return eo::len(l->unstable.entries) > 0;
}

//@doc raftLog.nextCommittedEnts
auto raftLog::nextCommittedEnts(ptr<raftLog> l, bool allowUnstable) -> func<eo::slice<ptr<pb::Entry>>> {
  eo::slice<ptr<pb::Entry>> ents{};
  if (l->applyingEntsPaused) {
    //@L log.go:222
    co_return nullptr;
  }
  if (raftLog::hasNextOrInProgressSnapshot(l)) {
    //@L log.go:226
    co_return nullptr;
  }
  auto lo = l->applying + 1;
  auto hi = raftLog::maxAppliableIndex(l, allowUnstable) + 1; // [lo, hi)
  if (lo >= hi) {
    //@L log.go:231
    co_return nullptr;
  }
  auto maxSize = l->maxApplyingEntsSize - l->applyingEntsSize;
  if (maxSize <= entryEncodingSize{0}) {
    l->logger.Panicf("applying entry size (%d-%d)=%d not positive"s,
      eo::slice<any>::of({l->maxApplyingEntsSize, l->applyingEntsSize, maxSize}));
  }
  error err{};
  std::tie(ents, err) = co_await raftLog::slice(l, lo, hi, maxSize);
  if (err != nullptr) {
    l->logger.Panicf("unexpected error when getting unapplied entries (%v)"s, eo::slice<any>::of({err}));
  }
  co_return ents;
}

//@doc raftLog.hasNextCommittedEnts
auto raftLog::hasNextCommittedEnts(ptr<raftLog> l, bool allowUnstable) -> bool {
  if (l->applyingEntsPaused) {
    //@L log.go:250
    return false;
  }
  if (raftLog::hasNextOrInProgressSnapshot(l)) {
    //@L log.go:254
    return false;
  }
  auto lo = l->applying + 1;
  auto hi = raftLog::maxAppliableIndex(l, allowUnstable) + 1; // [lo, hi)
  return lo < hi;
}

//@doc raftLog.maxAppliableIndex
auto raftLog::maxAppliableIndex(ptr<raftLog> l, bool allowUnstable) -> uint64_t {
  auto hi = l->committed;
  if (!allowUnstable) {
    hi = eo::min(hi, l->unstable.offset - 1);
  }
  return hi;
}

//@doc raftLog.nextUnstableSnapshot
auto raftLog::nextUnstableSnapshot(ptr<raftLog> l) -> ptr<pb::Snapshot> {
  return _eo_package::unstable::nextSnapshot(ptr(l, &l->unstable));
}

//@doc raftLog.hasNextUnstableSnapshot
auto raftLog::hasNextUnstableSnapshot(ptr<raftLog> l) -> bool {
  return _eo_package::unstable::nextSnapshot(ptr(l, &l->unstable)) != nullptr;
}

//@doc raftLog.hasNextOrInProgressSnapshot
auto raftLog::hasNextOrInProgressSnapshot(ptr<raftLog> l) -> bool {
  return l->unstable.snapshot != nullptr;
}

auto raftLog::snapshot(ptr<raftLog> l) -> func<std::tuple<ptr<pb::Snapshot>, error>> {
  if (l->unstable.snapshot != nullptr) {
    co_return std::tuple<ptr<pb::Snapshot>, error>{
      eo::type_assert<ptr<pb::Snapshot>>(proto::Clone(l->unstable.snapshot)),
      nullptr};
  }
  co_return co_await l->storage.Snapshot();
}

auto raftLog::firstIndex(ptr<raftLog> l) -> func<uint64_t> {
  if (auto [i, ok] = _eo_package::unstable::maybeFirstIndex(ptr(l, &l->unstable)); ok) {
    co_return i;
  }
  if (auto i = tryMemoryStorageQuery(l->storage, [](ptr<MemoryStorage> ms) {
        ++ms->callStats.firstIndex;
        return MemoryStorage::firstIndex(std::move(ms));
      })) {
    co_return *i;
  }
  auto [index, err] = co_await l->storage.FirstIndex();
  if (err != nullptr) {
    panic(err); // TODO(bdarnell)
  }
  co_return index;
}

auto raftLog::lastIndex(ptr<raftLog> l) -> func<uint64_t> {
  if (auto [i, ok] = _eo_package::unstable::maybeLastIndex(ptr(l, &l->unstable)); ok) {
    co_return i;
  }
  if (auto i = tryMemoryStorageQuery(l->storage, [](ptr<MemoryStorage> ms) {
        ++ms->callStats.lastIndex;
        return MemoryStorage::lastIndex(std::move(ms));
      })) {
    co_return *i;
  }
  auto [i, err] = co_await l->storage.LastIndex();
  if (err != nullptr) {
    panic(err); // TODO(bdarnell)
  }
  co_return i;
}

auto raftLog::commitTo(ptr<raftLog> l, uint64_t tocommit) -> func<> {
  //@L log.go:323
  if (l->committed < tocommit) {
    if (co_await raftLog::lastIndex(l) < tocommit) {
      auto _eo_call_0 = co_await raftLog::lastIndex(l);
      l->logger.Panicf("tocommit(%d) is out of range [lastIndex(%d)]. Was the raft log corrupted, truncated, or lost?"s,
        eo::slice<any>::of({tocommit, _eo_call_0}));
    }
    l->committed = tocommit;
  }
}

void raftLog::appliedTo(ptr<raftLog> l, uint64_t i, entryEncodingSize size) {
  if (l->committed < i || i < l->applied) {
    l->logger.Panicf("applied(%d) is out of range [prevApplied(%d), committed(%d)]"s,
      eo::slice<any>::of({i, l->applied, l->committed}));
  }
  l->applied = i;
  l->applying = eo::max(l->applying, i);
  if (l->applyingEntsSize > size) {
    l->applyingEntsSize -= size;
  } else {
    //@L log.go:341
    l->applyingEntsSize = entryEncodingSize{0};
  }
  l->applyingEntsPaused = l->applyingEntsSize >= l->maxApplyingEntsSize;
}

void raftLog::acceptApplying(ptr<raftLog> l, uint64_t i, entryEncodingSize size, bool allowUnstable) {
  if (l->committed < i) {
    l->logger.Panicf("applying(%d) is out of range [prevApplying(%d), committed(%d)]"s,
      eo::slice<any>::of({i, l->applying, l->committed}));
  }
  l->applying = i;
  l->applyingEntsSize += size;
  //@L log.go:353
  l->applyingEntsPaused =
    l->applyingEntsSize >= l->maxApplyingEntsSize || i < raftLog::maxAppliableIndex(l, allowUnstable);
}

void raftLog::stableTo(ptr<raftLog> l, entryID id) {
  _eo_package::unstable::stableTo(ptr(l, &l->unstable), id);
}

void raftLog::stableSnapTo(ptr<raftLog> l, uint64_t i) {
  _eo_package::unstable::stableSnapTo(ptr(l, &l->unstable), i);
}

//@doc raftLog.acceptUnstable
void raftLog::acceptUnstable(ptr<raftLog> l) {
  _eo_package::unstable::acceptInProgress(ptr(l, &l->unstable));
}

//@doc raftLog.lastEntryID
auto raftLog::lastEntryID(ptr<raftLog> l) -> func<entryID> {
  auto index = co_await raftLog::lastIndex(l);
  auto [t, err] = co_await raftLog::term(l, index);
  if (err != nullptr) {
    l->logger.Panicf("unexpected error when getting the last term at %d: %v"s, eo::slice<any>::of({index, err}));
  }
  co_return entryID{.term = t, .index = index};
}

auto raftLog::term(ptr<raftLog> l, uint64_t i) -> func<std::tuple<uint64_t, error>> {
  //@L log.go:388
  if (auto [t, ok] = _eo_package::unstable::maybeTerm(ptr(l, &l->unstable), i); ok) {
    co_return std::tuple<uint64_t, error>{t, nullptr};
  }

  //@L log.go:395
  if (i + 1 < co_await raftLog::firstIndex(l)) {
    co_return std::tuple<uint64_t, error>{0, ErrCompacted};
  }
  if (i > co_await raftLog::lastIndex(l)) {
    co_return std::tuple<uint64_t, error>{0, ErrUnavailable};
  }

  uint64_t t{};
  error err;
  if (auto result = tryMemoryStorageQuery(l->storage, [i](ptr<MemoryStorage> ms) {
        return MemoryStorage::termLocked(std::move(ms), i);
      })) {
    std::tie(t, err) = std::move(*result);
  } else {
    std::tie(t, err) = co_await l->storage.Term(i);
  }
  if (err == nullptr) {
    co_return std::tuple<uint64_t, error>{t, nullptr};
  }
  if (err == ErrCompacted || err == ErrUnavailable) {
    co_return std::tuple<uint64_t, error>{0, err};
  }
  panic(err); // TODO(bdarnell)
}

auto raftLog::entries(
  ptr<raftLog> l, uint64_t i, entryEncodingSize maxSize) -> func<std::tuple<eo::slice<ptr<pb::Entry>>, error>> {
  if (i > co_await raftLog::lastIndex(l)) {
    co_return std::tuple<eo::slice<ptr<pb::Entry>>, error>{nullptr, nullptr};
  }
  co_return co_await raftLog::slice(l, i, co_await raftLog::lastIndex(l) + 1, maxSize);
}

//@doc raftLog.allEntries
auto raftLog::allEntries(ptr<raftLog> l) -> func<eo::slice<ptr<pb::Entry>>> {
  auto [ents, err] =
    co_await raftLog::entries(l, co_await raftLog::firstIndex(l), entryEncodingSize{18446744073709551615u});
  if (err == nullptr) {
    co_return ents;
  }
  if (err == ErrCompacted) { // try again if there was a racing compaction
    co_return co_await raftLog::allEntries(l);
  }
  //@L log.go:431
  panic(err);
}

//@doc raftLog.isUpToDate
auto raftLog::isUpToDate(ptr<raftLog> l, entryID their) -> func<bool> {
  auto our = co_await raftLog::lastEntryID(l);
  co_return their.term > our.term || their.term == our.term&& their.index >= our.index;
}

auto raftLog::matchTerm(ptr<raftLog> l, entryID id) -> func<bool> {
  auto [t, err] = co_await raftLog::term(l, id.index);
  if (err != nullptr) {
    co_return false;
  }
  co_return t == id.term;
}

auto raftLog::maybeCommit(ptr<raftLog> l, entryID at) -> func<bool> {
  //@L log.go:456
  auto _eo_call_0 = at.term != 0 && at.index > l->committed;
  if (_eo_call_0) {
    _eo_call_0 = co_await raftLog::matchTerm(l, at);
  }
  if (_eo_call_0) {
    co_await raftLog::commitTo(l, at.index);
    co_return true;
  }
  co_return false;
}

void raftLog::restore(ptr<raftLog> l, ptr<pb::Snapshot> s) {
  auto _eo_call_0 = pb::Snapshot::GetMetadata(s);
  auto _eo_call_1 = pb::SnapshotMetadata::GetIndex(eo::borrow(_eo_call_0));
  auto _eo_call_2 = pb::Snapshot::GetMetadata(s);
  auto _eo_call_3 = pb::SnapshotMetadata::GetTerm(eo::borrow(_eo_call_2));
  l->logger.Infof("log [%s] starts to restore snapshot [index: %d, term: %d]"s,
    eo::slice<any>::of({l, _eo_call_1, _eo_call_3}));
  l->committed = pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(s));
  _eo_package::unstable::restore(ptr(l, &l->unstable), s);
}

//@doc raftLog.scan
auto raftLog::scan(ptr<raftLog> l,
  uint64_t lo,
  uint64_t hi,
  entryEncodingSize pageSize,
  fn<error(eo::slice<ptr<pb::Entry>>)> v) -> func<error> {
  while (lo < hi) {
    auto [ents, err] = co_await raftLog::slice(l, lo, hi, pageSize);
    if (err != nullptr) {
      co_return err;
    } else if (eo::len(ents) == 0) {
      co_return fmt::Errorf("got 0 entries in [%d, %d)"s, lo, hi);
    }
    if (auto err = v(ents); err != nullptr) {
      co_return err;
    }
    lo += uint64_t(eo::len(ents));
  }
  co_return nullptr;
}

//@doc raftLog.slice
auto raftLog::slice(ptr<raftLog> l,
  uint64_t lo,
  uint64_t hi,
  entryEncodingSize maxSize) -> func<std::tuple<eo::slice<ptr<pb::Entry>>, error>> {
  if (auto err = co_await raftLog::mustCheckOutOfBounds(l, lo, hi); err != nullptr) {
    co_return std::tuple<eo::slice<ptr<pb::Entry>>, error>{nullptr, err};
  }
  if (lo == hi) {
    co_return std::tuple<eo::slice<ptr<pb::Entry>>, error>{nullptr, nullptr};
  }
  if (lo >= l->unstable.offset) {
    auto ents = limitSize(_eo_package::unstable::slice(ptr(l, &l->unstable), lo, hi), maxSize);
    //@L log.go:508
    co_return std::tuple<eo::slice<ptr<pb::Entry>>, error>{eo::subslice(ents, 0, eo::len(ents), eo::len(ents)),
      nullptr};
  }

  auto cut = eo::min(hi, l->unstable.offset);
  auto [ents, err] = co_await l->storage.Entries(lo, cut, uint64_t(maxSize));
  if (err == ErrCompacted) {
    co_return std::tuple<eo::slice<ptr<pb::Entry>>, error>{nullptr, err};
  } else if (err == ErrUnavailable) {
    l->logger.Panicf("entries[%d:%d) is unavailable from storage"s, eo::slice<any>::of({lo, cut}));
  } else if (err != nullptr) {
    panic(err); // TODO(pavelkalinnikov): handle errors uniformly
  }
  if (hi <= l->unstable.offset) {
    co_return std::tuple<eo::slice<ptr<pb::Entry>>, error>{ents, nullptr};
  }

  //@L log.go:526
  if (uint64_t(eo::len(ents)) < cut - lo) {
    co_return std::tuple<eo::slice<ptr<pb::Entry>>, error>{ents, nullptr};
  }
  //@L log.go:532
  auto size = entsSize(ents);
  if (size >= maxSize) {
    co_return std::tuple<eo::slice<ptr<pb::Entry>>, error>{ents, nullptr};
  }

  auto unstable = limitSize(_eo_package::unstable::slice(ptr(l, &l->unstable), l->unstable.offset, hi), maxSize - size);
  //@L log.go:540
  if (eo::len(unstable) == 1 && size + entsSize(unstable) > maxSize) {
    co_return std::tuple<eo::slice<ptr<pb::Entry>>, error>{ents, nullptr};
  }
  //@L log.go:545
  co_return std::tuple<eo::slice<ptr<pb::Entry>>, error>{extend(ents, unstable), nullptr};
}

//@doc raftLog.mustCheckOutOfBounds
auto raftLog::mustCheckOutOfBounds(ptr<raftLog> l, uint64_t lo, uint64_t hi) -> func<error> {
  if (lo > hi) {
    l->logger.Panicf("invalid slice %d > %d"s, eo::slice<any>::of({lo, hi}));
  }
  auto fi = co_await raftLog::firstIndex(l);
  if (lo < fi) {
    co_return ErrCompacted;
  }

  auto length = co_await raftLog::lastIndex(l) + 1 - fi;
  if (hi > fi + length) {
    auto _eo_call_0 = co_await raftLog::lastIndex(l);
    l->logger.Panicf("slice[%d,%d) out of bound [%d,%d]"s, eo::slice<any>::of({lo, hi, fi, _eo_call_0}));
  }
  co_return nullptr;
}

auto raftLog::zeroTermOnOutOfBounds(ptr<raftLog> l, uint64_t t, error err) -> uint64_t {
  if (err == nullptr) {
    return t;
  }
  if (err == ErrCompacted || err == ErrUnavailable) {
    return 0;
  }
  l->logger.Panicf("unexpected error (%v)"s, eo::slice<any>::of({err}));
  return 0;
}

} // namespace go_etcd_io_raft_v3
