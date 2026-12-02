#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

auto InteractionEnv::handleAddNodes(ptr<InteractionEnv> env, datadriven::TestData d) -> func<error> {
  auto n = firstAsInt(d);
  auto snap = pb::EnsureSnapshot(nullptr);
  auto cfg = New<raft::Config>(raftConfigStub());
  for (auto [_eo_range_key, arg] : eo::range(eo::subslice(d.CmdArgs, 1))) {
    for (auto i : eo::range(eo::len(arg.Vals))) {
      if (auto _eo_switch = arg.Key; _eo_switch == "voters"s) {
        auto id = New<uint64_t>();
        datadriven::CmdArg::Scan(arg, i, id);
        snap->Metadata->ConfState->Voters = eo::append(snap->Metadata->ConfState->Voters, {*id});
      } else if (_eo_switch == "learners"s) {
        auto id = New<uint64_t>();
        datadriven::CmdArg::Scan(arg, i, id);
        snap->Metadata->ConfState->Learners = eo::append(snap->Metadata->ConfState->Learners, {*id});
      } else if (_eo_switch == "inflight"s) {
        datadriven::CmdArg::Scan(arg, i, ptr(cfg, &cfg->MaxInflightMsgs));
      } else if (_eo_switch == "index"s) {
        auto idx = New<uint64_t>();
        datadriven::CmdArg::Scan(arg, i, idx);
        snap->Metadata->Index = New<uint64_t>(*idx);
        cfg->Applied = pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(snap));
      } else if (_eo_switch == "content"s) {
        datadriven::CmdArg::Scan(arg, i, ptr(snap, &snap->Data));
      } else if (_eo_switch == "async-storage-writes"s) {
        datadriven::CmdArg::Scan(arg, i, ptr(cfg, &cfg->AsyncStorageWrites));
      } else if (_eo_switch == "prevote"s) {
        datadriven::CmdArg::Scan(arg, i, ptr(cfg, &cfg->PreVote));
      } else if (_eo_switch == "checkquorum"s) {
        datadriven::CmdArg::Scan(arg, i, ptr(cfg, &cfg->CheckQuorum));
      } else if (_eo_switch == "max-committed-size-per-ready"s) {
        datadriven::CmdArg::Scan(arg, i, ptr(cfg, &cfg->MaxCommittedSizePerReady));
      } else if (_eo_switch == "disable-conf-change-validation"s) {
        datadriven::CmdArg::Scan(arg, i, ptr(cfg, &cfg->DisableConfChangeValidation));
      } else if (_eo_switch == "read-only"s) {
        if (auto _eo_switch = eo::at(arg.Vals, i); _eo_switch == "safe"s) {
          cfg->ReadOnlyOption = raft::ReadOnlySafe;
        } else if (_eo_switch == "lease-based"s) {
          cfg->ReadOnlyOption = raft::ReadOnlyLeaseBased;
        } else {
          co_return fmt::Errorf("invalid read-only option %q"s, eo::at(arg.Vals, i));
        }
      } else if (_eo_switch == "step-down-on-removal"s) {
        datadriven::CmdArg::Scan(arg, i, ptr(cfg, &cfg->StepDownOnRemoval));
      }
    }
  }
  co_return co_await InteractionEnv::AddNodes(env, n, *cfg, snap);
}

auto snapOverrideStorage::Snapshot(snapOverrideStorage s) -> func<std::tuple<ptr<pb::Snapshot>, error>> {
  if (s.snapshotOverride != nullptr) {
    co_return s.snapshotOverride();
  }
  co_return co_await s.Storage.Snapshot();
}

auto snapOverrideStorage::Append(snapOverrideStorage _eo_receiver, slice<ptr<pb::Entry>> _eo_arg_0) -> func<error> {
  return _eo_receiver.Storage.Append(_eo_arg_0);
}

auto snapOverrideStorage::ApplySnapshot(snapOverrideStorage _eo_receiver, ptr<pb::Snapshot> _eo_arg_0) -> func<error> {
  return _eo_receiver.Storage.ApplySnapshot(_eo_arg_0);
}

auto snapOverrideStorage::Compact(snapOverrideStorage _eo_receiver, uint64_t newFirstIndex) -> func<error> {
  return _eo_receiver.Storage.Compact(newFirstIndex);
}

auto snapOverrideStorage::Entries(snapOverrideStorage _eo_receiver,
  uint64_t lo,
  uint64_t hi,
  uint64_t maxSize) -> func<std::tuple<slice<ptr<pb::Entry>>, error>> {
  return _eo_receiver.Storage.Entries(lo, hi, maxSize);
}

