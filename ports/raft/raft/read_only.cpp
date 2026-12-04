//@L read_only.go:1
#include "go.etcd.io/raft/v3/package.h"

namespace go_etcd_io_raft_v3 {

auto newReadOnly(ReadOnlyOption option) -> ptr<readOnly> {
  return New<readOnly>(readOnly{.option = option, .acks = eo::make_map<uint64_t, uint64_t>()});
}

//@doc readOnly.addRequest
void readOnly::addRequest(ptr<readOnly> ro, uint64_t commitIndex, ptr<pb::Message> req) {
  ro->unconfirmedReads =
    eo::append(ro->unconfirmedReads, {New<readIndexRequest>(readIndexRequest{.req = req, .index = commitIndex})});
}

//@doc readOnly.recvAck
void readOnly::recvAck(ptr<readOnly> ro, uint64_t from, slice<uint8_t> ctx) {
  if (eo::len(ctx) != 0) {
    auto _eo_call_0 = binary::littleEndian::Uint64(binary::LittleEndian, ctx);
    eo::map_entry(ro->acks, from) = eo::max(eo::map_get(ro->acks, from), _eo_call_0);
  }
}

//@doc readOnly.AckedIndex
auto readOnly::AckedIndex(ptr<readOnly> ro, uint64_t voterID) -> std::tuple<quorum::Index, bool> {
  auto [idx, found] = eo::map_get_ok(ro->acks, voterID);
  return {quorum::Index(idx), found};
}

//@doc readOnly.maybeAdvance
auto readOnly::maybeAdvance(ptr<readOnly> ro, quorum::JointConfig c) -> slice<ptr<readIndexRequest>> {
  //@L read_only.go:80
  auto newConfirmedReads = uint64_t(quorum::JointConfig::CommittedIndex(c, ro));
  if (newConfirmedReads <= ro->confirmedReads) {
    return nullptr;
  }

  auto readStates = eo::subslice(ro->unconfirmedReads, 0, newConfirmedReads - ro->confirmedReads);
  ro->unconfirmedReads = eo::subslice(ro->unconfirmedReads, newConfirmedReads - ro->confirmedReads);
  ro->confirmedReads = newConfirmedReads;
  return readStates;
}

//@doc readOnly.heartbeatCtx
auto readOnly::heartbeatCtx(ptr<readOnly> ro) -> slice<uint8_t> {
  if (eo::len(ro->unconfirmedReads) == 0) {
    return nullptr;
  }
  auto unconfirmedReadPosition = ro->confirmedReads + uint64_t(eo::len(ro->unconfirmedReads));
  auto encLastIndex = eo::make_slice<uint8_t>(8);
  binary::littleEndian::PutUint64(binary::LittleEndian, encLastIndex, unconfirmedReadPosition);
  return encLastIndex;
}

} // namespace go_etcd_io_raft_v3
