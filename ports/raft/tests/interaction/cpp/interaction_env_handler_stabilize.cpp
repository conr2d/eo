#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleStabilize(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  error _eo_result_0{};
  eo_defer_scope;
  try {
    auto idxs = nodeIdxs(d); // skips key=value args
    for (auto [_eo_range_key, arg] : eo::range(d.CmdArgs)) {
      for (auto i : eo::range(eo::len(arg.Vals))) {
        if (auto _eo_switch = arg.Key; _eo_switch == "log-level"s) {
          auto _eo_defer_arg_0_0 = env->Output->Lvl;
          eo_defer([=] { [&](int64_t old) { env->Output->Lvl = old; }(_eo_defer_arg_0_0); });
          auto level = New<std::string>();
          datadriven::CmdArg::Scan(arg, i, level);
          if (auto err = InteractionEnv::LogLevel(env, *level); err != nullptr) {
            _eo_result_0 = err;
            eo_defer_run;
            co_return _eo_result_0;
          }
        }
      }
    }
    _eo_result_0 = co_await InteractionEnv::Stabilize(env, idxs);
    eo_defer_run;
    co_return _eo_result_0;
  } catch (...) {
    eo_defer_panic;
  }
  co_return _eo_result_0;
}

// Stabilize repeatedly runs Ready handling on and message delivery to the set
// of nodes specified via the idxs slice until reaching a fixed point.
auto InteractionEnv::Stabilize(ptr<InteractionEnv> env, slice<int64_t> idxs) -> func<error> {
  slice<ptr<Node>> nodes{};
  if (eo::len(idxs) != 0) {
    for (auto [_eo_range_key, idx] : eo::range(idxs)) {
      nodes = eo::append(nodes, {ptr(env->Nodes, &eo::at(env->Nodes, idx))});
    }
  } else {
    for (auto i : eo::range(eo::len(env->Nodes))) {
      nodes = eo::append(nodes, {ptr(env->Nodes, &eo::at(env->Nodes, i))});
    }
  }

  for (;;) {
    auto done = true;
    for (auto [_eo_range_key, rn] : eo::range(nodes)) {
      if (raft::RawNode::HasReady(rn->RawNode)) {
        auto idx = int64_t((co_await raft::RawNode::Status(rn->RawNode)).BasicStatus.ID - 1);
        fmt::Fprintf(env->Output, "> %d handling Ready\n"s, idx + 1);
        error err{};
        co_await InteractionEnv::withIndent(env,
          [=, &err]() mutable -> func<> { err = co_await InteractionEnv::ProcessReady(env, idx); });
        if (err != nullptr) {
          co_return err;
        }
        done = false;
      }
    }
    for (auto [_eo_range_key, rn] : eo::range(nodes)) {
      auto id = (co_await raft::RawNode::Status(rn->RawNode)).BasicStatus.ID;
      // NB: we grab the messages just to see whether to print the header.
      // DeliverMsgs will do it again.
      if (auto msgs = std::get<0>(splitMsgs(env->Messages, id, raftpb::MessageType{-1} /* typ */, false /* drop */));
          eo::len(msgs) > 0) {
        fmt::Fprintf(env->Output, "> %d receiving messages\n"s, id);
        co_await InteractionEnv::withIndent(env, [=]() mutable -> func<> {
          co_await InteractionEnv::DeliverMsgs(env,
            raftpb::MessageType{-1} /* typ */,
            slice<Recipient>::of({Recipient{.ID = id}}));
        });
        done = false;
      }
    }
    for (auto [_eo_range_key, rn] : eo::range(nodes)) {
      auto idx = int64_t((co_await raft::RawNode::Status(rn->RawNode)).BasicStatus.ID - 1);
      if (eo::len(rn->AppendWork) > 0) {
        fmt::Fprintf(env->Output, "> %d processing append thread\n"s, idx + 1);
        while (eo::len(rn->AppendWork) > 0) {
          error err{};
          co_await InteractionEnv::withIndent(env,
            [=, &err]() mutable -> func<> { err = co_await InteractionEnv::ProcessAppendThread(env, idx); });
          if (err != nullptr) {
            co_return err;
          }
        }
        done = false;
      }
    }
    for (auto [_eo_range_key, rn] : eo::range(nodes)) {
      auto idx = int64_t((co_await raft::RawNode::Status(rn->RawNode)).BasicStatus.ID - 1);
      if (eo::len(rn->ApplyWork) > 0) {
        fmt::Fprintf(env->Output, "> %d processing apply thread\n"s, idx + 1);
        while (eo::len(rn->ApplyWork) > 0) {
          co_await InteractionEnv::withIndent(env,
            [=]() mutable -> func<> { co_await InteractionEnv::ProcessApplyThread(env, idx); });
        }
        done = false;
      }
    }
    if (done) {
      co_return nullptr;
    }
  }
}

// splitMsgs extracts messages for the given recipient of the given type (-1 for
// all types) from msgs, and returns them along with the remainder of msgs.
auto splitMsgs(slice<ptr<raftpb::Message>> msgs,
  uint64_t to,
  raftpb::MessageType typ,
  bool drop) -> std::tuple<slice<ptr<raftpb::Message>>, slice<ptr<raftpb::Message>>> {
  slice<ptr<raftpb::Message>> toMsgs{};
  slice<ptr<raftpb::Message>> rmdr{};
  // NB: this method does not reorder messages.
  for (auto [_eo_range_key, msg] : eo::range(msgs)) {
    if (raftpb::Message::GetTo(msg) == to && !(drop && isLocalMsg(msg)) &&
      (typ < raftpb::MessageType{0} || raftpb::Message::GetType(msg) == typ)) {
      toMsgs = eo::append(toMsgs, {msg});
    } else {
      rmdr = eo::append(rmdr, {msg});
    }
  }
  return {toMsgs, rmdr};
}

// Don't drop local messages, which require reliable delivery.
auto isLocalMsg(ptr<raftpb::Message> msg) -> bool {
  auto _eo_call_0 = raftpb::Message::GetFrom(msg);
  auto _eo_call_1 = raftpb::Message::GetTo(msg);
  return _eo_call_0 == _eo_call_1 || raft::IsLocalMsgTarget(raftpb::Message::GetFrom(msg)) ||
    raft::IsLocalMsgTarget(raftpb::Message::GetTo(msg));
}

} // namespace github_com_conr2d_raft_tests_interaction
