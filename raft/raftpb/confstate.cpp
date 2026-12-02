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

// Equivalent returns a nil error if the inputs describe the same configuration.
// On mismatch, returns a descriptive error showing the differences.
auto ConfState::Equivalent(ptr<ConfState> cs, ptr<ConfState> cs2) -> error {
  if (cs == nullptr || cs2 == nullptr) {
    return fmt::Errorf("cannot compare ConfState: nil input (left=%v, right=%v)"s, cs == nullptr, cs2 == nullptr);
  }

  auto cs1v = eo::type_assert<ptr<ConfState>>(proto::Clone(cs));
  auto cs2v = eo::type_assert<ptr<ConfState>>(proto::Clone(cs2));

  auto s = [=](ptr<slice<uint64_t>> sl) mutable -> void { slices::Sort(*sl); };
  for (auto [_eo_range_key, c] : eo::range(slice<ptr<ConfState>>::of({cs1v, cs2v}))) {
    s(ptr(c, &c->Voters));
    s(ptr(c, &c->Learners));
    s(ptr(c, &c->VotersOutgoing));
    s(ptr(c, &c->LearnersNext));

    // Treat nil AutoLeave as false.
    auto autoLeave = New<bool>(ConfState::GetAutoLeave(c));
    c->AutoLeave = autoLeave;
  }

  if (!proto::Equal(cs1v, cs2v)) {
    return fmt::Errorf("ConfStates not equivalent after sorting:\n%+#v\n%+#v\nInputs were:\n%+#v\n%+#v"s,
      cs1v,
      cs2v,
      cs,
      cs2);
  }
  return nullptr;
}

} // namespace go_etcd_io_raft_v3_raftpb
