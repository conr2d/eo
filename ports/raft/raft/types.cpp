//@L types.go:1
#include "go.etcd.io/raft/v3/package.h"

namespace go_etcd_io_raft_v3 {

//@doc pbEntryID
auto pbEntryID(ptr<pb::Entry> entry) -> entryID {
  return entryID{.term = pb::Entry::GetTerm(entry), .index = pb::Entry::GetIndex(entry)};
}

//@doc logSlice.lastIndex
auto logSlice::lastIndex(logSlice s) -> uint64_t {
  return s.prev.index + uint64_t(eo::len(s.entries));
}

//@doc logSlice.lastEntryID
auto logSlice::lastEntryID(logSlice s) -> entryID {
  if (auto ln = eo::len(s.entries); ln != 0) {
    return pbEntryID(eo::at(s.entries, ln - 1));
  }
  return s.prev;
}

//@doc logSlice.valid
auto logSlice::valid(logSlice s) -> error {
  auto prev = s.prev;
  for (auto i : eo::range(eo::len(s.entries))) {
    auto id = pbEntryID(eo::at(s.entries, i));
    if (id.term < prev.term || id.index != prev.index + 1) {
      return fmt::Errorf("leader term %d: entries %+v and %+v not consistent"s, s.term, prev, id);
    }
    prev = id;
  }
  if (s.term < prev.term) {
    return fmt::Errorf("leader term %d: entry %+v has a newer term"s, s.term, prev);
  }
  return nullptr;
}

} // namespace go_etcd_io_raft_v3
