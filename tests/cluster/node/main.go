// A raft node that the cluster test drives over its standard input and output: a RawNode on a
// MemoryStorage, which reads one command a line and answers with what it did, then a line ".". The
// cluster test runs the Go program and its translation side by side, routes the messages that each
// sends, and requires every answer of every node to be the same, whichever language runs it.
//
// The node takes its ID and the size of the cluster as arguments. The cluster starts from a
// snapshot at index 1 whose voters are nodes 1 to n. An election never times out, so a node becomes
// a candidate only by "campaign" or a leadership transfer, and randomness plays no part. An optional
// third argument is the election timeout in ticks, which raft randomizes, for the chaos test.
//
// Commands:
//
//	tick                  RawNode.Tick
//	campaign              RawNode.Campaign
//	propose <data>        RawNode.Propose
//	conf <type> <id>      RawNode.ProposeConfChange of a ConfChange, such as ConfChangeAddLearnerNode
//	transfer <id>         RawNode.TransferLeader
//	unreachable <id>      RawNode.ReportUnreachable
//	snapshot <id> <ok>    RawNode.ReportSnapshot, of SnapshotFinish if ok is "true", else SnapshotFailure
//	step <hex>            RawNode.Step of a raftpb.Message in protobuf's wire format
//	compact               a snapshot at the applied index, and the log compacted to it
//	ready                 handles each Ready until there is none
//	state                 the node's state
//
// A Ready is described by raft.DescribeReady and handled as the interaction tests handle it: its
// state and entries are stored, its committed entries applied, and its messages printed as "send
// <to> <type> <hex>". The state machine appends the data of each applied entry, and "apply" lines report
// each entry that it applies. Logs print at every level, before the answer of the command that
// logged them.
package main

import (
	"bufio"
	"encoding/hex"
	"fmt"
	"os"
	"strconv"
	"strings"

	"go.etcd.io/raft/v3"
	"go.etcd.io/raft/v3/raftpb"
	"google.golang.org/protobuf/proto"
)

type logger struct {
	out *strings.Builder
}

var _ raft.Logger = (*logger)(nil)

func (l *logger) printf(lvl string, format string, args ...interface{}) {
	fmt.Fprintf(l.out, "%s %s\n", lvl, fmt.Sprintf(format, args...))
}

func (l *logger) print(lvl string, args ...interface{}) {
	fmt.Fprintf(l.out, "%s %s", lvl, fmt.Sprintln(args...))
}

func (l *logger) Debug(v ...interface{})                 { l.print("DEBUG", v...) }
func (l *logger) Debugf(format string, v ...interface{}) { l.printf("DEBUG", format, v...) }
func (l *logger) Info(v ...interface{})                  { l.print("INFO", v...) }
func (l *logger) Infof(format string, v ...interface{})  { l.printf("INFO", format, v...) }
func (l *logger) Warning(v ...interface{})               { l.print("WARN", v...) }
func (l *logger) Warningf(format string, v ...interface{}) {
	l.printf("WARN", format, v...)
}
func (l *logger) Error(v ...interface{})                 { l.print("ERROR", v...) }
func (l *logger) Errorf(format string, v ...interface{}) { l.printf("ERROR", format, v...) }
func (l *logger) Fatal(v ...interface{}) {
	l.print("FATAL", v...)
	panic(fmt.Sprint(v...))
}
func (l *logger) Fatalf(format string, v ...interface{}) {
	l.printf("FATAL", format, v...)
	panic(fmt.Sprintf(format, v...))
}
func (l *logger) Panic(v ...interface{}) {
	l.print("PANIC", v...)
	panic(fmt.Sprint(v...))
}
func (l *logger) Panicf(format string, v ...interface{}) {
	l.printf("PANIC", format, v...)
	panic(fmt.Sprintf(format, v...))
}

type node struct {
	rn      *raft.RawNode
	storage *raft.MemoryStorage
	out     *strings.Builder
	// The configuration and the state machine as of the applied index.
	confState *raftpb.ConfState
	applied   uint64
	state     []byte
}

// parseID parses a node ID, which must be valid.
func parseID(s string) uint64 {
	id, err := strconv.ParseUint(s, 10, 64)
	if err != nil {
		panic(err)
	}
	return id
}

// hash is FNV-1a, so that the state of a node prints short.
func hash(b []byte) uint64 {
	h := uint64(14695981039346656037)
	for _, c := range b {
		h ^= uint64(c)
		h *= 1099511628211
	}
	return h
}

