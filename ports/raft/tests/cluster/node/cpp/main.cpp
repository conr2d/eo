// A raft node that the cluster test drives over its standard input and output: a RawNode on a
// MemoryStorage, which reads one command a line and answers with what it did, then a line ".". The
// cluster test runs the Go program and its translation side by side, routes the messages that each
// sends, and requires every answer of every node to be the same, whichever language runs it.
//
// The node takes its ID and the size of the cluster as arguments. The cluster starts from a
// snapshot at index 1 whose voters are nodes 1 to n. An election never times out, so a node becomes
// a candidate only by "campaign" or a leadership transfer, and randomness plays no part. An optional
// third argument is the election timeout in ticks, which raft randomizes, for the chaos test.
//
// Commands:
//
//	tick                  RawNode.Tick
//	campaign              RawNode.Campaign
//	propose <data>        RawNode.Propose
//	conf <type> <id>      RawNode.ProposeConfChange of a ConfChange, such as ConfChangeAddLearnerNode
//	transfer <id>         RawNode.TransferLeader
//	unreachable <id>      RawNode.ReportUnreachable
//	snapshot <id> <ok>    RawNode.ReportSnapshot, of SnapshotFinish if ok is "true", else SnapshotFailure
//	step <hex>            RawNode.Step of a raftpb.Message in protobuf's wire format
//	compact               a snapshot at the applied index, and the log compacted to it
//	ready                 handles each Ready until there is none
//	state                 the node's state
//
// A Ready is described by raft.DescribeReady and handled as the interaction tests handle it: its
// state and entries are stored, its committed entries applied, and its messages printed as "send
// <to> <type> <hex>". The state machine appends the data of each applied entry, and "apply" lines report
// each entry that it applies. Logs print at every level, before the answer of the command that
// logged them.
#include "github.com/conr2d/raft/tests/cluster/node/package.h"

