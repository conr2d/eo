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
package main

import (
	"fmt"
	"os"
	"strings"

	"go.etcd.io/raft/v3/raftpb"
	"google.golang.org/protobuf/proto"
)

var out strings.Builder

func emit(s string) {
	out.WriteString(s)
	out.WriteByte('\n')
}

func flush() {
	fmt.Print(out.String())
	out.Reset()
}

func errText(err error) string {
	if err == nil {
		return "<nil>"
	}
	return strings.ReplaceAll(err.Error(), " ", " ")
}

// doubled tells whether this binary's text format writes a second space between fields, which Go
// does when a hash of the binary is odd (detrand in google.golang.org/protobuf), seen from a message
// of two fields.
var doubled = fmt.Sprint(&raftpb.HardState{Term: new(uint64(1)), Vote: new(uint64(2))}) == "term:1  vote:2"

// text formats v with fmt, which calls the String method of a message, without the second space
// between fields: outside quoted strings, a space only separates fields.
func text(v any) string {
	s := fmt.Sprint(v)
	if !doubled {
		return s
	}
	var b strings.Builder
	quoted := false
	for i := 0; i < len(s); i++ {
		c := s[i]
		switch {
		case quoted && c == '\\':
			b.WriteByte(c)
			i++
			c = s[i]
		case c == '"':
			quoted = !quoted
		case !quoted && c == ' ' && i+1 < len(s) && s[i+1] == ' ':
			continue
		}
		b.WriteByte(c)
	}
	return b.String()
}

// rng is a linear congruential generator, so that Go and C++ see the same inputs.
type rng struct {
	state uint64
}

func (r *rng) next() uint64 {
	r.state = r.state*6364136223846793005 + 1442695040888963407
	return r.state >> 11
}

func (r *rng) intn(n int) int {
	return int(r.next() % uint64(n))
}

func (r *rng) varint() uint64 {
	switch r.intn(6) {
	case 0:
		return uint64(r.intn(3))
	case 1:
		return uint64(r.intn(128))
	case 2:
		return uint64(r.intn(1 << 14))
	case 3:
		return r.next() >> uint(r.intn(53))
	case 4:
		return ^uint64(0) - uint64(r.intn(3))
	default:
		return uint64(1) << uint(r.intn(64))
	}
}

func appendVarint(b []byte, v uint64) []byte {
	for v >= 0x80 {
		b = append(b, byte(v)|0x80)
		v >>= 7
	}
	return append(b, byte(v))
}

func appendTag(b []byte, num uint64, typ uint64) []byte {
	return appendVarint(b, num<<3|typ)
}

// A field of a message schema: its number, and its kind: 'v' an optional varint, 'b' optional
// bytes, 'r' a repeated varint, 'm' an optional message, and 'M' a repeated message, of type sub.
type field struct {
	num  uint64
	kind byte
	sub  string
}

var schema = map[string][]field{
	"Entry":            {{1, 'v', ""}, {2, 'v', ""}, {3, 'v', ""}, {4, 'b', ""}},
	"SnapshotMetadata": {{1, 'm', "ConfState"}, {2, 'v', ""}, {3, 'v', ""}},
	"Snapshot":         {{1, 'b', ""}, {2, 'm', "SnapshotMetadata"}},
	"Message": {{1, 'v', ""}, {2, 'v', ""}, {3, 'v', ""}, {4, 'v', ""}, {5, 'v', ""}, {6, 'v', ""},
		{7, 'M', "Entry"}, {8, 'v', ""}, {9, 'm', "Snapshot"}, {10, 'v', ""}, {11, 'v', ""},
		{12, 'b', ""}, {13, 'v', ""}, {14, 'M', "Message"}},
	"HardState":        {{1, 'v', ""}, {2, 'v', ""}, {3, 'v', ""}},
	"ConfState":        {{1, 'r', ""}, {2, 'r', ""}, {3, 'r', ""}, {4, 'r', ""}, {5, 'v', ""}},
	"ConfChange":       {{1, 'v', ""}, {2, 'v', ""}, {3, 'v', ""}, {4, 'b', ""}},
	"ConfChangeSingle": {{1, 'v', ""}, {2, 'v', ""}},
	"ConfChangeV2":     {{1, 'v', ""}, {2, 'M', "ConfChangeSingle"}, {3, 'b', ""}},
}

