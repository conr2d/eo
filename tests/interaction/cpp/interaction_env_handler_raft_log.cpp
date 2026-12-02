#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleRaftLog(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto idx = firstAsNodeIdx(d);
  co_return co_await InteractionEnv::RaftLog(env, idx);
}

// RaftLog pretty prints the raft log to the output buffer.
auto InteractionEnv::RaftLog(ptr<InteractionEnv> env, int64_t idx) -> func<error> {
  auto s = eo::at(env->Nodes, idx).Storage;
  auto [fi, err] = co_await s.FirstIndex();
  if (err != nullptr) {
    co_return err;
  }
  uint64_t li{};
  std::tie(li, err) = co_await s.LastIndex();
  if (err != nullptr) {
    co_return err;
  }
  if (li < fi) {
    // TODO(tbg): this is what MemoryStorage returns, but unclear if it's
    // the "correct" thing to do.
    fmt::Fprintf(env->Output, "log is empty: first index=%d, last index=%d"s, fi, li);
    co_return nullptr;
  }
  slice<ptr<pb::Entry>> ents{};
  std::tie(ents, err) = co_await s.Entries(fi, li + 1, 18446744073709551615u);
  if (err != nullptr) {
    co_return err;
  }
  RedirectLogger::WriteString(env->Output, raft::DescribeEntries(ents, defaultEntryFormatter));
  co_return err;
}

} // namespace github_com_conr2d_raft_tests_interaction