namespace github_com_conr2d_raft_tests_cluster_node {

void logger::printf(ptr<logger> l, std::string lvl, std::string format, slice<any> args) {
  fmt::Fprintf(l->out, "%s %s\n"s, lvl, fmt::Sprintf(format, eo::spread(args)));
}

void logger::print(ptr<logger> l, std::string lvl, slice<any> args) {
  fmt::Fprintf(l->out, "%s %s"s, lvl, fmt::Sprintln(eo::spread(args)));
}

void logger::Debug(ptr<logger> l, slice<any> v) {
  logger::print(l, "DEBUG"s, v);
}

void logger::Debugf(ptr<logger> l, std::string format, slice<any> v) {
  logger::printf(l, "DEBUG"s, format, v);
}

void logger::Info(ptr<logger> l, slice<any> v) {
  logger::print(l, "INFO"s, v);
}

void logger::Infof(ptr<logger> l, std::string format, slice<any> v) {
  logger::printf(l, "INFO"s, format, v);
}

void logger::Warning(ptr<logger> l, slice<any> v) {
  logger::print(l, "WARN"s, v);
}

void logger::Warningf(ptr<logger> l, std::string format, slice<any> v) {
  logger::printf(l, "WARN"s, format, v);
}

void logger::Error(ptr<logger> l, slice<any> v) {
  logger::print(l, "ERROR"s, v);
}

void logger::Errorf(ptr<logger> l, std::string format, slice<any> v) {
  logger::printf(l, "ERROR"s, format, v);
}

void logger::Fatal(ptr<logger> l, slice<any> v) {
  logger::print(l, "FATAL"s, v);
  panic(fmt::Sprint(eo::spread(v)));
}

void logger::Fatalf(ptr<logger> l, std::string format, slice<any> v) {
  logger::printf(l, "FATAL"s, format, v);
  panic(fmt::Sprintf(format, eo::spread(v)));
}

void logger::Panic(ptr<logger> l, slice<any> v) {
  logger::print(l, "PANIC"s, v);
  panic(fmt::Sprint(eo::spread(v)));
}

void logger::Panicf(ptr<logger> l, std::string format, slice<any> v) {
  logger::printf(l, "PANIC"s, format, v);
  panic(fmt::Sprintf(format, eo::spread(v)));
}

// parseID parses a node ID, which must be valid.
auto parseID(std::string s) -> uint64_t {
  auto [id, err] = strconv::ParseUint(s, 10, 64);
  if (err != nullptr) {
    panic(err);
  }
  return id;
}

// hash is FNV-1a, so that the state of a node prints short.
auto hash(slice<uint8_t> b) -> uint64_t {
  auto h = uint64_t{14695981039346656037u};
  for (auto [_eo_range_key, c] : eo::range(b)) {
    h ^= uint64_t(c);
    h *= 1099511628211;
  }
  return h;
}

auto node::handle(ptr<node> n, slice<std::string> args) -> func<error> {
  if (auto _eo_switch = eo::at(args, 0); _eo_switch == "tick"s) {
    co_await raft::RawNode::Tick(n->rn);
  } else if (_eo_switch == "campaign"s) {
    co_return co_await raft::RawNode::Campaign(n->rn);
  } else if (_eo_switch == "propose"s) {
    co_return co_await raft::RawNode::Propose(n->rn, eo::bytes_from_string(eo::at(args, 1)));
  } else if (_eo_switch == "conf"s) {
    auto [typ, ok] = eo::map_get_ok(raftpb::ConfChangeType_value, eo::at(args, 1));
    if (!ok) {
      panic("unknown conf change type "s + eo::at(args, 1));
    }
    auto cc = New<raftpb::ConfChange>(raftpb::ConfChange{
      .Type = New<raftpb::ConfChangeType>(raftpb::ConfChangeType(typ)),
      .NodeId = New<uint64_t>(parseID(eo::at(args, 2))),
    });
    co_return co_await raft::RawNode::ProposeConfChange(n->rn, cc);
  } else if (_eo_switch == "transfer"s) {
    co_await raft::RawNode::TransferLeader(n->rn, parseID(eo::at(args, 1)));
  } else if (_eo_switch == "unreachable"s) {
    co_await raft::RawNode::ReportUnreachable(n->rn, parseID(eo::at(args, 1)));
  } else if (_eo_switch == "snapshot"s) {
    auto status = raft::SnapshotFailure;
    if (eo::at(args, 2) == "true"s) {
      status = raft::SnapshotFinish;
    }
    co_await raft::RawNode::ReportSnapshot(n->rn, parseID(eo::at(args, 1)), status);
  } else if (_eo_switch == "step"s) {
    auto [b, err] = hex::DecodeString(eo::at(args, 1));
    if (err != nullptr) {
      panic(err);
    }
    auto m = New<raftpb::Message>(raftpb::Message{});
    if (auto err = proto::Unmarshal(b, m); err != nullptr) {
      panic(err);
    }
    co_return co_await raft::RawNode::Step(n->rn, m);
  } else if (_eo_switch == "compact"s) {
    if (auto err =
          std::get<1>(co_await raft::MemoryStorage::CreateSnapshot(n->storage, n->applied, n->confState, n->state));
        err != nullptr) {
      co_return err;
    }
    co_return co_await raft::MemoryStorage::Compact(n->storage, n->applied);
  } else if (_eo_switch == "ready"s) {
    while (raft::RawNode::HasReady(n->rn)) {
      if (auto err = co_await node::processReady(n); err != nullptr) {
        co_return err;
      }
    }
  } else if (_eo_switch == "state"s) {
    auto st = raft::RawNode::BasicStatus(n->rn);
    auto _eo_call_0 = raftpb::HardState::GetTerm(st.HardState);
    auto _eo_call_1 = raftpb::HardState::GetVote(st.HardState);
    auto _eo_call_2 = raftpb::HardState::GetCommit(st.HardState);
    auto _eo_call_3 = raftpb::ConfState::GetVoters(n->confState);
    auto _eo_call_4 = raftpb::ConfState::GetLearners(n->confState);
    auto _eo_call_5 = hash(n->state);
    fmt::Fprintf(n->out,
      "state %d %s term=%d vote=%d commit=%d lead=%d applied=%d voters=%v learners=%v hash=%x\n"s,
      st.ID,
      st.SoftState.RaftState,
      _eo_call_0,
      _eo_call_1,
      _eo_call_2,
      st.SoftState.Lead,
      n->applied,
      _eo_call_3,
      _eo_call_4,
      _eo_call_5);
  } else {
    panic("unknown command "s + eo::at(args, 0));
  }
  co_return nullptr;
}

auto node::processReady(ptr<node> n) -> func<error> {
  auto rd = co_await raft::RawNode::Ready(n->rn);
  n->out->WriteString(raft::DescribeReady(rd, nullptr));
  if (!raft::IsEmptyHardState(rd.HardState)) {
    if (auto err = co_await raft::MemoryStorage::SetHardState(n->storage, rd.HardState); err != nullptr) {
      co_return err;
    }
  }
  if (!raft::IsEmptySnap(rd.Snapshot)) {
    if (auto err = co_await raft::MemoryStorage::ApplySnapshot(n->storage, rd.Snapshot); err != nullptr) {
      co_return err;
    }
    n->confState = raftpb::SnapshotMetadata::GetConfState(raftpb::Snapshot::GetMetadata(rd.Snapshot));
    n->applied = raftpb::SnapshotMetadata::GetIndex(raftpb::Snapshot::GetMetadata(rd.Snapshot));
    auto _eo_call_0 = raftpb::Snapshot::GetData(rd.Snapshot);
    n->state = eo::append_slice(slice<uint8_t>(nullptr), _eo_call_0);
    fmt::Fprintf(n->out, "restore %d %x\n"s, n->applied, hash(n->state));
  }
  if (auto err = co_await raft::MemoryStorage::Append(n->storage, rd.Entries); err != nullptr) {
    co_return err;
  }
  for (auto [_eo_range_key, ent] : eo::range(rd.CommittedEntries)) {
    slice<uint8_t> update{};
    if (auto _eo_switch = raftpb::Entry::GetType(ent); _eo_switch == raftpb::EntryConfChange) {
      auto cc = New<raftpb::ConfChange>(raftpb::ConfChange{});
      if (auto err = proto::Unmarshal(raftpb::Entry::GetData(ent), cc); err != nullptr) {
        co_return err;
      }
      n->confState = co_await raft::RawNode::ApplyConfChange(n->rn, cc);
      auto _eo_call_1 = raft::DescribeConfChange(cc);
      update = eo::bytes_from_string(_eo_call_1);
    } else if (_eo_switch == raftpb::EntryConfChangeV2) {
      auto cc = New<raftpb::ConfChangeV2>(raftpb::ConfChangeV2{});
      if (auto err = proto::Unmarshal(raftpb::Entry::GetData(ent), cc); err != nullptr) {
        co_return err;
      }
      n->confState = co_await raft::RawNode::ApplyConfChange(n->rn, cc);
      auto _eo_call_2 = raft::DescribeConfChange(cc);
      update = eo::bytes_from_string(_eo_call_2);
    } else {
      update = raftpb::Entry::GetData(ent);
    }
    n->state = eo::append_slice(n->state, update);
    n->applied = raftpb::Entry::GetIndex(ent);
    auto _eo_call_3 = raftpb::Entry::GetIndex(ent);
    auto _eo_call_4 = raftpb::Entry::GetTerm(ent);
    auto _eo_call_5 = hash(n->state);
    fmt::Fprintf(n->out, "apply %d %d %x %x\n"s, _eo_call_3, _eo_call_4, update, _eo_call_5);
  }
  for (auto [_eo_range_key, m] : eo::range(rd.Messages)) {
    auto [b, err] = proto::Marshal(m);
    if (err != nullptr) {
      co_return err;
    }
    auto _eo_call_6 = raftpb::Message::GetTo(m);
    auto _eo_call_7 = raftpb::Message::GetType(m);
    fmt::Fprintf(n->out, "send %d %s %x\n"s, _eo_call_6, _eo_call_7, b);
  }
  co_await raft::RawNode::Advance(n->rn, rd);
  co_return nullptr;
}

auto eo_main() -> func<> {
  auto id = parseID(eo::at(os::Args, 1));
  auto [size, err] = strconv::Atoi(eo::at(os::Args, 2));
  if (err != nullptr) {
    panic(err);
  }
  auto electionTick = int64_t{1 << 30};
  if (eo::len(os::Args) > 3) {
    std::tie(electionTick, err) = strconv::Atoi(eo::at(os::Args, 3));
    if (err != nullptr) {
      panic(err);
    }
  }
  slice<uint64_t> voters{};
  for (auto i = int64_t{1}; i <= size; i++) {
    voters = eo::append(voters, {uint64_t(i)});
  }
  auto out = New<strings::Builder>(strings::Builder{});
  auto n = New<node>(node{
    .storage = raft::NewMemoryStorage(),
    .out = out,
    .confState = New<raftpb::ConfState>(raftpb::ConfState{.Voters = voters}),
    .applied = 1,
  });
  auto snap = New<raftpb::Snapshot>(raftpb::Snapshot{
    .Metadata = New<raftpb::SnapshotMetadata>(raftpb::SnapshotMetadata{.ConfState = n->confState,
      .Index = New<uint64_t>(uint64_t(1)),
      .Term = New<uint64_t>(uint64_t(1))}),
  });
  if (auto err = co_await raft::MemoryStorage::ApplySnapshot(n->storage, snap); err != nullptr) {
    panic(err);
  }
  std::tie(n->rn, err) = co_await raft::NewRawNode(New<raft::Config>(raft::Config{
    .ID = id,
    .ElectionTick = electionTick,
    .HeartbeatTick = 1,
    .Storage = n->storage,
    .Applied = 1,
    // Small limits, so that the log is sent in many messages and flow control comes into play.
    .MaxSizePerMsg = 64,
    .MaxCommittedSizePerReady = 128,
    .MaxUncommittedEntriesSize = 1 << 12,
    .MaxInflightMsgs = 4,
    .PreVote = true,
    .Logger = New<logger>(logger{out}),
  }));
  if (err != nullptr) {
    panic(err);
  }
  auto sc = bufio::NewScanner(os::Stdin);
  bufio::Scanner::Buffer(sc, nullptr, 1 << 26);
  while (bufio::Scanner::Scan(sc)) {
    if (auto err = co_await node::handle(n, strings::Fields(bufio::Scanner::Text(sc))); err != nullptr) {
      fmt::Fprintf(out, "error %v\n"s, err);
    }
    out->WriteString(".\n"s);
    fmt::Print(out->String());
    out->Reset();
  }
  if (auto err = bufio::Scanner::Err(sc); err != nullptr) {
    panic(err);
  }
}

} // namespace github_com_conr2d_raft_tests_cluster_node

func<> eo_init() {
  co_await go_etcd_io_raft_v3_quorum::eo_init();
  co_await go_etcd_io_raft_v3_raftpb::eo_init();
  co_await go_etcd_io_raft_v3_tracker::eo_init();
  co_await go_etcd_io_raft_v3_confchange::eo_init();
  co_await go_etcd_io_raft_v3::eo_init();
  co_await github_com_conr2d_raft_tests_cluster_node::eo_init();
}

func<> eo_main() {
  co_await github_com_conr2d_raft_tests_cluster_node::eo_main();
}