var typeNames = []string{"Entry", "SnapshotMetadata", "Snapshot", "Message", "HardState", "ConfState",
	"ConfChange", "ConfChangeSingle", "ConfChangeV2"}

func randBytes(r *rng) []byte {
	n := r.intn(6)
	b := make([]byte, n)
	for i := range b {
		b[i] = byte(r.next())
	}
	return b
}

// genValue appends a value of wire type typ, or a group of field num.
func genValue(r *rng, b []byte, num uint64, typ uint64, depth int) []byte {
	switch typ {
	case 0:
		v := r.varint()
		if r.intn(20) == 0 {
			// An overlong varint: the value with an extra zero group.
			for v >= 0x80 {
				b = append(b, byte(v)|0x80)
				v >>= 7
			}
			return append(b, byte(v)|0x80, 0)
		}
		return appendVarint(b, v)
	case 1:
		for i := 0; i < 8; i++ {
			b = append(b, byte(r.next()))
		}
		return b
	case 5:
		for i := 0; i < 4; i++ {
			b = append(b, byte(r.next()))
		}
		return b
	case 2:
		v := randBytes(r)
		b = appendVarint(b, uint64(len(v)))
		return append(b, v...)
	default:
		// A group: fields, then the end marker, which rarely mismatches.
		for i := r.intn(3); i > 0 && depth < 4; i-- {
			inner := uint64(r.intn(5) + 1)
			itype := []uint64{0, 1, 2, 5, 3}[r.intn(5)]
			b = appendTag(b, inner, itype)
			b = genValue(r, b, inner, itype, depth+1)
		}
		end := num
		if r.intn(30) == 0 {
			end++
		}
		return appendTag(b, end, 4)
	}
}

// gen returns the wire bytes of a random message of type name.
func gen(r *rng, name string, depth int) []byte {
	var b []byte
	fields := schema[name]
	for i := r.intn(7); i > 0; i-- {
		if r.intn(6) == 0 {
			// An unknown field.
			num := uint64(15 + r.intn(10))
			if r.intn(10) == 0 {
				num = uint64(1<<29 - 1)
			}
			typ := []uint64{0, 1, 2, 5, 3}[r.intn(5)]
			b = appendTag(b, num, typ)
			b = genValue(r, b, num, typ, depth)
			continue
		}
		f := fields[r.intn(len(fields))]
		if r.intn(12) == 0 {
			// The field with a wire type that may be wrong.
			typ := []uint64{0, 1, 2, 5, 3}[r.intn(5)]
			b = appendTag(b, f.num, typ)
			b = genValue(r, b, f.num, typ, depth)
			continue
		}
		switch f.kind {
		case 'v':
			b = appendTag(b, f.num, 0)
			b = genValue(r, b, f.num, 0, depth)
		case 'b':
			b = appendTag(b, f.num, 2)
			b = genValue(r, b, f.num, 2, depth)
		case 'r':
			if r.intn(3) == 0 {
				// Packed.
				var p []byte
				for j := r.intn(4); j > 0; j-- {
					p = appendVarint(p, r.varint())
				}
				b = appendTag(b, f.num, 2)
				b = appendVarint(b, uint64(len(p)))
				b = append(b, p...)
			} else {
				b = appendTag(b, f.num, 0)
				b = genValue(r, b, f.num, 0, depth)
			}
		default:
			var sub []byte
			if depth < 3 {
				sub = gen(r, f.sub, depth+1)
			}
			b = appendTag(b, f.num, 2)
			b = appendVarint(b, uint64(len(sub)))
			b = append(b, sub...)
		}
	}
	if depth == 0 && r.intn(15) == 0 && len(b) > 0 {
		switch r.intn(3) {
		case 0:
			b = b[:len(b)-1]
		case 1:
			b = append(b, 0xff)
		default:
			b[r.intn(len(b))] ^= byte(1 << uint(r.intn(8)))
		}
	}
	return b
}

