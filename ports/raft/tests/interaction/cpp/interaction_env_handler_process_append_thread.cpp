#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleProcessAppendThread(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto idxs = nodeIdxs(d);
  for (auto [_eo_range_key, idx] : eo::range(idxs)) {
    error err{};
    if (eo::len(idxs) > 1) {
      fmt::Fprintf(env->Output, "> %d processing append thread\n"s, idx + 1);
      co_await InteractionEnv::withIndent(env,
        [=, &err]() mutable -> func<> { err = co_await InteractionEnv::ProcessAppendThread(env, idx); });
    } else {
      err = co_await InteractionEnv::ProcessAppendThread(env, idx);
    }
    if (err != nullptr) {
      co_return err;
    }
  }
  co_return nullptr;
}

// ProcessAppendThread runs processes a single message on the "append" thread of
// the node with the given index.
auto InteractionEnv::ProcessAppendThread(ptr<InteractionEnv> env, int64_t idx) -> func<error> {
  auto n = ptr(env->Nodes, &eo::at(env->Nodes, idx));
  if (eo::len(n->AppendWork) == 0) {
    RedirectLogger::WriteString(env->Output, "no append work to perform"s);
    co_return nullptr;
  }
  auto m = eo::at(n->AppendWork, 0);
  n->AppendWork = eo::subslice(n->AppendWork, 1);

  auto resps = raftpb::Message::GetResponses(m);
  m->Responses = nullptr;
  RedirectLogger::WriteString(env->Output, "Processing:\n"s);
  RedirectLogger::WriteString(env->Output, raft::DescribeMessage(m, defaultEntryFormatter) + "\n"s);
  auto st = New<raftpb::HardState>(raftpb::HardState{
    .Term = New<uint64_t>(raftpb::Message::GetTerm(m)),
    .Vote = New<uint64_t>(raftpb::Message::GetVote(m)),
    .Commit = New<uint64_t>(raftpb::Message::GetCommit(m)),
  });
  auto snap = raftpb::Message::GetSnapshot(m);
  ptr<raftpb::Snapshot> cloned{};
  if (snap != nullptr) {
    cloned = eo::type_assert<ptr<raftpb::Snapshot>>(proto::Clone(snap));
  }
  cloned = raftpb::EnsureSnapshot(cloned);
  if (auto err = co_await processAppend(n, st, raftpb::Message::GetEntries(m), cloned); err != nullptr) {
    co_return err;
  }

  RedirectLogger::WriteString(env->Output, "Responses:\n"s);
  for (auto [_eo_range_key, m] : eo::range(resps)) {
    RedirectLogger::WriteString(env->Output, raft::DescribeMessage(m, defaultEntryFormatter) + "\n"s);
  }
  env->Messages = eo::append_slice(env->Messages, resps);
  co_return nullptr;
}

auto processAppend(
  ptr<Node> n, ptr<raftpb::HardState> st, slice<ptr<raftpb::Entry>> ents, ptr<raftpb::Snapshot> snap) -> func<error> {
  // TODO(tbg): the order of operations here is not necessarily safe. See:
  // https://github.com/etcd-io/etcd/pull/10861
  auto s = n->Storage;
  if (!raft::IsEmptyHardState(st)) {
    if (auto err = co_await s.SetHardState(st); err != nullptr) {
      co_return err;
    }
  }
  if (!raft::IsEmptySnap(snap)) {
    if (eo::len(ents) > 0) {
      co_return errors::New("can't apply snapshot and entries at the same time"s);
    }
    co_return co_await s.ApplySnapshot(snap);
  }
  co_return co_await s.Append(ents);
}

} // namespace github_com_conr2d_raft_tests_interaction
