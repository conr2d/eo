#include "github.com/conr2d/raft/tests/interaction/package.h"

namespace github_com_conr2d_raft_tests_interaction {

// Handle is the entrypoint for data-driven interaction testing. Commands and
// parameters are parsed from the supplied TestData. Errors during data parsing
// are reported via the supplied *testing.T; errors from the raft nodes and the
// storage engine are reported to the output buffer.
auto InteractionEnv::Handle(ptr<InteractionEnv> env, datadriven::TestData d) -> func<std::string> {
  env->Output->Builder->Reset();
  error err{};
  if (auto _eo_switch = d.Cmd; _eo_switch == "_breakpoint"s) {
    // This is a helper case to attach a debugger to when a problem needs
    // to be investigated in a longer test file. In such a case, add the
    // following stanza immediately before the interesting behavior starts:
    //
    // _breakpoint:
    // ----
    // ok
    //
    // and set a breakpoint on the `case` above.
  } else if (_eo_switch == "add-nodes"s) {
    // Example:
    //
    // add-nodes <number-of-nodes-to-add> voters=(1 2 3) learners=(4 5) index=2 content=foo async-storage-writes=true
    err = co_await InteractionEnv::handleAddNodes(env, d);
  } else if (_eo_switch == "campaign"s) {
    // Example:
    //
    // campaign <id-of-candidate>
    err = co_await InteractionEnv::handleCampaign(env, d);
  } else if (_eo_switch == "compact"s) {
    // Example:
    //
    // compact <id> <new-first-index>
    err = co_await InteractionEnv::handleCompact(env, d);
  } else if (_eo_switch == "deliver-msgs"s) {
    // Deliver the messages for a given recipient.
    //
    // Example:
    //
    // deliver-msgs <idx> type=MsgApp drop=(2,3)
    err = co_await InteractionEnv::handleDeliverMsgs(env, d);
  } else if (_eo_switch == "process-ready"s) {
    // Example:
    //
    // process-ready 3
    err = co_await InteractionEnv::handleProcessReady(env, d);
  } else if (_eo_switch == "process-append-thread"s) {
    // Example:
    //
    // process-append-thread 3
    err = co_await InteractionEnv::handleProcessAppendThread(env, d);
  } else if (_eo_switch == "process-apply-thread"s) {
    // Example:
    //
    // process-apply-thread 3
    err = co_await InteractionEnv::handleProcessApplyThread(env, d);
  } else if (_eo_switch == "log-level"s) {
    // Set the log level. NONE disables all output, including from the test
    // harness (except errors).
    //
    // Example:
    //
    // log-level WARN
    err = InteractionEnv::handleLogLevel(env, d);
  } else if (_eo_switch == "raft-log"s) {
    // Print the Raft log.
    //
    // Example:
    //
    // raft-log 3
    err = co_await InteractionEnv::handleRaftLog(env, d);
  } else if (_eo_switch == "raft-state"s) {
    // Print Raft state of all nodes (whether the node is leading,
    // following, etc.). The information for node n is based on
    // n's view.
    err = co_await InteractionEnv::handleRaftState(env);
  } else if (_eo_switch == "set-randomized-election-timeout"s) {
    // Set the randomized election timeout for the given node. Will be reset
    // again when the node changes state.
    //
    // Example:
    //
    // set-randomized-election-timeout 1 timeout=5
    err = InteractionEnv::handleSetRandomizedElectionTimeout(env, d);
  } else if (_eo_switch == "stabilize"s) {
    // Deliver messages to and run process-ready on the set of IDs until
    // no more work is to be done. If no ids are given, all nodes are used.
    //
    // Example:
    //
    // stabilize 1 4
    err = co_await InteractionEnv::handleStabilize(env, d);
  } else if (_eo_switch == "status"s) {
    // Print Raft status.
    //
    // Example:
    //
    // status 5
    err = co_await InteractionEnv::handleStatus(env, d);
  } else if (_eo_switch == "tick-election"s) {
    // Tick an election timeout interval for the given node (but beware the
    // randomized timeout).
    //
    // Example:
    //
    // tick-election 3
    err = co_await InteractionEnv::handleTickElection(env, d);
  } else if (_eo_switch == "tick-heartbeat"s) {
    // Tick a heartbeat interval.
    //
    // Example:
    //
    // tick-heartbeat 3
    err = co_await InteractionEnv::handleTickHeartbeat(env, d);
  } else if (_eo_switch == "transfer-leadership"s) {
    // Transfer the Raft leader.
    //
    // Example:
    //
    // transfer-leadership from=1 to=4
    err = co_await InteractionEnv::handleTransferLeadership(env, d);
  } else if (_eo_switch == "forget-leader"s) {
    // Forgets the current leader of the given node.
    //
    // Example:
    //
    // forget-leader 1
    err = co_await InteractionEnv::handleForgetLeader(env, d);
  } else if (_eo_switch == "send-snapshot"s) {
    // Sends a snapshot to a node. Takes the source and destination node.
    // The message will be queued, but not delivered automatically.
    //
    // Example: send-snapshot 1 3
    co_await InteractionEnv::handleSendSnapshot(env, d);
  } else if (_eo_switch == "propose"s) {
    // Propose an entry.
    //
    // Example:
    //
    // propose 1 foo
    err = co_await InteractionEnv::handlePropose(env, d);
  } else if (_eo_switch == "propose-conf-change"s) {
    // Propose a configuration change, or transition out of a previously
    // proposed joint configuration change that requested explicit
    // transitions. When adding nodes, this command can be used to
    // logically add nodes to the configuration, but add-nodes is needed
    // to "create" the nodes.
    //
    // propose-conf-change node_id [v1=<bool>] [transition=<string>]
    // command string
    // See ConfChangesFromString for command string format.
    // Arguments are:
    //    node_id - the node proposing the configuration change.
    //    v1 - make one change at a time, false by default.
    //    transition - "auto" (the default), "explicit" or "implicit".
    // Example:
    //
    // propose-conf-change 1 transition=explicit
    // v1 v3 l4 r5
    //
    // Example:
    //
    // propose-conf-change 2 v1=true
    // v5
    err = co_await InteractionEnv::handleProposeConfChange(env, d);
  } else if (_eo_switch == "report-unreachable"s) {
    // Calls <1st>.ReportUnreachable(<2nd>).
    //
    // Example:
    // report-unreachable 1 2
    err = co_await InteractionEnv::handleReportUnreachable(env, d);
  } else {
    err = fmt::Errorf("unknown command"s);
  }
  // NB: the highest log level suppresses all output, including that of the
  // handlers. This comes in useful during setup which can be chatty.
  // However, errors are always logged.
  if (err != nullptr) {
    if (RedirectLogger::Quiet(env->Output)) {
      co_return err.Error();
    }
    RedirectLogger::WriteString(env->Output, err.Error());
  }
  if (env->Output->Builder->Len() == 0) {
    co_return "ok"s;
  }
  co_return env->Output->Builder->String();
}

auto firstAsInt(datadriven::TestData d) -> int64_t {
  auto [n, err] = strconv::Atoi(eo::at(d.CmdArgs, 0).Key);
  if (err != nullptr) {
    panic(err);
  }
  return n;
}

auto firstAsNodeIdx(datadriven::TestData d) -> int64_t {
  auto n = firstAsInt(d);
  return n - 1;
}

auto nodeIdxs(datadriven::TestData d) -> slice<int64_t> {
  slice<int64_t> ints{};
  for (auto i = int64_t{0}; i < eo::len(d.CmdArgs); i++) {
    if (eo::len(eo::at(d.CmdArgs, i).Vals) != 0) {
      continue;
    }
    auto [n, err] = strconv::Atoi(eo::at(d.CmdArgs, i).Key);
    if (err != nullptr) {
      panic(err);
    }
    ints = eo::append(ints, {n - 1});
  }
  return ints;
}

} // namespace github_com_conr2d_raft_tests_interaction