func newMessage(name string) proto.Message {
	switch name {
	case "Entry":
		return &raftpb.Entry{}
	case "SnapshotMetadata":
		return &raftpb.SnapshotMetadata{}
	case "Snapshot":
		return &raftpb.Snapshot{}
	case "Message":
		return &raftpb.Message{}
	case "HardState":
		return &raftpb.HardState{}
	case "ConfState":
		return &raftpb.ConfState{}
	case "ConfChange":
		return &raftpb.ConfChange{}
	case "ConfChangeSingle":
		return &raftpb.ConfChangeSingle{}
	default:
		return &raftpb.ConfChangeV2{}
	}
}

func u64(p *uint64) string {
	if p == nil {
		return "-"
	}
	return fmt.Sprint(*p)
}

func boolean(p *bool) string {
	if p == nil {
		return "-"
	}
	return fmt.Sprint(*p)
}

func bytesText(b []byte) string {
	if b == nil {
		return "-"
	}
	return fmt.Sprintf("[%x]", b)
}

func u64s(s []uint64) string {
	if s == nil {
		return "-"
	}
	return fmt.Sprint(s)
}

// dump prints every field of m, with "-" for nil.
func dump(m proto.Message) string {
	switch x := m.(type) {
	case *raftpb.Entry:
		if x == nil {
			return "nil"
		}
		t := "-"
		if x.Type != nil {
			t = x.Type.String()
		}
		return fmt.Sprintf("Entry{%s %s %s %s}", u64(x.Term), u64(x.Index), t, bytesText(x.Data))
	case *raftpb.SnapshotMetadata:
		if x == nil {
			return "nil"
		}
		return fmt.Sprintf("SnapshotMetadata{%s %s %s}", dump(x.ConfState), u64(x.Index), u64(x.Term))
	case *raftpb.Snapshot:
		if x == nil {
			return "nil"
		}
		return fmt.Sprintf("Snapshot{%s %s}", bytesText(x.Data), dump(x.Metadata))
	case *raftpb.Message:
		if x == nil {
			return "nil"
		}
		t := "-"
		if x.Type != nil {
			t = x.Type.String()
		}
		entries := "-"
		if x.Entries != nil {
			parts := []string{}
			for _, e := range x.Entries {
				parts = append(parts, dump(e))
			}
			entries = "[" + strings.Join(parts, " ") + "]"
		}
		responses := "-"
		if x.Responses != nil {
			parts := []string{}
			for _, e := range x.Responses {
				parts = append(parts, dump(e))
			}
			responses = "[" + strings.Join(parts, " ") + "]"
		}
		return fmt.Sprintf("Message{%s %s %s %s %s %s %s %s %s %s %s %s %s %s}", t, u64(x.To), u64(x.From),
			u64(x.Term), u64(x.LogTerm), u64(x.Index), entries, u64(x.Commit), u64(x.Vote), dump(x.Snapshot),
			boolean(x.Reject), u64(x.RejectHint), bytesText(x.Context), responses)
	case *raftpb.HardState:
		if x == nil {
			return "nil"
		}
		return fmt.Sprintf("HardState{%s %s %s}", u64(x.Term), u64(x.Vote), u64(x.Commit))
	case *raftpb.ConfState:
		if x == nil {
			return "nil"
		}
		return fmt.Sprintf("ConfState{%s %s %s %s %s}", u64s(x.Voters), u64s(x.Learners), u64s(x.VotersOutgoing),
			u64s(x.LearnersNext), boolean(x.AutoLeave))
	case *raftpb.ConfChange:
		if x == nil {
			return "nil"
		}
		t := "-"
		if x.Type != nil {
			t = x.Type.String()
		}
		return fmt.Sprintf("ConfChange{%s %s %s %s}", t, u64(x.NodeId), bytesText(x.Context), u64(x.Id))
	case *raftpb.ConfChangeSingle:
		if x == nil {
			return "nil"
		}
		t := "-"
		if x.Type != nil {
			t = x.Type.String()
		}
		return fmt.Sprintf("ConfChangeSingle{%s %s}", t, u64(x.NodeId))
	case *raftpb.ConfChangeV2:
		if x == nil {
			return "nil"
		}
		t := "-"
		if x.Transition != nil {
			t = x.Transition.String()
		}
		changes := "-"
		if x.Changes != nil {
			parts := []string{}
			for _, c := range x.Changes {
				parts = append(parts, dump(c))
			}
			changes = "[" + strings.Join(parts, " ") + "]"
		}
		return fmt.Sprintf("ConfChangeV2{%s %s %s}", t, changes, bytesText(x.Context))
	default:
		return "?"
	}
}

