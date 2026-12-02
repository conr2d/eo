#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleProcessApplyThread(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto idxs = nodeIdxs(d);
  for (auto [_eo_range_key, idx] : eo::range(idxs)) {
    error err{};
    if (eo::len(idxs) > 1) {
      fmt::Fprintf(env->Output, "> %d processing apply thread\n"s, idx + 1);
      co_await InteractionEnv::withIndent(env,
        [=, &err]() mutable -> func<> { err = co_await InteractionEnv::ProcessApplyThread(env, idx); });
    } else {
      err = co_await InteractionEnv::ProcessApplyThread(env, idx);
    }
    if (err != nullptr) {
      co_return err;
    }
  }
  co_return nullptr;
}

// ProcessApplyThread runs processes a single message on the "apply" thread of
// the node with the given index.
auto InteractionEnv::ProcessApplyThread(ptr<InteractionEnv> env, int64_t idx) -> func<error> {
  auto n = ptr(env->Nodes, &eo::at(env->Nodes, idx));
  if (eo::len(n->ApplyWork) == 0) {
    RedirectLogger::WriteString(env->Output, "no apply work to perform"s);
    co_return nullptr;
  }
  auto m = eo::at(n->ApplyWork, 0);
  n->ApplyWork = eo::subslice(n->ApplyWork, 1);

  auto resps = raftpb::Message::GetResponses(m);
  m->Responses = nullptr;
  RedirectLogger::WriteString(env->Output, "Processing:\n"s);
  RedirectLogger::WriteString(env->Output, raft::DescribeMessage(m, defaultEntryFormatter) + "\n"s);
  if (auto err = co_await processApply(n, raftpb::Message::GetEntries(m)); err != nullptr) {
    co_return err;
  }

  RedirectLogger::WriteString(env->Output, "Responses:\n"s);
  for (auto [_eo_range_key, m] : eo::range(resps)) {
    RedirectLogger::WriteString(env->Output, raft::DescribeMessage(m, defaultEntryFormatter) + "\n"s);
  }
  env->Messages = eo::append_slice(env->Messages, resps);
  co_return nullptr;
}

auto processApply(ptr<Node> n, slice<ptr<raftpb::Entry>> ents) -> func<error> {
  for (auto [_eo_range_key, ent] : eo::range(ents)) {
    slice<uint8_t> update{};
    ptr<raftpb::ConfState> cs{};
    if (auto _eo_switch = raftpb::Entry::GetType(ent); _eo_switch == raftpb::EntryConfChange) {
      auto cc = New<raftpb::ConfChange>(raftpb::ConfChange{});
      if (auto err = proto::Unmarshal(raftpb::Entry::GetData(ent), cc); err != nullptr) {
        co_return err;
      }
      update = cc->Context;
      cs = co_await raft::RawNode::ApplyConfChange(n->RawNode, cc);
    } else if (_eo_switch == raftpb::EntryConfChangeV2) {
      auto cc = New<raftpb::ConfChangeV2>(raftpb::ConfChangeV2{});
      if (auto err = proto::Unmarshal(raftpb::Entry::GetData(ent), cc); err != nullptr) {
        co_return err;
      }
      cs = co_await raft::RawNode::ApplyConfChange(n->RawNode, cc);
      update = cc->Context;
    } else {
      update = raftpb::Entry::GetData(ent);
    }

    // Record the new state by starting with the current state and applying
    // the command.
    auto lastSnap = eo::at(n->History, eo::len(n->History) - 1);
    auto snap = raftpb::EnsureSnapshot(nullptr);
    snap->Data = eo::append_slice(snap->Data, lastSnap->Data);
    // NB: this hard-codes an "appender" state machine.
    snap->Data = eo::append_slice(snap->Data, update);
    snap->Metadata->Index = New<uint64_t>(raftpb::Entry::GetIndex(ent));
    snap->Metadata->Term = New<uint64_t>(raftpb::Entry::GetTerm(ent));
    if (cs == nullptr) {
      auto sl = n->History;
      cs = raftpb::SnapshotMetadata::GetConfState(raftpb::Snapshot::GetMetadata(eo::at(sl, eo::len(sl) - 1)));
    }
    snap->Metadata->ConfState = cs;
    n->History = eo::append(n->History, {snap});
  }
  co_return nullptr;
}

} // namespace github_com_conr2d_raft_tests_interaction
