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

#include "go.etcd.io/raft/v3/raftpb/package.h"

namespace go_etcd_io_raft_v3_raftpb {

// MarshalConfChange calls Marshal on the underlying ConfChange or ConfChangeV2
// and returns the result along with the corresponding EntryType.
auto MarshalConfChange(ConfChangeI c) -> std::tuple<EntryType, slice<uint8_t>, error> {
  EntryType typ{};
  slice<uint8_t> ccdata;
  error err{};
  if (c == nullptr) {
    // A nil data unmarshals into an empty ConfChangeV2 and has the benefit
    // that appendEntry can never refuse it based on its size (which
    // registers as zero).
    typ = EntryConfChangeV2;
    ccdata = nullptr;
  } else if (auto [ccv1, ok] = c.AsV1(); ok) {
    typ = EntryConfChange;
    std::tie(ccdata, err) = proto::Marshal(ccv1);
  } else {
    auto ccv2 = c.AsV2();
    typ = EntryConfChangeV2;
    std::tie(ccdata, err) = proto::Marshal(ccv2);
  }
  return {typ, ccdata, err};
}

// AsV2 returns a V2 configuration change carrying out the same operation.
auto ConfChange::AsV2(ptr<ConfChange> c) -> ptr<ConfChangeV2> {
  return New<ConfChangeV2>(ConfChangeV2{
    .Changes = slice<ptr<ConfChangeSingle>>::of({New<ConfChangeSingle>(ConfChangeSingle{
      .Type = ConfChangeType::Enum(ConfChange::GetType(c)),
      .NodeId = New<uint64_t>(ConfChange::GetNodeId(c)),
    })}),
    .Context = c->Context,
  });
}

// AsV1 returns the ConfChange and true.
auto ConfChange::AsV1(ptr<ConfChange> c) -> std::tuple<ptr<ConfChange>, bool> {
  return {c, true};
}

// AsV2 is the identity.
auto ConfChangeV2::AsV2(ptr<ConfChangeV2> c) -> ptr<ConfChangeV2> {
  return c;
}

// AsV1 returns nil and false.
auto ConfChangeV2::AsV1(ptr<ConfChangeV2> c) -> std::tuple<ptr<ConfChange>, bool> {
  return {nullptr, false};
}

// EnterJoint returns two bools. The second bool is true if and only if this
// config change will use Joint Consensus, which is the case if it contains more
// than one change or if the use of Joint Consensus was requested explicitly.
// The first bool can only be true if second one is, and indicates whether the
// Joint State will be left automatically.
auto ConfChangeV2::EnterJoint(ptr<ConfChangeV2> c) -> std::tuple<bool, bool> {
  bool autoLeave{};
  bool ok{};
  // NB: in theory, more config changes could qualify for the "simple"
  // protocol but it depends on the config on top of which the changes apply.
  // For example, adding two learners is not OK if both nodes are part of the
  // base config (i.e. two voters are turned into learners in the process of
  // applying the conf change). In practice, these distinctions should not
  // matter, so we keep it simple and use Joint Consensus liberally.
  if (ConfChangeV2::GetTransition(c) != ConfChangeTransitionAuto || eo::len(c->Changes) > 1) {
    // Use Joint Consensus.
    bool autoLeave{};
    if (auto _eo_switch = ConfChangeV2::GetTransition(c); _eo_switch == ConfChangeTransitionAuto) {
      autoLeave = true;
    } else if (_eo_switch == ConfChangeTransitionJointImplicit) {
      autoLeave = true;
    } else if (_eo_switch == ConfChangeTransitionJointExplicit) {
    } else {
      panic(fmt::Sprintf("unknown transition: %+v"s, c));
    }
    return {autoLeave, true};
  }
  return {false, false};
}

// LeaveJoint is true if the configuration change leaves a joint configuration.
// This is the case if the ConfChangeV2 is zero, with the possible exception of
// the Context field.
auto ConfChangeV2::LeaveJoint(ptr<ConfChangeV2> c) -> bool {
  return ConfChangeV2::GetTransition(c) == ConfChangeTransition_ConfChangeTransitionAuto &&
    eo::len(ConfChangeV2::GetChanges(c)) == 0;
}

// ConfChangesFromString parses a Space-delimited sequence of operations into a
// slice of ConfChangeSingle. The supported operations are:
// - vn: make n a voter,
// - ln: make n a learner,
// - rn: remove n, and
// - un: update n.
auto ConfChangesFromString(std::string s) -> std::tuple<slice<ptr<ConfChangeSingle>>, error> {
  slice<ptr<ConfChangeSingle>> ccs;
  auto toks = strings::Split(strings::TrimSpace(s), " "s);
  if (eo::at(toks, 0) == ""s) {
    toks = nullptr;
  }
  for (auto [_eo_range_key, tok] : eo::range(toks)) {
    if (eo::len(tok) < 2) {
      return {nullptr, fmt::Errorf("unknown token %s"s, tok)};
    }
    auto cc = New<ConfChangeSingle>(ConfChangeSingle{});
    if (auto _eo_switch = eo::at(tok, 0); _eo_switch == 'v') {
      cc->Type = ConfChangeType::Enum(ConfChangeAddNode);
    } else if (_eo_switch == 'l') {
      cc->Type = ConfChangeType::Enum(ConfChangeAddLearnerNode);
    } else if (_eo_switch == 'r') {
      cc->Type = ConfChangeType::Enum(ConfChangeRemoveNode);
    } else if (_eo_switch == 'u') {
      cc->Type = ConfChangeType::Enum(ConfChangeUpdateNode);
    } else {
      return {nullptr, fmt::Errorf("unknown input: %s"s, tok)};
    }
    auto [id, err] = strconv::ParseUint(eo::substr(tok, 1), 10, 64);
    if (err != nullptr) {
      return {nullptr, err};
    }
    cc->NodeId = New<uint64_t>(id);
    ccs = eo::append(ccs, {cc});
  }
  return {ccs, nullptr};
}

// ConfChangesToString is the inverse to ConfChangesFromString.
auto ConfChangesToString(slice<ptr<ConfChangeSingle>> ccs) -> std::string {
  auto buf = New<strings::Builder>();
  for (auto [i, cc] : eo::range(ccs)) {
    if (i > 0) {
      buf->WriteByte(' ');
    }
    if (auto _eo_switch = ConfChangeSingle::GetType(cc); _eo_switch == ConfChangeAddNode) {
      buf->WriteByte('v');
    } else if (_eo_switch == ConfChangeAddLearnerNode) {
      buf->WriteByte('l');
    } else if (_eo_switch == ConfChangeRemoveNode) {
      buf->WriteByte('r');
    } else if (_eo_switch == ConfChangeUpdateNode) {
      buf->WriteByte('u');
    } else {
      buf->WriteString("unknown"s);
    }
    fmt::Fprintf(buf, "%d"s, ConfChangeSingle::GetNodeId(cc));
  }
  return buf->String();
}

} // namespace go_etcd_io_raft_v3_raftpb