func marshalText(m proto.Message) string {
	b, err := proto.Marshal(m)
	if b == nil {
		return fmt.Sprintf("nil %s", errText(err))
	}
	return fmt.Sprintf("[%x] cap=%d %s", b, cap(b), errText(err))
}

// fnv is FNV-1a over the text of a record.
func fnv(h uint64, s string) uint64 {
	for i := 0; i < len(s); i++ {
		h ^= uint64(s[i])
		h *= 1099511628211
	}
	return h
}

type leaveJointCase struct {
	name     string
	cc       *raftpb.ConfChangeV2
	expected bool
}

type equivalentCase struct {
	cs, cs2 *raftpb.ConfState
	ok      bool
}

func testLeaveJoint() {
	emit("== TestLeaveJoint")
	tests := []leaveJointCase{
		{"empty conf change (all zero values)", &raftpb.ConfChangeV2{Transition: nil, Changes: nil, Context: nil}, true},
		{"empty conf change with auto transition explicitly set", &raftpb.ConfChangeV2{
			Transition: raftpb.ConfChangeTransition_ConfChangeTransitionAuto.Enum(), Changes: nil, Context: nil}, true},
		{"empty changes with context (context should be ignored)", &raftpb.ConfChangeV2{
			Transition: raftpb.ConfChangeTransition_ConfChangeTransitionAuto.Enum(), Changes: nil,
			Context: []byte("some context")}, true},
		{"empty changes slice with auto transition", &raftpb.ConfChangeV2{
			Transition: raftpb.ConfChangeTransition_ConfChangeTransitionAuto.Enum(),
			Changes:    []*raftpb.ConfChangeSingle{}, Context: nil}, true},
		{"non-empty changes", &raftpb.ConfChangeV2{
			Transition: raftpb.ConfChangeTransition_ConfChangeTransitionAuto.Enum(),
			Changes:    []*raftpb.ConfChangeSingle{{Type: raftpb.ConfChangeAddNode.Enum(), NodeId: new(uint64)}},
			Context:    nil}, false},
		{"joint implicit transition with empty changes", &raftpb.ConfChangeV2{
			Transition: raftpb.ConfChangeTransition_ConfChangeTransitionJointImplicit.Enum(), Changes: nil,
			Context: nil}, false},
		{"joint explicit transition with empty changes", &raftpb.ConfChangeV2{
			Transition: raftpb.ConfChangeTransition_ConfChangeTransitionJointExplicit.Enum(), Changes: nil,
			Context: nil}, false},
		{"auto transition with multiple changes", &raftpb.ConfChangeV2{
			Transition: raftpb.ConfChangeTransition_ConfChangeTransitionAuto.Enum(),
			Changes: []*raftpb.ConfChangeSingle{
				{Type: raftpb.ConfChangeAddNode.Enum(), NodeId: new(uint64)},
				{Type: raftpb.ConfChangeRemoveNode.Enum(), NodeId: new(uint64)},
			}, Context: nil}, false},
	}
	for _, tt := range tests {
		got := tt.cc.LeaveJoint()
		autoLeave, ok := tt.cc.EnterJoint()
		emit(fmt.Sprintf("%s: LeaveJoint() = %v, want %v; EnterJoint() = %v, %v", tt.name, got, tt.expected, autoLeave, ok))
	}
}

