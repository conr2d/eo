// The test of etcd raft's raftpb package and of the protobuf runtime under it:
//
//   - TestLeaveJoint of raftpb/confchange_test.go and TestConfState_Equivalent of
//     raftpb/confstate_test.go, with t.Errorf and require as printed results. TestProtoMemorySizes of
//     raft_test.go checks unsafe.Sizeof of the messages, which is not Go's in the translation;
//   - the edge cases of proto.Size, Marshal, Unmarshal, Clone, and Equal: nil and invalid messages,
//     empty messages, nil and empty fields, and the recursion limit; and of the String method:
//     escapes, nested and repeated messages, unknown enum values, and unknown fields and groups;
//   - a random test: wire bytes generated from a seeded generator for every message type, with
//     known fields of the right and the wrong wire type, unknown fields and groups, packed and
//     unpacked repeated fields, overlong varints, and truncated or corrupt input. Each input is
//     unmarshaled, and the message is printed field by field and with String, marshaled, sized,
//     cloned, compared, and marshaled again after a second unmarshal. The first records print in
//     full and the rest as a hash.
//
// Go prefixes protobuf errors with "proto: " in regular or non-breaking spaces, chosen by a hash of
// the binary, so errors print with regular spaces. By the same hash, String writes one or two
// spaces between fields, so String's output prints with one.
#include "github.com/conr2d/raft/tests/raftpb/package.h"

