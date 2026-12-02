// Copyright 2019 The etcd Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "go.etcd.io/raft/v3/tracker/package.h"

namespace go_etcd_io_raft_v3_tracker {

// ResetState moves the Progress into the specified State, resetting MsgAppFlowPaused,
// PendingSnapshot, and Inflights.
void Progress::ResetState(ptr<Progress> pr, StateType state) {
  pr->MsgAppFlowPaused = false;
  pr->PendingSnapshot = 0;
  pr->State = state;
  _eo_package::Inflights::reset(pr->Inflights);
}

// BecomeProbe transitions into StateProbe. Next is reset to Match+1 or,
// optionally and if larger, the index of the pending snapshot.
void Progress::BecomeProbe(ptr<Progress> pr) {
  // If the original state is StateSnapshot, progress knows that
  // the pending snapshot has been sent to this peer successfully, then
  // probes from pendingSnapshot + 1.
  if (pr->State == StateSnapshot) {
    auto pendingSnapshot = pr->PendingSnapshot;
    Progress::ResetState(pr, StateProbe);
    pr->Next = eo::max(pr->Match + 1, pendingSnapshot + 1);
  } else {
    Progress::ResetState(pr, StateProbe);
    pr->Next = pr->Match + 1;
  }
  pr->sentCommit = eo::min(pr->sentCommit, pr->Next - 1);
}

// BecomeReplicate transitions into StateReplicate, resetting Next to Match+1.
void Progress::BecomeReplicate(ptr<Progress> pr) {
  Progress::ResetState(pr, StateReplicate);
  pr->Next = pr->Match + 1;
}

// BecomeSnapshot moves the Progress to StateSnapshot with the specified pending
// snapshot index.
void Progress::BecomeSnapshot(ptr<Progress> pr, uint64_t snapshoti) {
  Progress::ResetState(pr, StateSnapshot);
  pr->PendingSnapshot = snapshoti;
  pr->Next = snapshoti + 1;
  pr->sentCommit = snapshoti;
}

// SentEntries updates the progress on the given number of consecutive entries
// being sent in a MsgApp, with the given total bytes size, appended at log
// indices >= pr.Next.
//
// Must be used with StateProbe or StateReplicate.
void Progress::SentEntries(ptr<Progress> pr, int64_t entries, uint64_t bytes) {
  if (auto _eo_switch = pr->State; _eo_switch == StateReplicate) {
    if (entries > 0) {
      pr->Next += uint64_t(entries);
      _eo_package::Inflights::Add(pr->Inflights, pr->Next - 1, bytes);
    }
    // If this message overflows the in-flights tracker, or it was already full,
    // consider this message being a probe, so that the flow is paused.
    pr->MsgAppFlowPaused = _eo_package::Inflights::Full(pr->Inflights);
  } else if (_eo_switch == StateProbe) {
    // TODO(pavelkalinnikov): this condition captures the previous behaviour,
    // but we should set MsgAppFlowPaused unconditionally for simplicity, because any
    // MsgApp in StateProbe is a probe, not only non-empty ones.
    if (entries > 0) {
      pr->MsgAppFlowPaused = true;
    }
  } else {
    panic(fmt::Sprintf("sending append in unhandled state %s"s, pr->State));
  }
}

// CanBumpCommit returns true if sending the given commit index can potentially
// advance the follower's commit index.
auto Progress::CanBumpCommit(ptr<Progress> pr, uint64_t index) -> bool {
  // Sending the given commit index may bump the follower's commit index up to
  // Next-1 in normal operation, or higher in some rare cases. Allow sending a
  // commit index eagerly only if we haven't already sent one that bumps the
  // follower's commit all the way to Next-1.
  return index > pr->sentCommit && pr->sentCommit < pr->Next - 1;
}

// SentCommit updates the sentCommit.
void Progress::SentCommit(ptr<Progress> pr, uint64_t commit) {
  pr->sentCommit = commit;
}

// MaybeUpdate is called when an MsgAppResp arrives from the follower, with the
// index acked by it. The method returns false if the given n index comes from
// an outdated message. Otherwise it updates the progress and returns true.
auto Progress::MaybeUpdate(ptr<Progress> pr, uint64_t n) -> bool {
  if (n <= pr->Match) {
    return false;
  }
  pr->Match = n;
  pr->Next = eo::max(pr->Next, n + 1); // invariant: Match < Next
  pr->MsgAppFlowPaused = false;
  return true;
}

// MaybeDecrTo adjusts the Progress to the receipt of a MsgApp rejection. The
// arguments are the index of the append message rejected by the follower, and
// the hint that we want to decrease to.
//
// Rejections can happen spuriously as messages are sent out of order or
// duplicated. In such cases, the rejection pertains to an index that the
// Progress already knows were previously acknowledged, and false is returned
// without changing the Progress.
//
// If the rejection is genuine, Next is lowered sensibly, and the Progress is
// cleared for sending log entries.
auto Progress::MaybeDecrTo(ptr<Progress> pr, uint64_t rejected, uint64_t matchHint) -> bool {
  if (pr->State == StateReplicate) {
    // The rejection must be stale if the progress has matched and "rejected"
    // is smaller than "match".
    if (rejected <= pr->Match) {
      return false;
    }
    // Directly decrease next to match + 1.
    //
    // TODO(tbg): why not use matchHint if it's larger?
    pr->Next = pr->Match + 1;
    // Regress the sentCommit since it unlikely has been applied.
    pr->sentCommit = eo::min(pr->sentCommit, pr->Next - 1);
    return true;
  }

  // The rejection must be stale if "rejected" does not match next - 1. This
  // is because non-replicating followers are probed one entry at a time.
  // The check is a best effort assuming message reordering is rare.
  if (pr->Next - 1 != rejected) {
    return false;
  }

  pr->Next = eo::max(eo::min(rejected, matchHint + 1), pr->Match + 1);
  // Regress the sentCommit since it unlikely has been applied.
  pr->sentCommit = eo::min(pr->sentCommit, pr->Next - 1);
  pr->MsgAppFlowPaused = false;
  return true;
}

// IsPaused returns whether sending log entries to this node has been throttled.
// This is done when a node has rejected recent MsgApps, is currently waiting
// for a snapshot, or has reached the MaxInflightMsgs limit. In normal
// operation, this is false. A throttled node will be contacted less frequently
// until it has reached a state in which it's able to accept a steady stream of
// log entries again.
auto Progress::IsPaused(ptr<Progress> pr) -> bool {
  if (auto _eo_switch = pr->State; _eo_switch == StateProbe) {
    return pr->MsgAppFlowPaused;
  } else if (_eo_switch == StateReplicate) {
    return pr->MsgAppFlowPaused;
  } else if (_eo_switch == StateSnapshot) {
    return true;
  } else {
    panic("unexpected state"s);
  }
}

auto Progress::String(ptr<Progress> pr) -> std::string {
  auto buf = New<strings::Builder>();
  fmt::Fprintf(buf, "%s match=%d next=%d"s, pr->State, pr->Match, pr->Next);
  if (pr->IsLearner) {
    fmt::Fprint(buf, " learner"s);
  }
  if (Progress::IsPaused(pr)) {
    fmt::Fprint(buf, " paused"s);
  }
  if (pr->PendingSnapshot > 0) {
    fmt::Fprintf(buf, " pendingSnap=%d"s, pr->PendingSnapshot);
  }
  if (!pr->RecentActive) {
    fmt::Fprint(buf, " inactive"s);
  }
  if (auto n = _eo_package::Inflights::Count(pr->Inflights); n > 0) {
    fmt::Fprintf(buf, " inflight=%d"s, n);
    if (_eo_package::Inflights::Full(pr->Inflights)) {
      fmt::Fprint(buf, "[full]"s);
    }
  }
  return buf->String();
}

// String prints the ProgressMap in sorted key order, one Progress per line.
auto ProgressMap::String(ProgressMap m) -> std::string {
  auto ids = eo::make_slice<uint64_t>(0, eo::len(m));
  for (auto [k, _eo_range_value] : eo::range(m)) {
    ids = eo::append(ids, {k});
  }
  slices::Sort(ids);
  auto buf = New<strings::Builder>();
  for (auto [_eo_range_key, id] : eo::range(ids)) {
    fmt::Fprintf(buf, "%d: %s\n"s, id, eo::map_get(m, id));
  }
  return buf->String();
}

} // namespace go_etcd_io_raft_v3_tracker