func testConfStateEquivalent() {
	emit("== TestConfState_Equivalent")
	testCases := []equivalentCase{
		// Reordered voters and learners.
		{&raftpb.ConfState{
			Voters:         []uint64{1, 2, 3},
			Learners:       []uint64{5, 4, 6},
			VotersOutgoing: []uint64{9, 8, 7},
			LearnersNext:   []uint64{10, 20, 15},
		}, &raftpb.ConfState{
			Voters:         []uint64{1, 2, 3},
			Learners:       []uint64{4, 5, 6},
			VotersOutgoing: []uint64{7, 9, 8},
			LearnersNext:   []uint64{20, 10, 15},
		}, true},
		// Not sensitive to nil vs empty slice.
		{&raftpb.ConfState{Voters: []uint64{}}, &raftpb.ConfState{Voters: []uint64(nil)}, true},
		// Non-equivalent voters.
		{&raftpb.ConfState{Voters: []uint64{1, 2, 3, 4}}, &raftpb.ConfState{Voters: []uint64{2, 1, 3}}, false},
		{&raftpb.ConfState{Voters: []uint64{1, 4, 3}}, &raftpb.ConfState{Voters: []uint64{2, 1, 3}}, false},
		// Non-equivalent learners.
		{&raftpb.ConfState{Voters: []uint64{1, 2, 3, 4}}, &raftpb.ConfState{Voters: []uint64{2, 1, 3}}, false},
		// Sensitive to AutoLeave flag.
		{&raftpb.ConfState{AutoLeave: new(true)}, &raftpb.ConfState{}, false},
	}
	for i, tc := range testCases {
		cs := raftpb.EnsureConfState(tc.cs)
		cs2 := raftpb.EnsureConfState(tc.cs2)
		err := cs.Equivalent(cs2)
		emit(fmt.Sprintf("%d: ok=%v want %v; inputs %s %s", i, err == nil, tc.ok, dump(cs), dump(cs2)))
	}
	emit(fmt.Sprintf("nil: %s", errText((*raftpb.ConfState)(nil).Equivalent(&raftpb.ConfState{}))))
}

