//@L log_unstable.go:1
#include "go.etcd.io/raft/v3/package.h"

namespace go_etcd_io_raft_v3 {

//@doc unstable.maybeFirstIndex
auto unstable::maybeFirstIndex(ptr<unstable> u) -> std::tuple<uint64_t, bool> {
  if (u->snapshot != nullptr) {
    return {pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(u->snapshot)) + 1, true};
  }
  return {0, false};
}

//@doc unstable.maybeLastIndex
auto unstable::maybeLastIndex(ptr<unstable> u) -> std::tuple<uint64_t, bool> {
  if (auto l = eo::len(u->entries); l != 0) {
    return {u->offset + uint64_t(l) - 1, true};
  }
  if (u->snapshot != nullptr) {
    return {pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(u->snapshot)), true};
  }
  return {0, false};
}

//@doc unstable.maybeTerm
auto unstable::maybeTerm(ptr<unstable> u, uint64_t i) -> std::tuple<uint64_t, bool> {
  if (i < u->offset) {
    if (u->snapshot != nullptr && pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(u->snapshot)) == i) {
      return {pb::SnapshotMetadata::GetTerm(pb::Snapshot::GetMetadata(u->snapshot)), true};
    }
    return {0, false};
  }

  auto [last, ok] = unstable::maybeLastIndex(u);
  if (!ok) {
    return {0, false};
  }
  if (i > last) {
    return {0, false};
  }

  return {pb::Entry::GetTerm(eo::borrow(eo::at(u->entries, i - u->offset))), true};
}

//@doc unstable.nextEntries
auto unstable::nextEntries(ptr<unstable> u) -> eo::slice<ptr<pb::Entry>> {
  auto inProgress = int64_t(u->offsetInProgress - u->offset);
  if (eo::len(u->entries) == inProgress) {
    return nullptr;
  }
  return eo::subslice(u->entries, inProgress);
}

//@doc unstable.nextSnapshot
auto unstable::nextSnapshot(ptr<unstable> u) -> ptr<pb::Snapshot> {
  if (u->snapshot == nullptr || u->snapshotInProgress) {
    return nullptr;
  }
  return eo::type_assert<ptr<pb::Snapshot>>(proto::Clone(u->snapshot));
}

//@doc unstable.acceptInProgress
void unstable::acceptInProgress(ptr<unstable> u) {
  if (eo::len(u->entries) > 0) {
    //@L log_unstable.go:124
    u->offsetInProgress = pb::Entry::GetIndex(eo::borrow(eo::at(u->entries, eo::len(u->entries) - 1))) + 1;
  }
  if (u->snapshot != nullptr) {
    u->snapshotInProgress = true;
  }
}

//@doc unstable.stableTo
void unstable::stableTo(ptr<unstable> u, entryID id) {
  auto [gt, ok] = unstable::maybeTerm(u, id.index);
  if (!ok) {
    //@L log_unstable.go:141
    u->logger.Infof("entry at index %d missing from unstable log; ignoring"s, eo::slice<any>::of({id.index}));
    return;
  }
  if (id.index < u->offset) {
    //@L log_unstable.go:146
    u->logger.Infof("entry at index %d matched unstable snapshot; ignoring"s, eo::slice<any>::of({id.index}));
    return;
  }
  if (gt != id.term) {
    //@L log_unstable.go:151
    u->logger.Infof("entry at (index,term)=(%d,%d) mismatched with entry at (%d,%d) in unstable log; ignoring"s,
      eo::slice<any>::of({id.index, id.term, id.index, gt}));
    return;
  }
  auto num = int64_t(id.index + 1 - u->offset);
  u->entries = eo::subslice(u->entries, num);
  u->offset = id.index + 1;
  u->offsetInProgress = eo::max(u->offsetInProgress, u->offset);
  unstable::shrinkEntriesArray(u);
}

//@doc unstable.shrinkEntriesArray
void unstable::shrinkEntriesArray(ptr<unstable> u) {
  //@L log_unstable.go:171
  static constexpr int64_t lenMultiple = 2;
  if (eo::len(u->entries) == 0) {
    u->entries = nullptr;
  } else if (eo::len(u->entries) * lenMultiple < eo::cap(u->entries)) {
    auto newEntries = eo::make_slice<ptr<pb::Entry>>(eo::len(u->entries));
    eo::copy(newEntries, u->entries);
    u->entries = newEntries;
  }
}

//@doc unstable.stableSnapTo
void unstable::stableSnapTo(ptr<unstable> u, uint64_t i) {
  if (u->snapshot != nullptr && pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(u->snapshot)) == i) {
    u->snapshot = nullptr;
    u->snapshotInProgress = false;
  }
}

void unstable::restore(ptr<unstable> u, ptr<pb::Snapshot> s) {
  u->offset = pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(s)) + 1;
  u->offsetInProgress = u->offset;
  u->entries = nullptr;
  u->snapshot = eo::type_assert<ptr<pb::Snapshot>>(proto::Clone(s));
  u->snapshotInProgress = false;
}

void unstable::truncateAndAppend(ptr<unstable> u, eo::slice<ptr<pb::Entry>> ents) {
  auto fromIndex = pb::Entry::GetIndex(eo::borrow(eo::at(ents, 0)));
  if (fromIndex == u->offset + uint64_t(eo::len(u->entries))) {
    //@L log_unstable.go:204
    u->entries = eo::append_slice(u->entries, ents);
  } else if (fromIndex <= u->offset) {
    u->logger.Infof("replace the unstable entries from index %d"s, eo::slice<any>::of({fromIndex}));
    //@L log_unstable.go:208
    u->entries = ents;
    u->offset = fromIndex;
    u->offsetInProgress = u->offset;
  } else {
    u->logger.Infof("truncate the unstable entries before index %d"s, eo::slice<any>::of({fromIndex}));
    //@L log_unstable.go:214
    auto keep = unstable::slice(u, u->offset, fromIndex); // NB: appending to this slice is safe,
    u->entries = eo::append_slice(keep, ents); // and will reallocate/copy it
    //@L log_unstable.go:218
    u->offsetInProgress = eo::min(u->offsetInProgress, fromIndex);
  }
}

//@doc unstable.slice
auto unstable::slice(ptr<unstable> u, uint64_t lo, uint64_t hi) -> eo::slice<ptr<pb::Entry>> {
  unstable::mustCheckOutOfBounds(u, lo, hi);
  //@L log_unstable.go:234
  return eo::subslice(u->entries, lo - u->offset, hi - u->offset, hi - u->offset);
}

//@doc unstable.mustCheckOutOfBounds
void unstable::mustCheckOutOfBounds(ptr<unstable> u, uint64_t lo, uint64_t hi) {
  if (lo > hi) {
    u->logger.Panicf("invalid unstable.slice %d > %d"s, eo::slice<any>::of({lo, hi}));
  }
  auto upper = u->offset + uint64_t(eo::len(u->entries));
  if (lo < u->offset || hi > upper) {
    u->logger.Panicf("unstable.slice[%d,%d) out of bound [%d,%d]"s, eo::slice<any>::of({lo, hi, u->offset, upper}));
  }
}

} // namespace go_etcd_io_raft_v3
