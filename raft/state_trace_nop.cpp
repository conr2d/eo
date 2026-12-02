//@L state_trace_nop.go:1

//go:build !with_tla

#include "go.etcd.io/raft/v3/package.h"

namespace go_etcd_io_raft_v3 {

void traceInitState(ptr<raft> _eo_arg_0) {}

void traceReady(ptr<raft> _eo_arg_0) {}

void traceCommit(ptr<raft> _eo_arg_0) {}

//@doc traceReplicate
void traceReplicate(ptr<raft> _eo_arg_0, slice<ptr<raftpb::Entry>> _eo_arg_1) {}

void traceBecomeFollower(ptr<raft> _eo_arg_0) {}

void traceBecomeCandidate(ptr<raft> _eo_arg_0) {}

void traceBecomeLeader(ptr<raft> _eo_arg_0) {}

void traceChangeConfEvent(raftpb::ConfChangeI _eo_arg_0, ptr<raft> _eo_arg_1) {}

void traceConfChangeEvent(tracker::Config _eo_arg_0, ptr<raft> _eo_arg_1) {}

void traceSendMessage(ptr<raft> _eo_arg_0, ptr<raftpb::Message> _eo_arg_1) {}

void traceReceiveMessage(ptr<raft> _eo_arg_0, ptr<raftpb::Message> _eo_arg_1) {}

} // namespace go_etcd_io_raft_v3