func testEdges() {
	emit("== edges")
	var nilEntry *raftpb.Entry
	emit(fmt.Sprintf("Size(nil)=%d Size(typed nil)=%d Size(empty)=%d", proto.Size(nil), proto.Size(nilEntry),
		proto.Size(&raftpb.Entry{})))
	emit(fmt.Sprintf("Marshal(nil): %s", marshalText(nil)))
	emit(fmt.Sprintf("Marshal(typed nil): %s", marshalText(nilEntry)))
	emit(fmt.Sprintf("Marshal(empty): %s", marshalText(&raftpb.Entry{})))
	emit(fmt.Sprintf("Clone(nil)==nil: %v", proto.Clone(nil) == nil))
	c := proto.Clone(nilEntry)
	ce, isEntry := c.(*raftpb.Entry)
	emit(fmt.Sprintf("Clone(typed nil): %v %v", isEntry, ce == nil))
	emit(fmt.Sprintf("Equal(nil, nil)=%v Equal(nil, typed nil)=%v", proto.Equal(nil, nil), proto.Equal(nil, nilEntry)))
	emit(fmt.Sprintf("Equal(typed nil, typed nil)=%v Equal(typed nil, empty)=%v", proto.Equal(nilEntry, (*raftpb.Entry)(nil)),
		proto.Equal(nilEntry, &raftpb.Entry{})))
	emit(fmt.Sprintf("Equal(nil Entry, nil HardState)=%v Equal(Entry, HardState)=%v",
		proto.Equal(nilEntry, (*raftpb.HardState)(nil)), proto.Equal(&raftpb.Entry{}, &raftpb.HardState{})))

	// Presence: nil and empty bytes, nil and empty messages, and nil and empty repeated fields.
	e1 := &raftpb.Entry{Data: []byte{}}
	emit(fmt.Sprintf("empty Data: %s size=%d equal(empty)=%v", marshalText(e1), proto.Size(e1), proto.Equal(e1, &raftpb.Entry{})))
	s1 := &raftpb.Snapshot{Metadata: &raftpb.SnapshotMetadata{}}
	emit(fmt.Sprintf("empty Metadata: %s equal(empty)=%v", marshalText(s1), proto.Equal(s1, &raftpb.Snapshot{})))
	cs1 := &raftpb.ConfState{Voters: []uint64{}}
	emit(fmt.Sprintf("empty Voters: %s equal(empty)=%v", marshalText(cs1), proto.Equal(cs1, &raftpb.ConfState{})))
	cl := proto.Clone(cs1).(*raftpb.ConfState)
	emit(fmt.Sprintf("Clone empty Voters: %s", dump(cl)))
	m1 := &raftpb.Message{Entries: []*raftpb.Entry{nil, {}}}
	emit(fmt.Sprintf("nil entry: %s size=%d equal=%v", marshalText(m1), proto.Size(m1),
		proto.Equal(m1, &raftpb.Message{Entries: []*raftpb.Entry{{}, {}}})))
	emit(fmt.Sprintf("Clone nil entry: %s", dump(proto.Clone(m1))))
	neg := raftpb.MessageType(-1)
	m2 := &raftpb.Message{Type: &neg}
	emit(fmt.Sprintf("negative enum: %s size=%d %s", marshalText(m2), proto.Size(m2), neg.String()))
	emit(fmt.Sprintf("enum names: %s %s %s %s", raftpb.MsgForgetLeader, raftpb.MessageType(24), raftpb.EntryConfChangeV2,
		raftpb.ConfChangeTransitionJointExplicit))
	emit(fmt.Sprintf("getters on nil: %d %v %v %s %v", (*raftpb.Message)(nil).GetTerm(), (*raftpb.Message)(nil).GetReject(),
		(*raftpb.Message)(nil).GetSnapshot() == nil, (*raftpb.Message)(nil).GetType(),
		(*raftpb.ConfChangeV2)(nil).GetTransition()))

	// Unmarshal copies bytes fields, and resets the message first.
	in := []byte{0x22, 0x01, 0x41}
	e2 := &raftpb.Entry{Term: new(uint64(5))}
	err4 := proto.Unmarshal(in, e2)
	in[2] = 0x42
	emit(fmt.Sprintf("copy and reset: %s %s", errText(err4), dump(e2)))

	cloneSource := &raftpb.Entry{}
	cloneErr := proto.Unmarshal([]byte{0x10, 0, 0x22, 1, 0x41, 0xa0, 0x01, 0x01}, cloneSource)
	cloned := proto.CloneOf(cloneSource)
	*cloneSource.Term = 7
	cloneSource.Data[0] = 0x42
	cloneSource.ProtoReflect().GetUnknown()[2] = 2
	emit(fmt.Sprintf("CloneOf: %s %s nil=%v", errText(cloneErr), marshalText(cloned), proto.CloneOf(nilEntry) == nil))

	// Unknown fields compare by field number, in order within each number.
	u1 := &raftpb.Entry{}
	u2 := &raftpb.Entry{}
	u3 := &raftpb.Entry{}
	err5 := proto.Unmarshal([]byte{0xa0, 0x01, 0x01, 0xa8, 0x01, 0x02, 0xa0, 0x01, 0x03}, u1)
	err6 := proto.Unmarshal([]byte{0xa8, 0x01, 0x02, 0xa0, 0x01, 0x01, 0xa0, 0x01, 0x03}, u2)
	err7 := proto.Unmarshal([]byte{0xa0, 0x01, 0x03, 0xa8, 0x01, 0x02, 0xa0, 0x01, 0x01}, u3)
	emit(fmt.Sprintf("unknown order: %s %s %s %v %v", errText(err5), errText(err6), errText(err7), proto.Equal(u1, u2),
		proto.Equal(u1, u3)))

	// The largest field number, and one past it.
	for _, num := range []uint64{1<<29 - 1, 1 << 29} {
		m := &raftpb.Entry{}
		err := proto.Unmarshal(appendVarint(appendTag(nil, num, 0), 1), m)
		emit(fmt.Sprintf("field %d: %s size=%d", num, errText(err), proto.Size(m)))
	}

	// The recursion limit: responses nested to depth n.
	for _, n := range []int{9999, 10000, 10001} {
		var b []byte
		for i := 0; i < n-1; i++ {
			b = append(appendVarint([]byte{14<<3 | 2}, uint64(len(b))), b...)
		}
		m := &raftpb.Message{}
		emit(fmt.Sprintf("depth %d: %s", n, errText(proto.Unmarshal(b, m))))
	}

	// Unknown groups nested to depth n.
	for _, n := range []int{10001, 10002} {
		var b []byte
		for i := 0; i < n; i++ {
			b = append(b, 15<<3|3)
		}
		for i := 0; i < n; i++ {
			b = append(b, 15<<3|4)
		}
		m := &raftpb.Entry{}
		emit(fmt.Sprintf("groups %d: %s size=%d", n, errText(proto.Unmarshal(b, m)), proto.Size(m)))
	}

	// MarshalConfChange, ConfChangesFromString, and ConfChangesToString.
	typ, data, err := raftpb.MarshalConfChange(nil)
	emit(fmt.Sprintf("MarshalConfChange(nil): %s %v %s", typ, data == nil, errText(err)))
	cc := &raftpb.ConfChange{Type: raftpb.ConfChangeRemoveNode.Enum(), NodeId: new(uint64(7)),
		Context: []byte("ctx"), Id: new(uint64(3))}
	typ, data, err = raftpb.MarshalConfChange(cc)
	emit(fmt.Sprintf("MarshalConfChange(v1): %s [%x] %s", typ, data, errText(err)))
	typ, data, err = raftpb.MarshalConfChange(cc.AsV2())
	emit(fmt.Sprintf("MarshalConfChange(v2): %s [%x] %s %s", typ, data, errText(err), dump(cc.AsV2())))
	for _, s := range []string{"", " v1 l2  ", "v1 l2 r3 u4", "x1", "v", "vx", "v18446744073709551616", "v1  l2"} {
		ccs, err := raftpb.ConfChangesFromString(s)
		parts := []string{}
		for _, c := range ccs {
			parts = append(parts, dump(c))
		}
		emit(fmt.Sprintf("FromString(%q): %v [%s] %s -> %q", s, ccs == nil, strings.Join(parts, " "), errText(err),
			raftpb.ConfChangesToString(ccs)))
	}
	bad := raftpb.ConfChangeType(9)
	emit(fmt.Sprintf("ToString(unknown): %q", raftpb.ConfChangesToString([]*raftpb.ConfChangeSingle{{Type: &bad}, nil})))
	es := raftpb.EnsureSnapshot(nil)
	emit(fmt.Sprintf("EnsureSnapshot(nil): %s", dump(es)))

	// String: the text format, through fmt, which calls the String method of a message.
	emit(fmt.Sprintf("String(typed nil): %s String(empty): %q", text(nilEntry), text(&raftpb.Entry{})))
	esc := &raftpb.Entry{Term: new(uint64(1)), Type: raftpb.EntryConfChange.Enum(),
		Data: []byte("\x00\x01\x0f\x10\x1f \"'\\\n\r\t\x7f\x80\xc2\x80\xc2\x9f\xc2\xa0\u00e9\u2028\U0001f600\xff\xe2\x82")}
	emit(fmt.Sprintf("String(escapes): %s", text(esc)))
	bad2 := raftpb.EntryType(7)
	m4 := &raftpb.Message{Type: raftpb.MsgApp.Enum(), To: new(uint64(2)), Reject: new(false), Context: []byte{},
		Entries: []*raftpb.Entry{nil, {Type: &bad2}, esc},
		Snapshot: &raftpb.Snapshot{Metadata: &raftpb.SnapshotMetadata{
			ConfState: &raftpb.ConfState{Voters: []uint64{1, 2}, AutoLeave: new(true)}}},
		Responses: []*raftpb.Message{{From: new(uint64(3))}, {}}}
	emit(fmt.Sprintf("String(nested): %s", text(m4)))
	emit(fmt.Sprintf("String(slice): %s", text(m4.Entries)))
	emit(fmt.Sprintf("String(v1): %s String(v2): %s", text(cc), text(cc.AsV2())))
	emit(fmt.Sprintf("String(unknown): %s", text(u1)))
	g := &raftpb.Entry{}
	errG := proto.Unmarshal([]byte{0x7b, 0x08, 0x01, 0x8b, 0x01, 0x8c, 0x01, 0x7c, 0x85, 0x01, 1, 2, 3, 0xf4,
		0x89, 0x01, 1, 2, 3, 4, 5, 6, 7, 0xf8, 0x92, 0x01, 0x02, 'h', 'i'}, g)
	emit(fmt.Sprintf("String(unknown groups): %s %s", errText(errG), text(g)))
}

