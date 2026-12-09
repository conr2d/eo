//@L util.go:1
#include "go.etcd.io/raft/v3/package.h"

namespace go_etcd_io_raft_v3 {

auto StateType::MarshalJSON(StateType st) -> std::tuple<slice<uint8_t>, error> {
  auto _eo_call_0 = StateType::String(st);
  auto _eo_call_1 = fmt::Sprintf("%q"s, _eo_call_0);
  return {eo::bytes_from_string(_eo_call_1), nullptr};
}

auto isMsgInArray(pb::MessageType msgt, slice<bool> arr) -> bool {
  auto i = int64_t(msgt);
  return i < eo::len(arr) && eo::at(arr, i);
}

auto IsLocalMsg(pb::MessageType msgt) -> bool {
  return isMsgInArray(msgt, eo::subslice(ref(isLocalMsg), 0));
}

auto IsResponseMsg(pb::MessageType msgt) -> bool {
  return isMsgInArray(msgt, eo::subslice(ref(isResponseMsg), 0));
}

auto IsLocalMsgTarget(uint64_t id) -> bool {
  return id == LocalAppendThread || id == LocalApplyThread;
}

//@doc voteRespMsgType
auto voteRespMsgType(pb::MessageType msgt) -> pb::MessageType {
  if (auto _eo_switch = msgt; _eo_switch == pb::MsgVote) {
    return pb::MsgVoteResp;
  } else if (_eo_switch == pb::MsgPreVote) {
    return pb::MsgPreVoteResp;
  } else {
    panic(fmt::Sprintf("not a vote message: %s"s, msgt));
  }
}

auto DescribeHardState(ptr<pb::HardState> hs) -> std::string {
  auto buf = New<strings::Builder>();
  fmt::Fprintf(buf, "Term:%d"s, pb::HardState::GetTerm(eo::borrow(hs)));
  if (pb::HardState::GetVote(eo::borrow(hs)) != 0) {
    fmt::Fprintf(buf, " Vote:%d"s, pb::HardState::GetVote(eo::borrow(hs)));
  }
  fmt::Fprintf(buf, " Commit:%d"s, pb::HardState::GetCommit(eo::borrow(hs)));
  return buf->String();
}

auto DescribeSoftState(SoftState ss) -> std::string {
  return fmt::Sprintf("Lead:%d State:%s"s, ss.Lead, ss.RaftState);
}

auto DescribeConfState(ptr<pb::ConfState> state) -> std::string {
  return fmt::Sprintf("Voters:%v VotersOutgoing:%v Learners:%v LearnersNext:%v AutoLeave:%v"s,
    state->Voters,
    state->VotersOutgoing,
    state->Learners,
    state->LearnersNext,
    pb::ConfState::GetAutoLeave(eo::borrow(state)));
}

auto DescribeSnapshot(ptr<pb::Snapshot> snap) -> std::string {
  auto m = pb::Snapshot::GetMetadata(snap);
  auto _eo_call_0 = pb::SnapshotMetadata::GetIndex(eo::borrow(m));
  auto _eo_call_1 = pb::SnapshotMetadata::GetTerm(eo::borrow(m));
  auto _eo_call_2 = pb::SnapshotMetadata::GetConfState(m);
  auto _eo_call_3 = DescribeConfState(_eo_call_2);
  return fmt::Sprintf("Index:%d Term:%d ConfState:%s"s, _eo_call_0, _eo_call_1, _eo_call_3);
}

auto DescribeReady(Ready rd, EntryFormatter f) -> std::string {
  auto buf = New<strings::Builder>();
  if (rd.SoftState != nullptr) {
    fmt::Fprint(buf, DescribeSoftState(*rd.SoftState));
    buf->WriteByte('\n');
  }
  if (!IsEmptyHardState(rd.HardState)) {
    fmt::Fprintf(buf, "HardState %s"s, DescribeHardState(rd.HardState));
    buf->WriteByte('\n');
  }
  if (eo::len(rd.ReadStates) > 0) {
    fmt::Fprintf(buf, "ReadStates %v\n"s, rd.ReadStates);
  }
  if (eo::len(rd.Entries) > 0) {
    buf->WriteString("Entries:\n"s);
    fmt::Fprint(buf, DescribeEntries(rd.Entries, f));
  }
  if (!IsEmptySnap(rd.Snapshot)) {
    fmt::Fprintf(buf, "Snapshot %s\n"s, DescribeSnapshot(rd.Snapshot));
  }
  if (eo::len(rd.CommittedEntries) > 0) {
    buf->WriteString("CommittedEntries:\n"s);
    fmt::Fprint(buf, DescribeEntries(rd.CommittedEntries, f));
  }
  if (eo::len(rd.Messages) > 0) {
    buf->WriteString("Messages:\n"s);
    for (auto [_eo_range_key, msg] : eo::range(rd.Messages)) {
      fmt::Fprint(buf, DescribeMessage(msg, f));
      buf->WriteByte('\n');
    }
  }
  if (buf->Len() > 0) {
    return fmt::Sprintf("Ready MustSync=%t:\n%s"s, rd.MustSync, buf->String());
  }
  return "<empty Ready>"s;
}

//@doc DescribeMessage
auto DescribeMessage(ptr<pb::Message> m, EntryFormatter f) -> std::string {
  return describeMessageWithIndent(""s, m, f);
}

auto describeMessageWithIndent(std::string indent, ptr<pb::Message> m, EntryFormatter f) -> std::string {
  auto buf = New<bytes::Buffer>();
  auto _eo_call_0 = pb::Message::GetFrom(eo::borrow(m));
  auto _eo_call_1 = describeTarget(_eo_call_0);
  auto _eo_call_2 = pb::Message::GetTo(eo::borrow(m));
  auto _eo_call_3 = describeTarget(_eo_call_2);
  auto _eo_call_4 = pb::Message::GetType(eo::borrow(m));
  auto _eo_call_5 = pb::Message::GetTerm(eo::borrow(m));
  auto _eo_call_6 = pb::Message::GetLogTerm(eo::borrow(m));
  auto _eo_call_7 = pb::Message::GetIndex(eo::borrow(m));
  fmt::Fprintf(buf,
    "%s%s->%s %v Term:%d Log:%d/%d"s,
    indent,
    _eo_call_1,
    _eo_call_3,
    _eo_call_4,
    _eo_call_5,
    _eo_call_6,
    _eo_call_7);
  if (pb::Message::GetReject(eo::borrow(m))) {
    fmt::Fprintf(buf, " Rejected (Hint: %d)"s, pb::Message::GetRejectHint(eo::borrow(m)));
  }
  if (pb::Message::GetCommit(eo::borrow(m)) != 0) {
    fmt::Fprintf(buf, " Commit:%d"s, pb::Message::GetCommit(eo::borrow(m)));
  }
  if (pb::Message::GetVote(eo::borrow(m)) != 0) {
    fmt::Fprintf(buf, " Vote:%d"s, pb::Message::GetVote(eo::borrow(m)));
  }
  if (auto ents = pb::Message::GetEntries(m); eo::len(ents) == 1) {
    fmt::Fprintf(buf, " Entries:[%s]"s, DescribeEntry(eo::at(ents, 0), f));
  } else if (eo::len(ents) > 1) {
    fmt::Fprint(buf, " Entries:["s);
    for (auto [_eo_range_key, e] : eo::range(ents)) {
      fmt::Fprintf(buf, "\n%s  "s, indent);
      bytes::Buffer::WriteString(buf, DescribeEntry(e, f));
    }
    fmt::Fprintf(buf, "\n%s]"s, indent);
  }
  if (auto s = pb::Message::GetSnapshot(m); s != nullptr && !IsEmptySnap(s)) {
    fmt::Fprintf(buf, "\n%s  Snapshot: %s"s, indent, DescribeSnapshot(s));
  }
  auto _eo_call_8 = pb::Message::GetResponses(m);
  if (eo::len(_eo_call_8) > 0) {
    fmt::Fprintf(buf, " Responses:["s);
    for (auto [_eo_range_key, r] : eo::range(pb::Message::GetResponses(m))) {
      bytes::Buffer::WriteString(buf, "\n"s);
      bytes::Buffer::WriteString(buf, describeMessageWithIndent(indent + "  "s, r, f));
    }
    fmt::Fprintf(buf, "\n%s]"s, indent);
  }
  return bytes::Buffer::String(buf);
}

auto describeTarget(uint64_t id) -> std::string {
  if (auto _eo_switch = id; _eo_switch == None) {
    return "None"s;
  } else if (_eo_switch == LocalAppendThread) {
    return "AppendThread"s;
  } else if (_eo_switch == LocalApplyThread) {
    return "ApplyThread"s;
  } else {
    return fmt::Sprintf("%x"s, id);
  }
}

//@doc DescribeEntry
auto DescribeEntry(ptr<pb::Entry> e, EntryFormatter f) -> std::string {
  if (f == nullptr) {
    f = [=](slice<uint8_t> data) mutable -> std::string { return fmt::Sprintf("%q"s, data); };
  }

  auto formatConfChange = [=](pb::ConfChangeI cc) mutable -> std::string {
    //@L util.go:214
    return pb::ConfChangesToString(cc.AsV2()->Changes);
  };

  std::string formatted{};
  if (auto _eo_switch = pb::Entry::GetType(eo::borrow(e)); _eo_switch == pb::EntryNormal) {
    formatted = f(pb::Entry::GetData(e));
  } else if (_eo_switch == pb::EntryConfChange) {
    auto cc = New<pb::ConfChange>();
    if (auto err = proto::Unmarshal(pb::Entry::GetData(e), cc); err != nullptr) {
      formatted = err.Error();
    } else {
      formatted = formatConfChange(cc);
    }
  } else if (_eo_switch == pb::EntryConfChangeV2) {
    auto cc = New<pb::ConfChangeV2>();
    if (auto err = proto::Unmarshal(pb::Entry::GetData(e), cc); err != nullptr) {
      formatted = err.Error();
    } else {
      formatted = formatConfChange(cc);
    }
  }
  if (formatted != ""s) {
    formatted = " "s + formatted;
  }
  auto _eo_call_0 = pb::Entry::GetTerm(eo::borrow(e));
  auto _eo_call_1 = pb::Entry::GetIndex(eo::borrow(e));
  auto _eo_call_2 = pb::Entry::GetType(eo::borrow(e));
  return fmt::Sprintf("%d/%d %s%s"s, _eo_call_0, _eo_call_1, _eo_call_2, formatted);
}

//@doc DescribeConfChange
auto DescribeConfChange(pb::ConfChangeI cc) -> std::string {
  auto cv2 = cc.AsV2();
  auto b = New<strings::Builder>();
  fmt::Fprintf(b, "transition:%v"s, pb::ConfChangeV2::GetTransition(eo::borrow(cv2)));
  for (auto [_eo_range_key, c] : eo::range(pb::ConfChangeV2::GetChanges(cv2))) {
    auto _eo_call_0 = pb::ConfChangeSingle::GetType(eo::borrow(c));
    auto _eo_call_1 = pb::ConfChangeSingle::GetNodeId(eo::borrow(c));
    fmt::Fprintf(b, " changes:{type:%v node_id:%d}"s, _eo_call_0, _eo_call_1);
  }
  if (eo::len(cv2->Context) > 0) {
    fmt::Fprintf(b, " context:%q"s, cv2->Context);
  }
  return b->String();
}

//@doc DescribeEntries
auto DescribeEntries(slice<ptr<pb::Entry>> ents, EntryFormatter f) -> std::string {
  auto buf = New<bytes::Buffer>();
  for (auto [_eo_range_key, e] : eo::range(ents)) {
    bytes::Buffer::WriteString(buf, DescribeEntry(e, f) + "\n"s);
  }
  return bytes::Buffer::String(buf);
}

auto entsSize(slice<ptr<pb::Entry>> ents) -> entryEncodingSize {
  entryEncodingSize size{};
  for (auto [_eo_range_key, ent] : eo::range(ents)) {
    size += entryEncodingSize(proto::Size(ent));
  }
  return size;
}

//@doc limitSize
auto limitSize(slice<ptr<pb::Entry>> ents, entryEncodingSize maxSize) -> slice<ptr<pb::Entry>> {
  if (eo::len(ents) == 0) {
    return ents;
  }
  auto size = entryEncodingSize(proto::Size(eo::at(ents, 0)));
  for (auto limit = int64_t{1}; limit < eo::len(ents); limit++) {
    size += entryEncodingSize(proto::Size(eo::at(ents, limit)));
    if (size > maxSize) {
      return eo::subslice(ents, 0, limit);
    }
  }
  return ents;
}

//@doc payloadSize
auto payloadSize(ptr<pb::Entry> e) -> entryPayloadSize {
  auto _eo_call_0 = pb::Entry::GetData(e);
  return entryPayloadSize(eo::len(_eo_call_0));
}

//@doc payloadsSize
auto payloadsSize(slice<ptr<pb::Entry>> ents) -> entryPayloadSize {
  entryPayloadSize s{};
  for (auto [_eo_range_key, e] : eo::range(ents)) {
    s += payloadSize(e);
  }
  return s;
}

void assertConfStatesEquivalent(Logger l, ptr<pb::ConfState> cs1, ptr<pb::ConfState> cs2) {
  auto err = pb::ConfState::Equivalent(cs1, cs2);
  if (err == nullptr) {
    return;
  }
  l.Panic(slice<any>::of({err}));
}

//@doc extend
auto extend(slice<ptr<pb::Entry>> dst, slice<ptr<pb::Entry>> vals) -> slice<ptr<pb::Entry>> {
  auto need = eo::len(dst) + eo::len(vals);
  if (need <= eo::cap(dst)) {
    return eo::append_slice(dst, vals); // does not allocate
  }
  auto buf = eo::make_slice<ptr<pb::Entry>>(need, need); // allocates precisely what's needed
  eo::copy(buf, dst);
  eo::copy(eo::subslice(buf, eo::len(dst)), vals);
  return buf;
}

} // namespace go_etcd_io_raft_v3
