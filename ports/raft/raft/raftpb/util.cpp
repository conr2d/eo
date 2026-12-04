// Copyright 2026 The etcd Authors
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

#include "go.etcd.io/raft/v3/raftpb/package.h"

namespace go_etcd_io_raft_v3_raftpb {

// EnsureConfState ensures that cs and all of its pointer fields are non-nil.
// If cs is nil, a new ConfState is allocated. Any nil pointer field is set to
// point to its zero value. Returns the resulting cs.
auto EnsureConfState(ptr<ConfState> cs) -> ptr<ConfState> {
  if (cs == nullptr) {
    cs = New<ConfState>();
  }
  if (cs->AutoLeave == nullptr) {
    cs->AutoLeave = New<bool>(false);
  }
  return cs;
}

// EnsureSnapshotMetadata ensures that m and all of its pointer fields are
// non-nil. If m is nil, a new SnapshotMetadata is allocated. Any nil pointer
// field is set to point to its zero value. Returns the resulting m.
auto EnsureSnapshotMetadata(ptr<SnapshotMetadata> m) -> ptr<SnapshotMetadata> {
  if (m == nullptr) {
    m = New<SnapshotMetadata>();
  }
  auto newConfState = EnsureConfState(m->ConfState);
  if (m->ConfState == nullptr) {
    // ConfState in a SnapshotMetadata is guaranteed to be non-nil, so in most cases
    // we don't need to update m.ConfState, which also avoids potential races.
    m->ConfState = newConfState;
  }

  if (m->Index == nullptr) {
    m->Index = New<uint64_t>();
  }
  if (m->Term == nullptr) {
    m->Term = New<uint64_t>();
  }
  return m;
}

// EnsureSnapshot ensures that s and all of its pointer fields are non-nil.
// If s is nil, a new Snapshot is allocated. Any nil pointer field is set to
// point to its zero value. Returns the resulting s.
auto EnsureSnapshot(ptr<Snapshot> s) -> ptr<Snapshot> {
  if (s == nullptr) {
    s = New<Snapshot>();
  }
  auto newMedata = EnsureSnapshotMetadata(s->Metadata);
  if (s->Metadata == nullptr) {
    // Metadata in a snapshot is guaranteed to be non-nil, so in most cases
    // we don't need to update s.Metadata, which also avoids potential races.
    s->Metadata = newMedata;
  }
  return s;
}

} // namespace go_etcd_io_raft_v3_raftpb