func testRandom(seed uint64, n int, full int) {
	emit(fmt.Sprintf("== random seed=%d n=%d", seed, n))
	r := &rng{state: seed}
	var h uint64 = 14695981039346656037
	for i := 0; i < n; i++ {
		name := typeNames[r.intn(len(typeNames))]
		b := gen(r, name, 0)
		m := newMessage(name)
		err := proto.Unmarshal(b, m)
		var rec strings.Builder
		fmt.Fprintf(&rec, "%d %s [%x]\n  unmarshal: %s\n  dump: %s\n", i, name, b, errText(err), dump(m))
		fmt.Fprintf(&rec, "  text: %s\n", text(m))
		fmt.Fprintf(&rec, "  size=%d marshal: %s\n", proto.Size(m), marshalText(m))
		c := proto.Clone(m)
		fmt.Fprintf(&rec, "  clone: %s equal=%v\n", dump(c), proto.Equal(m, c))

		// A second message of the same type, and the first one re-read from its encoding.
		m2 := newMessage(name)
		err2 := proto.Unmarshal(gen(r, name, 0), m2)
		fmt.Fprintf(&rec, "  other: %s equal=%v\n", errText(err2), proto.Equal(m, m2))
		enc, _ := proto.Marshal(m)
		m3 := newMessage(name)
		err3 := proto.Unmarshal(enc, m3)
		fmt.Fprintf(&rec, "  reread: %s equal=%v marshal: %s\n", errText(err3), proto.Equal(m, m3), marshalText(m3))
		if i < full {
			out.WriteString(rec.String())
		}
		h = fnv(h, rec.String())
	}
	emit(fmt.Sprintf("hash %016x", h))
}

func main() {
	testLeaveJoint()
	testConfStateEquivalent()
	testEdges()
	flush()
	testRandom(1, 4000, 300)
	flush()
	testRandom(2, 4000, 0)
	testRandom(3, 4000, 0)
	flush()
	os.Exit(0)
}