auto snapOverrideStorage::FirstIndex(snapOverrideStorage _eo_receiver) -> func<std::tuple<uint64_t, error>> {
  return _eo_receiver.Storage.FirstIndex();
}

auto snapOverrideStorage::InitialState(
  snapOverrideStorage _eo_receiver) -> std::tuple<ptr<pb::HardState>, ptr<pb::ConfState>, error> {
  return _eo_receiver.Storage.InitialState();
}

auto snapOverrideStorage::LastIndex(snapOverrideStorage _eo_receiver) -> func<std::tuple<uint64_t, error>> {
  return _eo_receiver.Storage.LastIndex();
}

auto snapOverrideStorage::SetHardState(snapOverrideStorage _eo_receiver, ptr<pb::HardState> state) -> func<error> {
  return _eo_receiver.Storage.SetHardState(state);
}

auto snapOverrideStorage::Term(snapOverrideStorage _eo_receiver, uint64_t i) -> func<std::tuple<uint64_t, error>> {
  return _eo_receiver.Storage.Term(i);
}

// AddNodes adds n new nodes initialized from the given snapshot (which may be
// empty), and using the cfg as template. They will be assigned consecutive IDs.
auto InteractionEnv::AddNodes(
  ptr<InteractionEnv> env, int64_t n, raft::Config cfg, ptr<pb::Snapshot> snap) -> func<error> {
  auto emptySnapshot = pb::EnsureSnapshot(nullptr);
  snap = pb::EnsureSnapshot(snap);
  auto bootstrap = !proto::Equal(snap, emptySnapshot);
  for (auto i = int64_t{0}; i < n; i++) {
    auto id = uint64_t(1 + eo::len(env->Nodes));
    auto s = snapOverrideStorage{
      .Storage = raft::NewMemoryStorage(),
      // When you ask for a snapshot, you get the most recent snapshot.
      //
      // TODO(tbg): this is sort of clunky, but MemoryStorage itself will
      // give you some fixed snapshot and also the snapshot changes
      // whenever you compact the logs and vice versa, so it's all a bit
      // awkward to use.
      .snapshotOverride = [=]() mutable -> std::tuple<ptr<pb::Snapshot>, error> {
        auto snaps = eo::at(env->Nodes, int64_t(id - 1)).History;
        return {eo::at(snaps, eo::len(snaps) - 1), nullptr};
      },
    };
    if (bootstrap) {
      // NB: we could make this work with 1, but MemoryStorage just
      // doesn't play well with that and it's not a loss of generality.
      if (pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(snap)) <= 1) {
        co_return errors::New("index must be specified as > 1 due to bootstrap"s);
      }
      snap->Metadata->Term = New<uint64_t>(uint64_t(1));
      if (auto err = co_await s.Storage.ApplySnapshot(snap); err != nullptr) {
        co_return err;
      }
      auto [fi, err] = co_await s.Storage.FirstIndex();
      if (err != nullptr) {
        co_return err;
      }
      // At the time of writing and for *MemoryStorage, applying a
      // snapshot also truncates appropriately, but this would change with
      // other storage engines potentially.
      if (auto exp = pb::SnapshotMetadata::GetIndex(pb::Snapshot::GetMetadata(snap)) + 1; fi != exp) {
        co_return fmt::Errorf("failed to establish first index %d; got %d"s, exp, fi);
      }
    }
    auto _eo_shadow_cfg = New<raft::Config>(cfg); // fork the config stub
    _eo_shadow_cfg->ID = id;
    _eo_shadow_cfg->Storage = s;
    if (env->Options->OnConfig != nullptr) {
      env->Options->OnConfig(_eo_shadow_cfg);
      if (_eo_shadow_cfg->ID != id) {
        // This could be supported but then we need to do more work
        // translating back and forth -- not worth it.
        co_return errors::New("OnConfig must not change the ID"s);
      }
    }
    if (_eo_shadow_cfg->Logger != nullptr) {
      co_return errors::New("OnConfig must not set Logger"s);
    }
    _eo_shadow_cfg->Logger = env->Output;

    auto [rn, err] = co_await raft::NewRawNode(_eo_shadow_cfg);
    if (err != nullptr) {
      co_return err;
    }

    auto node = Node{
      .RawNode = rn,
      // TODO(tbg): allow a more general Storage, as long as it also allows
      // us to apply snapshots, append entries, and update the HardState.
      .Storage = s,
      .Config = _eo_shadow_cfg,
      .History = slice<ptr<pb::Snapshot>>::of({snap}),
    };
    env->Nodes = eo::append(env->Nodes, {node});
  }
  co_return nullptr;
}

} // namespace github_com_conr2d_raft_tests_interaction
