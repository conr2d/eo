//@L bootstrap.go:1
#include "go.etcd.io/raft/v3/package.h"

namespace go_etcd_io_raft_v3 {

//@doc RawNode.Bootstrap
auto RawNode::Bootstrap(ptr<RawNode> rn, slice<Peer> peers) -> func<error> {
  if (eo::len(peers) == 0) {
    co_return errors::New("must provide at least one peer to Bootstrap"s);
  }
  auto [lastIndex, err] = co_await rn->raft->raftLog->storage.LastIndex();
  if (err != nullptr) {
    co_return err;
  }

  if (lastIndex != 0) {
    co_return errors::New("can't bootstrap a nonempty Storage"s);
  }

  //@L bootstrap.go:45
  rn->prevHardSt = emptyState;

  //@L bootstrap.go:50
  co_await _eo_package::raft::becomeFollower(rn->raft, 1, None);
  auto ents = eo::make_slice<ptr<pb::Entry>>(eo::len(peers));
  for (auto [i, peer] : eo::range(peers)) {
    auto cc = New<pb::ConfChange>(pb::ConfChange{.Type = pb::ConfChangeType::Enum(pb::ConfChangeAddNode),
      .NodeId = New<uint64_t>(peer.ID),
      .Context = peer.Context});
    auto [data, err] = proto::Marshal(cc);
    if (err != nullptr) {
      co_return err;
    }

    auto _eo_call_0 = pb::EntryType::Enum(pb::EntryConfChange);
    eo::at(ents, i) = New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{1}),
      .Index = New<uint64_t>(uint64_t(i + 1)),
      .Type = _eo_call_0,
      .Data = data});
  }
  co_await raftLog::append(rn->raft->raftLog, ents);

  //@L bootstrap.go:65
  rn->raft->raftLog->committed = uint64_t(eo::len(ents));
  for (auto [_eo_range_key, peer] : eo::range(peers)) {
    auto _eo_call_1 = pb::ConfChangeType::Enum(pb::ConfChangeAddNode);
    auto _eo_call_2 =
      pb::ConfChange::AsV2(New<pb::ConfChange>(pb::ConfChange{.Type = _eo_call_1, .NodeId = New<uint64_t>(peer.ID)}));
    co_await _eo_package::raft::applyConfChange(rn->raft, _eo_call_2);
  }
  co_return nullptr;
}

} // namespace go_etcd_io_raft_v3
