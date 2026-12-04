#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleProposeConfChange(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto idx = firstAsNodeIdx(d);
  bool v1{};
  auto transition = raftpb::ConfChangeTransitionAuto;
  for (auto [_eo_range_key, arg] : eo::range(eo::subslice(d.CmdArgs, 1))) {
    for (auto [_eo_range_key, val] : eo::range(arg.Vals)) {
      if (auto _eo_switch = arg.Key; _eo_switch == "v1"s) {
        error err{};
        std::tie(v1, err) = strconv::ParseBool(val);
        if (err != nullptr) {
          co_return err;
        }
      } else if (_eo_switch == "transition"s) {
        if (auto _eo_switch = val; _eo_switch == "auto"s) {
          transition = raftpb::ConfChangeTransitionAuto;
        } else if (_eo_switch == "implicit"s) {
          transition = raftpb::ConfChangeTransitionJointImplicit;
        } else if (_eo_switch == "explicit"s) {
          transition = raftpb::ConfChangeTransitionJointExplicit;
        } else {
          co_return fmt::Errorf("unknown transition %s"s, val);
        }
      } else {
        co_return fmt::Errorf("unknown command %s"s, arg.Key);
      }
    }
  }

  auto [ccs, err] = raftpb::ConfChangesFromString(d.Input);
  if (err != nullptr) {
    co_return err;
  }

  raftpb::ConfChangeI c{};
  if (v1) {
    if (eo::len(ccs) > 1 || transition != raftpb::ConfChangeTransitionAuto) {
      co_return fmt::Errorf("v1 conf change can only have one operation and no transition"s);
    }
    c = New<raftpb::ConfChange>(raftpb::ConfChange{
      .Type = raftpb::ConfChangeType::Enum(raftpb::ConfChangeSingle::GetType(eo::at(ccs, 0))),
      .NodeId = New<uint64_t>(raftpb::ConfChangeSingle::GetNodeId(eo::at(ccs, 0))),
    });
  } else {
    c = New<raftpb::ConfChangeV2>(raftpb::ConfChangeV2{
      .Transition = raftpb::ConfChangeTransition::Enum(transition),
      .Changes = ccs,
    });
  }
  co_return co_await InteractionEnv::ProposeConfChange(env, idx, c);
}

// ProposeConfChange proposes a configuration change on the node with the given index.
auto InteractionEnv::ProposeConfChange(ptr<InteractionEnv> env, int64_t idx, raftpb::ConfChangeI c) -> func<error> {
  co_return co_await raft::RawNode::ProposeConfChange(eo::at(env->Nodes, idx).RawNode, c);
}

} // namespace github_com_conr2d_raft_tests_interaction
