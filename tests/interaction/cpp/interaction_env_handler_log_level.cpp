#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleLogLevel(ptr<InteractionEnv> env, datadriven::TestData d) -> error {
  return InteractionEnv::LogLevel(env, eo::at(d.CmdArgs, 0).Key);
}

auto InteractionEnv::LogLevel(ptr<InteractionEnv> env, std::string name) -> error {
  for (auto [i, s] : eo::range(lvlNames)) {
    if (strings::EqualFold(s, name)) {
      env->Output->Lvl = i;
      return nullptr;
    }
  }
  return fmt::Errorf("log levels must be either of %v"s, lvlNames);
}

} // namespace github_com_conr2d_raft_tests_interaction
