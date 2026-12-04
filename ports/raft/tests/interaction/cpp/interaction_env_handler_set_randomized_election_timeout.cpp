#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleSetRandomizedElectionTimeout(ptr<InteractionEnv> env, datadriven::TestData d) -> error {
  auto idx = firstAsNodeIdx(d);
  auto timeout = New<int64_t>();
  datadriven::TestData::ScanArgs(ref(d), "timeout"s, slice<any>::of({timeout}));
  if (*timeout == 0) {
    panic("timeout must not be zero"s);
  }

  env->Options->SetRandomizedElectionTimeout(eo::at(env->Nodes, idx).RawNode, *timeout);
  return nullptr;
}

} // namespace github_com_conr2d_raft_tests_interaction