namespace github_com_conr2d_raft_tests_raftpb {

void emit(std::string s) {
  out.WriteString(s);
  out.WriteByte(10);
}

void flush() {
  fmt::Print(out.String());
  out.Reset();
}

auto errText(error err) -> std::string {
  if (err == nullptr) {
    return "<nil>"s;
  }
  return strings::ReplaceAll(err.Error(), " "s, " "s);
}

auto text(any v) -> std::string {
  auto s = fmt::Sprint(v);
  if (!doubled) {
    return s;
  }
  strings::Builder b;
  auto quoted = false;
  for (auto i = int64_t{0}; i < eo::len(s); i++) {
    auto c = eo::at(s, i);
    if (quoted && c == '\\') {
      b.WriteByte(c);
      i++;
      c = eo::at(s, i);
    } else if (c == '"') {
      quoted = !quoted;
    } else if (!quoted && c == ' ' && i + 1 < eo::len(s) && eo::at(s, i + 1) == ' ') {
      continue;
    }
    b.WriteByte(c);
  }
  return b.String();
}

auto rng::next(ptr<rng> r) -> uint64_t {
  r->state = r->state * 6364136223846793005 + 1442695040888963407;
  return r->state >> 11;
}

auto rng::intn(ptr<rng> r, int64_t n) -> int64_t {
  return int64_t(rng::next(r) % uint64_t(n));
}

auto rng::varint(ptr<rng> r) -> uint64_t {
  if (auto _eo_switch = rng::intn(r, 6); _eo_switch == 0) {
    return uint64_t(rng::intn(r, 3));
  } else if (_eo_switch == 1) {
    return uint64_t(rng::intn(r, 128));
  } else if (_eo_switch == 2) {
    return uint64_t(rng::intn(r, 1 << 14));
  } else if (_eo_switch == 3) {
    auto _eo_call_0 = rng::next(r);
    auto _eo_call_1 = rng::intn(r, 53);
    return eo::shr(_eo_call_0, uint64_t(_eo_call_1));
  } else if (_eo_switch == 4) {
    return ~uint64_t(0) - uint64_t(rng::intn(r, 3));
  } else {
    return eo::shl(uint64_t{1}, uint64_t(rng::intn(r, 64)));
  }
}

auto appendVarint(slice<uint8_t> b, uint64_t v) -> slice<uint8_t> {
  while (v >= 0x80) {
    b = eo::append(b, {uint8_t(uint8_t(v) | 0x80)});
    v >>= 7;
  }
  return eo::append(b, {uint8_t(v)});
}

auto appendTag(slice<uint8_t> b, uint64_t num, uint64_t typ) -> slice<uint8_t> {
  return appendVarint(b, num << 3 | typ);
}

auto randBytes(ptr<rng> r) -> slice<uint8_t> {
  auto n = rng::intn(r, 6);
  auto b = eo::make_slice<uint8_t>(n);
  for (auto i : eo::range(eo::len(b))) {
    eo::at(b, i) = uint8_t(rng::next(r));
  }
  return b;
}

// genValue appends a value of wire type typ, or a group of field num.
auto genValue(ptr<rng> r, slice<uint8_t> b, uint64_t num, uint64_t typ, int64_t depth) -> slice<uint8_t> {
  if (auto _eo_switch = typ; _eo_switch == 0) {
    auto v = rng::varint(r);
    if (rng::intn(r, 20) == 0) {
      // An overlong varint: the value with an extra zero group.
      while (v >= 0x80) {
        b = eo::append(b, {uint8_t(uint8_t(v) | 0x80)});
        v >>= 7;
      }
      return eo::append(b, {uint8_t(uint8_t(v) | 0x80), uint8_t(0)});
    }
    return appendVarint(b, v);
  } else if (_eo_switch == 1) {
    for (auto i = int64_t{0}; i < 8; i++) {
      b = eo::append(b, {uint8_t(rng::next(r))});
    }
    return b;
  } else if (_eo_switch == 5) {
    for (auto i = int64_t{0}; i < 4; i++) {
      b = eo::append(b, {uint8_t(rng::next(r))});
    }
    return b;
  } else if (_eo_switch == 2) {
    auto v = randBytes(r);
    b = appendVarint(b, uint64_t(eo::len(v)));
    return eo::append_slice(b, v);
  } else {
    // A group: fields, then the end marker, which rarely mismatches.
    for (auto i = rng::intn(r, 3); i > 0 && depth < 4; i--) {
      auto inner = uint64_t(rng::intn(r, 5) + 1);
      auto itype = eo::at(slice<uint64_t>::of({0, 1, 2, 5, 3}), rng::intn(r, 5));
      b = appendTag(b, inner, itype);
      b = genValue(r, b, inner, itype, depth + 1);
    }
    auto end = num;
    if (rng::intn(r, 30) == 0) {
      end++;
    }
    return appendTag(b, end, 4);
  }
}

// gen returns the wire bytes of a random message of type name.
auto gen(ptr<rng> r, std::string name, int64_t depth) -> slice<uint8_t> {
  slice<uint8_t> b;
  auto fields = eo::map_get(schema, name);
  for (auto i = rng::intn(r, 7); i > 0; i--) {
    if (rng::intn(r, 6) == 0) {
      // An unknown field.
      auto num = uint64_t(15 + rng::intn(r, 10));
      if (rng::intn(r, 10) == 0) {
        num = uint64_t((1 << 29) - 1);
      }
      auto typ = eo::at(slice<uint64_t>::of({0, 1, 2, 5, 3}), rng::intn(r, 5));
      b = appendTag(b, num, typ);
      b = genValue(r, b, num, typ, depth);
      continue;
    }
    auto f = eo::at(fields, rng::intn(r, eo::len(fields)));
    if (rng::intn(r, 12) == 0) {
      // The field with a wire type that may be wrong.
      auto typ = eo::at(slice<uint64_t>::of({0, 1, 2, 5, 3}), rng::intn(r, 5));
      b = appendTag(b, f.num, typ);
      b = genValue(r, b, f.num, typ, depth);
      continue;
    }
    if (auto _eo_switch = f.kind; _eo_switch == 'v') {
      b = appendTag(b, f.num, 0);
      b = genValue(r, b, f.num, 0, depth);
    } else if (_eo_switch == 'b') {
      b = appendTag(b, f.num, 2);
      b = genValue(r, b, f.num, 2, depth);
    } else if (_eo_switch == 'r') {
      if (rng::intn(r, 3) == 0) {
        // Packed.
        slice<uint8_t> p;
        for (auto j = rng::intn(r, 4); j > 0; j--) {
          p = appendVarint(p, rng::varint(r));
        }
        b = appendTag(b, f.num, 2);
        b = appendVarint(b, uint64_t(eo::len(p)));
        b = eo::append_slice(b, p);
      } else {
        b = appendTag(b, f.num, 0);
        b = genValue(r, b, f.num, 0, depth);
      }
    } else {
      slice<uint8_t> sub;
      if (depth < 3) {
        sub = gen(r, f.sub, depth + 1);
      }
      b = appendTag(b, f.num, 2);
      b = appendVarint(b, uint64_t(eo::len(sub)));
      b = eo::append_slice(b, sub);
    }
  }
  if (depth == 0 && rng::intn(r, 15) == 0 && eo::len(b) > 0) {
    if (auto _eo_switch = rng::intn(r, 3); _eo_switch == 0) {
      b = eo::subslice(b, 0, eo::len(b) - 1);
    } else if (_eo_switch == 1) {
      b = eo::append(b, {uint8_t(0xff)});
    } else {
      auto _eo_call_0 = rng::intn(r, eo::len(b));
      auto _eo_call_1 = rng::intn(r, 8);
      eo::at(b, _eo_call_0) ^= eo::shl(uint8_t{1}, uint64_t(_eo_call_1));
    }
  }
  return b;
}

auto newMessage(std::string name) -> proto::Message {
  if (auto _eo_switch = name; _eo_switch == "Entry"s) {
    return New<raftpb::Entry>(raftpb::Entry{});
  } else if (_eo_switch == "SnapshotMetadata"s) {
    return New<raftpb::SnapshotMetadata>(raftpb::SnapshotMetadata{});
  } else if (_eo_switch == "Snapshot"s) {
    return New<raftpb::Snapshot>(raftpb::Snapshot{});
  } else if (_eo_switch == "Message"s) {
    return New<raftpb::Message>(raftpb::Message{});
  } else if (_eo_switch == "HardState"s) {
    return New<raftpb::HardState>(raftpb::HardState{});
  } else if (_eo_switch == "ConfState"s) {
    return New<raftpb::ConfState>(raftpb::ConfState{});
  } else if (_eo_switch == "ConfChange"s) {
    return New<raftpb::ConfChange>(raftpb::ConfChange{});
  } else if (_eo_switch == "ConfChangeSingle"s) {
    return New<raftpb::ConfChangeSingle>(raftpb::ConfChangeSingle{});
  } else {
    return New<raftpb::ConfChangeV2>(raftpb::ConfChangeV2{});
  }
}

auto u64(const auto& p) -> std::string {
  if (p == nullptr) {
    return "-"s;
  }
  return fmt::Sprint(*p);
}

auto boolean(const auto& p) -> std::string {
  if (p == nullptr) {
    return "-"s;
  }
  return fmt::Sprint(*p);
}

auto bytesText(slice<uint8_t> b) -> std::string {
  if (b == nullptr) {
    return "-"s;
  }
  return fmt::Sprintf("[%x]"s, b);
}

auto u64s(slice<uint64_t> s) -> std::string {
  if (s == nullptr) {
    return "-"s;
  }
  return fmt::Sprint(s);
}

// dump prints every field of m, with "-" for nil.
auto dump(proto::Message m) -> std::string {
  if (auto _eo_type_switch = m; eo::holds<ptr<raftpb::Entry>>(_eo_type_switch)) {
    auto x = eo::type_assert<ptr<raftpb::Entry>>(_eo_type_switch);
    if (x == nullptr) {
      return "nil"s;
    }
    auto t = "-"s;
    if (x->Type != nullptr) {
      t = raftpb::EntryType::String(*x->Type);
    }
    return fmt::Sprintf("Entry{%s %s %s %s}"s, u64(x->Term), u64(x->Index), t, bytesText(x->Data));
  } else if (eo::holds<ptr<raftpb::SnapshotMetadata>>(_eo_type_switch)) {
    auto x = eo::type_assert<ptr<raftpb::SnapshotMetadata>>(_eo_type_switch);
    if (x == nullptr) {
      return "nil"s;
    }
    return fmt::Sprintf("SnapshotMetadata{%s %s %s}"s, dump(x->ConfState), u64(x->Index), u64(x->Term));
  } else if (eo::holds<ptr<raftpb::Snapshot>>(_eo_type_switch)) {
    auto x = eo::type_assert<ptr<raftpb::Snapshot>>(_eo_type_switch);
    if (x == nullptr) {
      return "nil"s;
    }
    return fmt::Sprintf("Snapshot{%s %s}"s, bytesText(x->Data), dump(x->Metadata));
  } else if (eo::holds<ptr<raftpb::Message>>(_eo_type_switch)) {
    auto x = eo::type_assert<ptr<raftpb::Message>>(_eo_type_switch);
    if (x == nullptr) {
      return "nil"s;
    }
    auto t = "-"s;
    if (x->Type != nullptr) {
      t = raftpb::MessageType::String(*x->Type);
    }
    auto entries = "-"s;
    if (x->Entries != nullptr) {
      auto parts = slice<std::string>::of({});
      for (auto [_eo_range_key, e] : eo::range(x->Entries)) {
        parts = eo::append(parts, {dump(e)});
      }
      entries = "["s + strings::Join(parts, " "s) + "]"s;
    }
    auto responses = "-"s;
    if (x->Responses != nullptr) {
      auto parts = slice<std::string>::of({});
      for (auto [_eo_range_key, e] : eo::range(x->Responses)) {
        parts = eo::append(parts, {dump(e)});
      }
      responses = "["s + strings::Join(parts, " "s) + "]"s;
    }
    return fmt::Sprintf("Message{%s %s %s %s %s %s %s %s %s %s %s %s %s %s}"s,
      t,
      u64(x->To),
      u64(x->From),
      u64(x->Term),
      u64(x->LogTerm),
      u64(x->Index),
      entries,
      u64(x->Commit),
      u64(x->Vote),
      dump(x->Snapshot),
      boolean(x->Reject),
      u64(x->RejectHint),
      bytesText(x->Context),
      responses);
  } else if (eo::holds<ptr<raftpb::HardState>>(_eo_type_switch)) {
    auto x = eo::type_assert<ptr<raftpb::HardState>>(_eo_type_switch);
    if (x == nullptr) {
      return "nil"s;
    }
    return fmt::Sprintf("HardState{%s %s %s}"s, u64(x->Term), u64(x->Vote), u64(x->Commit));
  } else if (eo::holds<ptr<raftpb::ConfState>>(_eo_type_switch)) {
    auto x = eo::type_assert<ptr<raftpb::ConfState>>(_eo_type_switch);
    if (x == nullptr) {
      return "nil"s;
    }
    return fmt::Sprintf("ConfState{%s %s %s %s %s}"s,
      u64s(x->Voters),
      u64s(x->Learners),
      u64s(x->VotersOutgoing),
      u64s(x->LearnersNext),
      boolean(x->AutoLeave));
  } else if (eo::holds<ptr<raftpb::ConfChange>>(_eo_type_switch)) {
    auto x = eo::type_assert<ptr<raftpb::ConfChange>>(_eo_type_switch);
    if (x == nullptr) {
      return "nil"s;
    }
    auto t = "-"s;
    if (x->Type != nullptr) {
      t = raftpb::ConfChangeType::String(*x->Type);
    }
    return fmt::Sprintf("ConfChange{%s %s %s %s}"s, t, u64(x->NodeId), bytesText(x->Context), u64(x->Id));
  } else if (eo::holds<ptr<raftpb::ConfChangeSingle>>(_eo_type_switch)) {
    auto x = eo::type_assert<ptr<raftpb::ConfChangeSingle>>(_eo_type_switch);
    if (x == nullptr) {
      return "nil"s;
    }
    auto t = "-"s;
    if (x->Type != nullptr) {
      t = raftpb::ConfChangeType::String(*x->Type);
    }
    return fmt::Sprintf("ConfChangeSingle{%s %s}"s, t, u64(x->NodeId));
  } else if (eo::holds<ptr<raftpb::ConfChangeV2>>(_eo_type_switch)) {
    auto x = eo::type_assert<ptr<raftpb::ConfChangeV2>>(_eo_type_switch);
    if (x == nullptr) {
      return "nil"s;
    }
    auto t = "-"s;
    if (x->Transition != nullptr) {
      t = raftpb::ConfChangeTransition::String(*x->Transition);
    }
    auto changes = "-"s;
    if (x->Changes != nullptr) {
      auto parts = slice<std::string>::of({});
      for (auto [_eo_range_key, c] : eo::range(x->Changes)) {
        parts = eo::append(parts, {dump(c)});
      }
      changes = "["s + strings::Join(parts, " "s) + "]"s;
    }
    return fmt::Sprintf("ConfChangeV2{%s %s %s}"s, t, changes, bytesText(x->Context));
  } else {
    auto x = _eo_type_switch;
    return "?"s;
  }
}

auto marshalText(proto::Message m) -> std::string {
  auto [b, err] = proto::Marshal(m);
  if (b == nullptr) {
    return fmt::Sprintf("nil %s"s, errText(err));
  }
  return fmt::Sprintf("[%x] cap=%d %s"s, b, eo::cap(b), errText(err));
}

// fnv is FNV-1a over the text of a record.
auto fnv(uint64_t h, std::string s) -> uint64_t {
  for (auto i = int64_t{0}; i < eo::len(s); i++) {
    h ^= uint64_t(eo::at(s, i));
    h *= 1099511628211;
  }
  return h;
}

void testLeaveJoint() {
  emit("== TestLeaveJoint"s);
  auto tests = slice<leaveJointCase>::of({
    {"empty conf change (all zero values)"s,
      New<raftpb::ConfChangeV2>(raftpb::ConfChangeV2{.Transition = nullptr, .Changes = nullptr, .Context = nullptr}),
      true},
    {"empty conf change with auto transition explicitly set"s,
      New<raftpb::ConfChangeV2>(raftpb::ConfChangeV2{
        .Transition = raftpb::ConfChangeTransition::Enum(raftpb::ConfChangeTransition_ConfChangeTransitionAuto),
        .Changes = nullptr,
        .Context = nullptr}),
      true},
    {"empty changes with context (context should be ignored)"s,
      New<raftpb::ConfChangeV2>(raftpb::ConfChangeV2{
        .Transition = raftpb::ConfChangeTransition::Enum(raftpb::ConfChangeTransition_ConfChangeTransitionAuto),
        .Changes = nullptr,
        .Context = eo::bytes_from_string("some context"s)}),
      true},
    {"empty changes slice with auto transition"s,
      New<raftpb::ConfChangeV2>(raftpb::ConfChangeV2{
        .Transition = raftpb::ConfChangeTransition::Enum(raftpb::ConfChangeTransition_ConfChangeTransitionAuto),
        .Changes = slice<ptr<raftpb::ConfChangeSingle>>::of({}),
        .Context = nullptr}),
      true},
    {"non-empty changes"s,
      New<raftpb::ConfChangeV2>(raftpb::ConfChangeV2{
        .Transition = raftpb::ConfChangeTransition::Enum(raftpb::ConfChangeTransition_ConfChangeTransitionAuto),
        .Changes = slice<ptr<raftpb::ConfChangeSingle>>::of({New<raftpb::ConfChangeSingle>(
          raftpb::ConfChangeSingle{.Type = raftpb::ConfChangeType::Enum(raftpb::ConfChangeAddNode),
            .NodeId = New<uint64_t>()})}),
        .Context = nullptr}),
      false},
    {"joint implicit transition with empty changes"s,
      New<raftpb::ConfChangeV2>(raftpb::ConfChangeV2{.Transition = raftpb::ConfChangeTransition::Enum(
                                                       raftpb::ConfChangeTransition_ConfChangeTransitionJointImplicit),
        .Changes = nullptr,
        .Context = nullptr}),
      false},
    {"joint explicit transition with empty changes"s,
      New<raftpb::ConfChangeV2>(raftpb::ConfChangeV2{.Transition = raftpb::ConfChangeTransition::Enum(
                                                       raftpb::ConfChangeTransition_ConfChangeTransitionJointExplicit),
        .Changes = nullptr,
        .Context = nullptr}),
      false},
    {"auto transition with multiple changes"s,
      New<raftpb::ConfChangeV2>(raftpb::ConfChangeV2{
        .Transition = raftpb::ConfChangeTransition::Enum(raftpb::ConfChangeTransition_ConfChangeTransitionAuto),
        .Changes = slice<ptr<raftpb::ConfChangeSingle>>::of({
          New<raftpb::ConfChangeSingle>(
            raftpb::ConfChangeSingle{.Type = raftpb::ConfChangeType::Enum(raftpb::ConfChangeAddNode),
              .NodeId = New<uint64_t>()}),
          New<raftpb::ConfChangeSingle>(
            raftpb::ConfChangeSingle{.Type = raftpb::ConfChangeType::Enum(raftpb::ConfChangeRemoveNode),
              .NodeId = New<uint64_t>()}),
        }),
        .Context = nullptr}),
      false},
  });
  for (auto [_eo_range_key, tt] : eo::range(tests)) {
    auto got = raftpb::ConfChangeV2::LeaveJoint(tt.cc);
    auto [autoLeave, ok] = raftpb::ConfChangeV2::EnterJoint(tt.cc);
    emit(
      fmt::Sprintf("%s: LeaveJoint() = %v, want %v; EnterJoint() = %v, %v"s, tt.name, got, tt.expected, autoLeave, ok));
  }
}

void testConfStateEquivalent() {
  emit("== TestConfState_Equivalent"s);
  auto testCases = slice<equivalentCase>::of({
    // Reordered voters and learners.
    {New<raftpb::ConfState>(raftpb::ConfState{
       .Voters = slice<uint64_t>::of({1, 2, 3}),
       .Learners = slice<uint64_t>::of({5, 4, 6}),
       .VotersOutgoing = slice<uint64_t>::of({9, 8, 7}),
       .LearnersNext = slice<uint64_t>::of({10, 20, 15}),
     }),
      New<raftpb::ConfState>(raftpb::ConfState{
        .Voters = slice<uint64_t>::of({1, 2, 3}),
        .Learners = slice<uint64_t>::of({4, 5, 6}),
        .VotersOutgoing = slice<uint64_t>::of({7, 9, 8}),
        .LearnersNext = slice<uint64_t>::of({20, 10, 15}),
      }),
      true},
    // Not sensitive to nil vs empty slice.
    {New<raftpb::ConfState>(raftpb::ConfState{.Voters = slice<uint64_t>::of({})}),
      New<raftpb::ConfState>(raftpb::ConfState{.Voters = slice<uint64_t>(nullptr)}),
      true},
    // Non-equivalent voters.
    {New<raftpb::ConfState>(raftpb::ConfState{.Voters = slice<uint64_t>::of({1, 2, 3, 4})}),
      New<raftpb::ConfState>(raftpb::ConfState{.Voters = slice<uint64_t>::of({2, 1, 3})}),
      false},
    {New<raftpb::ConfState>(raftpb::ConfState{.Voters = slice<uint64_t>::of({1, 4, 3})}),
      New<raftpb::ConfState>(raftpb::ConfState{.Voters = slice<uint64_t>::of({2, 1, 3})}),
      false},
    // Non-equivalent learners.
    {New<raftpb::ConfState>(raftpb::ConfState{.Voters = slice<uint64_t>::of({1, 2, 3, 4})}),
      New<raftpb::ConfState>(raftpb::ConfState{.Voters = slice<uint64_t>::of({2, 1, 3})}),
      false},
    // Sensitive to AutoLeave flag.
    {New<raftpb::ConfState>(raftpb::ConfState{.AutoLeave = New<bool>(true)}),
      New<raftpb::ConfState>(raftpb::ConfState{}),
      false},
  });
  for (auto [i, tc] : eo::range(testCases)) {
    auto cs = raftpb::EnsureConfState(tc.cs);
    auto cs2 = raftpb::EnsureConfState(tc.cs2);
    auto err = raftpb::ConfState::Equivalent(cs, cs2);
    emit(fmt::Sprintf("%d: ok=%v want %v; inputs %s %s"s, i, err == nullptr, tc.ok, dump(cs), dump(cs2)));
  }
  emit(fmt::Sprintf("nil: %s"s,
    errText(
      raftpb::ConfState::Equivalent(ptr<raftpb::ConfState>(nullptr), New<raftpb::ConfState>(raftpb::ConfState{})))));
}

void testEdges() {
  emit("== edges"s);
  ptr<raftpb::Entry> nilEntry;
  emit(fmt::Sprintf("Size(nil)=%d Size(typed nil)=%d Size(empty)=%d"s,
    proto::Size(nullptr),
    proto::Size(nilEntry),
    proto::Size(New<raftpb::Entry>(raftpb::Entry{}))));
  emit(fmt::Sprintf("Marshal(nil): %s"s, marshalText(nullptr)));
  emit(fmt::Sprintf("Marshal(typed nil): %s"s, marshalText(nilEntry)));
  emit(fmt::Sprintf("Marshal(empty): %s"s, marshalText(New<raftpb::Entry>(raftpb::Entry{}))));
  emit(fmt::Sprintf("Clone(nil)==nil: %v"s, proto::Clone(nullptr) == nullptr));
  auto c = proto::Clone(nilEntry);
  auto [ce, isEntry] = eo::type_assert_ok<ptr<raftpb::Entry>>(c);
  emit(fmt::Sprintf("Clone(typed nil): %v %v"s, isEntry, ce == nullptr));
  emit(fmt::Sprintf("Equal(nil, nil)=%v Equal(nil, typed nil)=%v"s,
    proto::Equal(nullptr, nullptr),
    proto::Equal(nullptr, nilEntry)));
  emit(fmt::Sprintf("Equal(typed nil, typed nil)=%v Equal(typed nil, empty)=%v"s,
    proto::Equal(nilEntry, ptr<raftpb::Entry>(nullptr)),
    proto::Equal(nilEntry, New<raftpb::Entry>(raftpb::Entry{}))));
  emit(fmt::Sprintf("Equal(nil Entry, nil HardState)=%v Equal(Entry, HardState)=%v"s,
    proto::Equal(nilEntry, ptr<raftpb::HardState>(nullptr)),
    proto::Equal(New<raftpb::Entry>(raftpb::Entry{}), New<raftpb::HardState>(raftpb::HardState{}))));

  // Presence: nil and empty bytes, nil and empty messages, and nil and empty repeated fields.
  auto e1 = New<raftpb::Entry>(raftpb::Entry{.Data = slice<uint8_t>::of({})});
  emit(fmt::Sprintf("empty Data: %s size=%d equal(empty)=%v"s,
    marshalText(e1),
    proto::Size(e1),
    proto::Equal(e1, New<raftpb::Entry>(raftpb::Entry{}))));
  auto s1 =
    New<raftpb::Snapshot>(raftpb::Snapshot{.Metadata = New<raftpb::SnapshotMetadata>(raftpb::SnapshotMetadata{})});
  emit(fmt::Sprintf("empty Metadata: %s equal(empty)=%v"s,
    marshalText(s1),
    proto::Equal(s1, New<raftpb::Snapshot>(raftpb::Snapshot{}))));
  auto cs1 = New<raftpb::ConfState>(raftpb::ConfState{.Voters = slice<uint64_t>::of({})});
  emit(fmt::Sprintf("empty Voters: %s equal(empty)=%v"s,
    marshalText(cs1),
    proto::Equal(cs1, New<raftpb::ConfState>(raftpb::ConfState{}))));
  auto cl = eo::type_assert<ptr<raftpb::ConfState>>(proto::Clone(cs1));
  emit(fmt::Sprintf("Clone empty Voters: %s"s, dump(cl)));
  auto m1 = New<raftpb::Message>(
    raftpb::Message{.Entries = slice<ptr<raftpb::Entry>>::of({nullptr, New<raftpb::Entry>(raftpb::Entry{})})});
  emit(fmt::Sprintf("nil entry: %s size=%d equal=%v"s,
    marshalText(m1),
    proto::Size(m1),
    proto::Equal(m1,
      New<raftpb::Message>(
        raftpb::Message{.Entries = slice<ptr<raftpb::Entry>>::of(
                          {New<raftpb::Entry>(raftpb::Entry{}), New<raftpb::Entry>(raftpb::Entry{})})}))));
  emit(fmt::Sprintf("Clone nil entry: %s"s, dump(proto::Clone(m1))));
  auto neg = raftpb::MessageType(-1);
  auto m2 = New<raftpb::Message>(raftpb::Message{.Type = neg});
  emit(
    fmt::Sprintf("negative enum: %s size=%d %s"s, marshalText(m2), proto::Size(m2), raftpb::MessageType::String(neg)));
  emit(fmt::Sprintf("enum names: %s %s %s %s"s,
    raftpb::MsgForgetLeader,
    raftpb::MessageType(24),
    raftpb::EntryConfChangeV2,
    raftpb::ConfChangeTransitionJointExplicit));
  emit(fmt::Sprintf("getters on nil: %d %v %v %s %v"s,
    raftpb::Message::GetTerm(nullptr),
    raftpb::Message::GetReject(nullptr),
    raftpb::Message::GetSnapshot(nullptr) == nullptr,
    raftpb::Message::GetType(nullptr),
    raftpb::ConfChangeV2::GetTransition(nullptr)));

  // Unmarshal copies bytes fields, and resets the message first.
  auto in = slice<uint8_t>::of({0x22, 0x01, 0x41});
  auto e2 = New<raftpb::Entry>(raftpb::Entry{.Term = uint64_t{5}});
  auto err4 = proto::Unmarshal(in, e2);
  eo::at(in, 2) = 0x42;
  emit(fmt::Sprintf("copy and reset: %s %s"s, errText(err4), dump(e2)));

  auto cloneSource = New<raftpb::Entry>();
  auto cloneErr = proto::Unmarshal(slice<uint8_t>::of({0x10, 0, 0x22, 1, 0x41, 0xa0, 0x01, 0x01}), cloneSource);
  cloneSource->Term = *cloneSource->Term;  // Exercise cloning an inline, explicitly present zero.
  auto cloned = proto::CloneOf(cloneSource);
  *cloneSource->Term = 7;
  eo::at(cloneSource->Data, 0) = 0x42;
  eo::at(cloneSource->unknownFields, 2) = 2;
  emit(fmt::Sprintf("CloneOf: %s %s nil=%v"s, errText(cloneErr), marshalText(cloned), proto::CloneOf(nilEntry) == nullptr));

  // Unknown fields compare by field number, in order within each number.
  auto u1 = New<raftpb::Entry>(raftpb::Entry{});
  auto u2 = New<raftpb::Entry>(raftpb::Entry{});
  auto u3 = New<raftpb::Entry>(raftpb::Entry{});
  auto err5 = proto::Unmarshal(slice<uint8_t>::of({0xa0, 0x01, 0x01, 0xa8, 0x01, 0x02, 0xa0, 0x01, 0x03}), u1);
  auto err6 = proto::Unmarshal(slice<uint8_t>::of({0xa8, 0x01, 0x02, 0xa0, 0x01, 0x01, 0xa0, 0x01, 0x03}), u2);
  auto err7 = proto::Unmarshal(slice<uint8_t>::of({0xa0, 0x01, 0x03, 0xa8, 0x01, 0x02, 0xa0, 0x01, 0x01}), u3);
  emit(fmt::Sprintf("unknown order: %s %s %s %v %v"s,
    errText(err5),
    errText(err6),
    errText(err7),
    proto::Equal(u1, u2),
    proto::Equal(u1, u3)));

  // The largest field number, and one past it.
  for (auto [_eo_range_key, num] : eo::range(slice<uint64_t>::of({(uint64_t{1} << 29) - 1, uint64_t{1} << 29}))) {
    auto m = New<raftpb::Entry>(raftpb::Entry{});
    auto err = proto::Unmarshal(appendVarint(appendTag(nullptr, num, 0), 1), m);
    auto _eo_call_0 = errText(err);
    auto _eo_call_1 = proto::Size(m);
    emit(fmt::Sprintf("field %d: %s size=%d"s, num, _eo_call_0, _eo_call_1));
  }

  // The recursion limit: responses nested to depth n.
  for (auto [_eo_range_key, n] : eo::range(slice<int64_t>::of({9999, 10000, 10001}))) {
    slice<uint8_t> b;
    for (auto i = int64_t{0}; i < n - 1; i++) {
      b = eo::append_slice(appendVarint(slice<uint8_t>::of({14 << 3 | 2}), uint64_t(eo::len(b))), b);
    }
    auto m = New<raftpb::Message>(raftpb::Message{});
    emit(fmt::Sprintf("depth %d: %s"s, n, errText(proto::Unmarshal(b, m))));
  }

  // Unknown groups nested to depth n.
  for (auto [_eo_range_key, n] : eo::range(slice<int64_t>::of({10001, 10002}))) {
    slice<uint8_t> b;
    for (auto i = int64_t{0}; i < n; i++) {
      b = eo::append(b, {uint8_t(15 << 3 | 3)});
    }
    for (auto i = int64_t{0}; i < n; i++) {
      b = eo::append(b, {uint8_t(15 << 3 | 4)});
    }
    auto m = New<raftpb::Entry>(raftpb::Entry{});
    auto _eo_call_0 = errText(proto::Unmarshal(b, m));
    auto _eo_call_1 = proto::Size(m);
    emit(fmt::Sprintf("groups %d: %s size=%d"s, n, _eo_call_0, _eo_call_1));
  }

  // MarshalConfChange, ConfChangesFromString, and ConfChangesToString.
  auto [typ, data, err] = raftpb::MarshalConfChange(nullptr);
  emit(fmt::Sprintf("MarshalConfChange(nil): %s %v %s"s, typ, data == nullptr, errText(err)));
  auto cc =
    New<raftpb::ConfChange>(raftpb::ConfChange{.Type = raftpb::ConfChangeType::Enum(raftpb::ConfChangeRemoveNode),
      .NodeId = New<uint64_t>(uint64_t(7)),
      .Context = eo::bytes_from_string("ctx"s),
      .Id = New<uint64_t>(uint64_t(3))});
  std::tie(typ, data, err) = raftpb::MarshalConfChange(cc);
  emit(fmt::Sprintf("MarshalConfChange(v1): %s [%x] %s"s, typ, data, errText(err)));
  std::tie(typ, data, err) = raftpb::MarshalConfChange(raftpb::ConfChange::AsV2(cc));
  emit(
    fmt::Sprintf("MarshalConfChange(v2): %s [%x] %s %s"s, typ, data, errText(err), dump(raftpb::ConfChange::AsV2(cc))));
  for (auto [_eo_range_key, s] : eo::range(slice<std::string>::of(
         {""s, " v1 l2  "s, "v1 l2 r3 u4"s, "x1"s, "v"s, "vx"s, "v18446744073709551616"s, "v1  l2"s}))) {
    auto [ccs, err] = raftpb::ConfChangesFromString(s);
    auto parts = slice<std::string>::of({});
    for (auto [_eo_range_key, c] : eo::range(ccs)) {
      parts = eo::append(parts, {dump(c)});
    }
    emit(fmt::Sprintf("FromString(%q): %v [%s] %s -> %q"s,
      s,
      ccs == nullptr,
      strings::Join(parts, " "s),
      errText(err),
      raftpb::ConfChangesToString(ccs)));
  }
  auto bad = New<raftpb::ConfChangeType>(raftpb::ConfChangeType(9));
  emit(fmt::Sprintf("ToString(unknown): %q"s,
    raftpb::ConfChangesToString(slice<ptr<raftpb::ConfChangeSingle>>::of(
      {New<raftpb::ConfChangeSingle>(raftpb::ConfChangeSingle{.Type = bad}), nullptr}))));
  auto es = raftpb::EnsureSnapshot(nullptr);
  emit(fmt::Sprintf("EnsureSnapshot(nil): %s"s, dump(es)));

  // String: the text format, through fmt, which calls the String method of a message.
  emit(fmt::Sprintf("String(typed nil): %s String(empty): %q"s,
    text(nilEntry),
    text(New<raftpb::Entry>(raftpb::Entry{}))));
  auto esc = New<raftpb::Entry>(raftpb::Entry{.Term = New<uint64_t>(uint64_t(1)),
    .Type = raftpb::EntryType::Enum(raftpb::EntryConfChange),
    .Data = eo::bytes_from_string(
      "\x00\x01\x0f\x10\x1f \"'\\\n\r\t\x7f\x80\xc2\x80\xc2\x9f\xc2\xa0\u00e9\u2028\U0001f600\xff\xe2\x82"s)});
  emit(fmt::Sprintf("String(escapes): %s"s, text(esc)));
  auto bad2 = raftpb::EntryType(7);
  auto m4 = New<raftpb::Message>(raftpb::Message{.Type = raftpb::MessageType::Enum(raftpb::MsgApp),
    .To = New<uint64_t>(uint64_t(2)),
    .Entries = slice<ptr<raftpb::Entry>>::of(
      {nullptr, New<raftpb::Entry>(raftpb::Entry{.Type = New<raftpb::EntryType>(bad2)}), esc}),
    .Snapshot = New<raftpb::Snapshot>(
      raftpb::Snapshot{.Metadata = New<raftpb::SnapshotMetadata>(raftpb::SnapshotMetadata{
                         .ConfState = New<raftpb::ConfState>(
                           raftpb::ConfState{.Voters = slice<uint64_t>::of({1, 2}), .AutoLeave = New<bool>(true)})})}),
    .Reject = New<bool>(false),
    .Context = slice<uint8_t>::of({}),
    .Responses =
      slice<ptr<raftpb::Message>>::of({New<raftpb::Message>(raftpb::Message{.From = New<uint64_t>(uint64_t(3))}),
        New<raftpb::Message>(raftpb::Message{})})});
  emit(fmt::Sprintf("String(nested): %s"s, text(m4)));
  emit(fmt::Sprintf("String(slice): %s"s, text(m4->Entries)));
  emit(fmt::Sprintf("String(v1): %s String(v2): %s"s, text(cc), text(raftpb::ConfChange::AsV2(cc))));
  emit(fmt::Sprintf("String(unknown): %s"s, text(u1)));
  auto g = New<raftpb::Entry>(raftpb::Entry{});
  auto errG = proto::Unmarshal(slice<uint8_t>::of({0x7b,
                                 0x08,
                                 0x01,
                                 0x8b,
                                 0x01,
                                 0x8c,
                                 0x01,
                                 0x7c,
                                 0x85,
                                 0x01,
                                 1,
                                 2,
                                 3,
                                 0xf4,
                                 0x89,
                                 0x01,
                                 1,
                                 2,
                                 3,
                                 4,
                                 5,
                                 6,
                                 7,
                                 0xf8,
                                 0x92,
                                 0x01,
                                 0x02,
                                 'h',
                                 'i'}),
    g);
  emit(fmt::Sprintf("String(unknown groups): %s %s"s, errText(errG), text(g)));
}

void testRandom(uint64_t seed, int64_t n, int64_t full) {
  emit(fmt::Sprintf("== random seed=%d n=%d"s, seed, n));
  auto r = New<rng>(rng{.state = seed});
  uint64_t h = 14695981039346656037ull;
  for (auto i = int64_t{0}; i < n; i++) {
    auto name = eo::at(typeNames, rng::intn(r, eo::len(typeNames)));
    auto b = gen(r, name, 0);
    auto m = newMessage(name);
    auto err = proto::Unmarshal(b, m);
    auto rec = New<strings::Builder>();
    fmt::Fprintf(rec, "%d %s [%x]\n  unmarshal: %s\n  dump: %s\n"s, i, name, b, errText(err), dump(m));
    fmt::Fprintf(rec, "  text: %s\n"s, text(m));
    auto _eo_call_0 = proto::Size(m);
    auto _eo_call_1 = marshalText(m);
    fmt::Fprintf(rec, "  size=%d marshal: %s\n"s, _eo_call_0, _eo_call_1);
    auto c = proto::Clone(m);
    fmt::Fprintf(rec, "  clone: %s equal=%v\n"s, dump(c), proto::Equal(m, c));

    // A second message of the same type, and the first one re-read from its encoding.
    auto m2 = newMessage(name);
    auto err2 = proto::Unmarshal(gen(r, name, 0), m2);
    fmt::Fprintf(rec, "  other: %s equal=%v\n"s, errText(err2), proto::Equal(m, m2));
    auto enc = std::get<0>(proto::Marshal(m));
    auto m3 = newMessage(name);
    auto err3 = proto::Unmarshal(enc, m3);
    fmt::Fprintf(rec, "  reread: %s equal=%v marshal: %s\n"s, errText(err3), proto::Equal(m, m3), marshalText(m3));
    if (i < full) {
      out.WriteString(rec->String());
    }
    h = fnv(h, rec->String());
  }
  emit(fmt::Sprintf("hash %016x"s, h));
}

func<> eo_main() {
  testLeaveJoint();
  testConfStateEquivalent();
  testEdges();
  flush();
  testRandom(1, 4000, 300);
  flush();
  testRandom(2, 4000, 0);
  testRandom(3, 4000, 0);
  flush();
  os::Exit(0);
  co_return;
}

} // namespace github_com_conr2d_raft_tests_raftpb

func<> eo_init() {
  co_await go_etcd_io_raft_v3_raftpb::eo_init();
  co_await github_com_conr2d_raft_tests_raftpb::eo_init();
}

func<> eo_main() {
  co_await github_com_conr2d_raft_tests_raftpb::eo_main();
}
