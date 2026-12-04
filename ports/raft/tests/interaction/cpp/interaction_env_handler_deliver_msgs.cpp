#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleDeliverMsgs(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  raftpb::MessageType typ = raftpb::MessageType{-1};
  slice<Recipient> rs{};
  for (auto [_eo_range_key, arg] : eo::range(d.CmdArgs)) {
    if (eo::len(arg.Vals) == 0) {
      auto [id, err] = strconv::ParseUint(arg.Key, 10, 64);
      if (err != nullptr) {
        panic(err);
      }
      rs = eo::append(rs, {Recipient{.ID = id}});
    }
    for (auto i : eo::range(eo::len(arg.Vals))) {
      if (auto _eo_switch = arg.Key; _eo_switch == "drop"s) {
        auto id = New<uint64_t>();
        datadriven::CmdArg::Scan(arg, i, id);
        bool found{};
        for (auto [_eo_range_key, r] : eo::range(rs)) {
          if (r.ID == *id) {
            found = true;
          }
        }
        if (found) {
          panic(fmt::Sprintf("can't both deliver and drop msgs to %d"s, *id));
        }
        rs = eo::append(rs, {Recipient{.ID = *id, .Drop = true}});
      } else if (_eo_switch == "type"s) {
        auto s = New<std::string>();
        datadriven::CmdArg::Scan(arg, i, s);
        auto [v, ok] = eo::map_get_ok(raftpb::MessageType_value, *s);
        if (!ok) {
          panic(fmt::Sprintf("unknown message type %s"s, *s));
        }
        typ = raftpb::MessageType(v);
      }
    }
  }

  if (auto n = co_await InteractionEnv::DeliverMsgs(env, typ, rs); n == 0) {
    RedirectLogger::WriteString(env->Output, "no messages\n"s);
  }
  co_return nullptr;
}

// DeliverMsgs goes through env.Messages and, depending on the Drop flag,
// delivers or drops messages to the specified Recipients. Only messages of type
// typ are delivered (-1 for all types). Returns the number of messages handled
// (i.e. delivered or dropped). A handled message is removed from env.Messages.
auto InteractionEnv::DeliverMsgs(
  ptr<InteractionEnv> env, raftpb::MessageType typ, slice<Recipient> rs) -> func<int64_t> {
  int64_t n{};
  for (auto [_eo_range_key, r] : eo::range(rs)) {
    slice<ptr<raftpb::Message>> msgs{};
    std::tie(msgs, env->Messages) = splitMsgs(env->Messages, r.ID, typ, r.Drop);
    n += eo::len(msgs);
    for (auto [_eo_range_key, msg] : eo::range(msgs)) {
      if (r.Drop) {
        fmt::Fprint(env->Output, "dropped: "s);
      }
      fmt::Fprintln(env->Output, raft::DescribeMessage(msg, defaultEntryFormatter));
      if (r.Drop) {
        // NB: it's allowed to drop messages to nodes that haven't been instantiated yet,
        // we haven't used msg.To yet.
        continue;
      }
      auto toIdx = int64_t(raftpb::Message::GetTo(msg) - 1);
      if (auto err = co_await raft::RawNode::Step(eo::at(env->Nodes, toIdx).RawNode, msg); err != nullptr) {
        fmt::Fprintln(env->Output, err);
      }
    }
  }
  co_return n;
}

} // namespace github_com_conr2d_raft_tests_interaction