func (n *node) handle(args []string) error {
	switch args[0] {
	case "tick":
		n.rn.Tick()
	case "campaign":
		return n.rn.Campaign()
	case "propose":
		return n.rn.Propose([]byte(args[1]))
	case "conf":
		typ, ok := raftpb.ConfChangeType_value[args[1]]
		if !ok {
			panic("unknown conf change type " + args[1])
		}
		cc := &raftpb.ConfChange{
			Type:   new(raftpb.ConfChangeType(typ)),
			NodeId: new(parseID(args[2])),
		}
		return n.rn.ProposeConfChange(cc)
	case "transfer":
		n.rn.TransferLeader(parseID(args[1]))
	case "unreachable":
		n.rn.ReportUnreachable(parseID(args[1]))
	case "snapshot":
		status := raft.SnapshotFailure
		if args[2] == "true" {
			status = raft.SnapshotFinish
		}
		n.rn.ReportSnapshot(parseID(args[1]), status)
	case "step":
		b, err := hex.DecodeString(args[1])
		if err != nil {
			panic(err)
		}
		m := &raftpb.Message{}
		if err := proto.Unmarshal(b, m); err != nil {
			panic(err)
		}
		return n.rn.Step(m)
	case "compact":
		if _, err := n.storage.CreateSnapshot(n.applied, n.confState, n.state); err != nil {
			return err
		}
		return n.storage.Compact(n.applied)
	case "ready":
		for n.rn.HasReady() {
			if err := n.processReady(); err != nil {
				return err
			}
		}
	case "state":
		st := n.rn.BasicStatus()
		fmt.Fprintf(n.out, "state %d %s term=%d vote=%d commit=%d lead=%d applied=%d voters=%v learners=%v hash=%x\n",
			st.ID, st.RaftState, st.HardState.GetTerm(), st.HardState.GetVote(), st.HardState.GetCommit(), st.Lead,
			n.applied, n.confState.GetVoters(), n.confState.GetLearners(), hash(n.state))
	default:
		panic("unknown command " + args[0])
	}
	return nil
}

func (n *node) processReady() error {
	rd := n.rn.Ready()
	n.out.WriteString(raft.DescribeReady(rd, nil))
	if !raft.IsEmptyHardState(rd.HardState) {
		if err := n.storage.SetHardState(rd.HardState); err != nil {
			return err
		}
	}
	if !raft.IsEmptySnap(rd.Snapshot) {
		if err := n.storage.ApplySnapshot(rd.Snapshot); err != nil {
			return err
		}
		n.confState = rd.Snapshot.GetMetadata().GetConfState()
		n.applied = rd.Snapshot.GetMetadata().GetIndex()
		n.state = append([]byte(nil), rd.Snapshot.GetData()...)
		fmt.Fprintf(n.out, "restore %d %x\n", n.applied, hash(n.state))
	}
	if err := n.storage.Append(rd.Entries); err != nil {
		return err
	}
	for _, ent := range rd.CommittedEntries {
		var update []byte
		switch ent.GetType() {
		case raftpb.EntryConfChange:
			cc := &raftpb.ConfChange{}
			if err := proto.Unmarshal(ent.GetData(), cc); err != nil {
				return err
			}
			n.confState = n.rn.ApplyConfChange(cc)
			update = []byte(raft.DescribeConfChange(cc))
		case raftpb.EntryConfChangeV2:
			cc := &raftpb.ConfChangeV2{}
			if err := proto.Unmarshal(ent.GetData(), cc); err != nil {
				return err
			}
			n.confState = n.rn.ApplyConfChange(cc)
			update = []byte(raft.DescribeConfChange(cc))
		default:
			update = ent.GetData()
		}
		n.state = append(n.state, update...)
		n.applied = ent.GetIndex()
		fmt.Fprintf(n.out, "apply %d %d %x %x\n", ent.GetIndex(), ent.GetTerm(), update, hash(n.state))
	}
	for _, m := range rd.Messages {
		b, err := proto.Marshal(m)
		if err != nil {
			return err
		}
		fmt.Fprintf(n.out, "send %d %s %x\n", m.GetTo(), m.GetType(), b)
	}
	n.rn.Advance(rd)
	return nil
}

func main() {
	id := parseID(os.Args[1])
	size, err := strconv.Atoi(os.Args[2])
	if err != nil {
		panic(err)
	}
	electionTick := 1 << 30
	if len(os.Args) > 3 {
		electionTick, err = strconv.Atoi(os.Args[3])
		if err != nil {
			panic(err)
		}
	}
	var voters []uint64
	for i := 1; i <= size; i++ {
		voters = append(voters, uint64(i))
	}
	out := &strings.Builder{}
	n := &node{
		storage:   raft.NewMemoryStorage(),
		out:       out,
		confState: &raftpb.ConfState{Voters: voters},
		applied:   1,
	}
	snap := &raftpb.Snapshot{
		Metadata: &raftpb.SnapshotMetadata{ConfState: n.confState, Index: new(uint64(1)), Term: new(uint64(1))},
	}
	if err := n.storage.ApplySnapshot(snap); err != nil {
		panic(err)
	}
	n.rn, err = raft.NewRawNode(&raft.Config{
		ID:            id,
		ElectionTick:  electionTick,
		HeartbeatTick: 1,
		Storage:       n.storage,
		Applied:       1,
		// Small limits, so that the log is sent in many messages and flow control comes into play.
		MaxSizePerMsg:             64,
		MaxCommittedSizePerReady:  128,
		MaxUncommittedEntriesSize: 1 << 12,
		MaxInflightMsgs:           4,
		PreVote:                   true,
		Logger:                    &logger{out},
	})
	if err != nil {
		panic(err)
	}
	sc := bufio.NewScanner(os.Stdin)
	sc.Buffer(nil, 1<<26)
	for sc.Scan() {
		if err := n.handle(strings.Fields(sc.Text())); err != nil {
			fmt.Fprintf(out, "error %v\n", err)
		}
		out.WriteString(".\n")
		fmt.Print(out.String())
		out.Reset()
	}
	if err := sc.Err(); err != nil {
		panic(err)
	}
}
