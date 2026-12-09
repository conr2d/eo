#pragma once

#include <eo/bytes.h>
#include <eo/context.h>
#include <eo/crypto/rand.h>
#include <eo/encoding/binary.h>
#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/io.h>
#include <eo/log.h>
#include <eo/math.h>
#include <eo/math/big.h>
#include <eo/os.h>
#include <eo/slices.h>
#include <eo/strings.h>
#include <eo/struct.h>
#include <eo/sync.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

#include "go.etcd.io/raft/v3/confchange/package.h"
#include "go.etcd.io/raft/v3/quorum/package.h"
#include "go.etcd.io/raft/v3/raftpb/package.h"
#include "go.etcd.io/raft/v3/tracker/package.h"
#include "google.golang.org/protobuf/proto/package.h"

using namespace eo;

namespace go_etcd_io_raft_v3 {

namespace _eo_package = ::go_etcd_io_raft_v3;
namespace confchange = ::go_etcd_io_raft_v3_confchange;
namespace quorum = ::go_etcd_io_raft_v3_quorum;
namespace pb = ::go_etcd_io_raft_v3_raftpb;
namespace raftpb = ::go_etcd_io_raft_v3_raftpb;
namespace tracker = ::go_etcd_io_raft_v3_tracker;
namespace proto = ::google_golang_org_protobuf_proto;

inline constexpr int64_t calldepth = 2;

// None is a placeholder node ID used when there is no leader.
inline constexpr uint64_t None = 0u;
// LocalAppendThread is a reference to a local thread that saves unstable
// log entries and snapshots to stable storage. The identifier is used as a
// target for MsgStorageAppend messages when AsyncStorageWrites is enabled.
inline constexpr uint64_t LocalAppendThread = 18446744073709551615u;
// LocalApplyThread is a reference to a local thread that applies committed
// log entries to the local state machine. The identifier is used as a
// target for MsgStorageApply messages when AsyncStorageWrites is enabled.
inline constexpr uint64_t LocalApplyThread = 18446744073709551614u;

inline constexpr bool StateTraceDeployed = false;

struct raftLog;
struct unstable;
struct Logger;
struct DefaultLogger;
struct SnapshotStatus;
struct SoftState;
struct Ready;
struct Node;
struct Peer;
struct msgWithResult;
struct node;
struct ReadOnlyOption;
struct lockedRand;
struct CampaignType;
struct StateType;
struct Config;
struct raft;
struct stepFunc;
struct RawNode;
struct ProgressType;
struct ReadState;
struct readIndexRequest;
struct readOnly;
struct TraceLogger;
struct TracingEvent;
struct Status;
struct BasicStatus;
struct Storage;
struct inMemStorageCallStats;
struct MemoryStorage;
struct entryID;
struct logSlice;
struct EntryFormatter;
struct entryEncodingSize;
struct entryPayloadSize;

// Storage is an interface that may be implemented by the application
// to retrieve log entries from storage.
//
// If any Storage method returns an error, the raft instance will
// become inoperable and refuse to participate in elections; the
// application is responsible for cleanup and recovery in this case.
struct Storage : interface<Storage> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "raft.Storage";

  // InitialState returns the saved HardState and ConfState information.
  // The returned HardState may be nil to indicate that no HardState has been
  // persisted yet; IsEmptyHardState treats nil as empty.
  // The returned ConfState must not be nil; if no ConfState has been
  // persisted yet, return an empty ConfState instead.
  auto InitialState() const -> std::tuple<ptr<pb::HardState>, ptr<pb::ConfState>, error>;

  // Entries returns a slice of consecutive log entries in the range [lo, hi),
  // starting from lo. The maxSize limits the total size of the log entries
  // returned, but Entries returns at least one entry if any.
  //
  // The caller of Entries owns the returned slice, and may append to it. The
  // individual entries in the slice must not be mutated, neither by the Storage
  // implementation nor the caller. Note that raft may forward these entries
  // back to the application via Ready struct, so the corresponding handler must
  // not mutate entries either (see comments in Ready struct).
  //
  // Since the caller may append to the returned slice, Storage implementation
  // must protect its state from corruption that such appends may cause. For
  // example, common ways to do so are:
  //  - allocate the slice before returning it (safest option),
  //  - return a slice protected by Go full slice expression, which causes
  //  copying on appends (see MemoryStorage).
  //
  // Returns ErrCompacted if entry lo has been compacted, or ErrUnavailable if
  // encountered an unavailable entry in [lo, hi).
  auto Entries(uint64_t lo, uint64_t hi, uint64_t maxSize) const -> func<std::tuple<slice<ptr<pb::Entry>>, error>>;

  // Term returns the term of entry i, which must be in the range
  // [FirstIndex()-1, LastIndex()]. The term of the entry before
  // FirstIndex is retained for matching purposes even though the
  // rest of that entry may not be available.
  auto Term(uint64_t i) const -> func<std::tuple<uint64_t, error>>;
  // LastIndex returns the index of the last entry in the log.
  auto LastIndex() const -> func<std::tuple<uint64_t, error>>;
  // FirstIndex returns the index of the first log entry that is
  // possibly available via Entries (older entries have been incorporated
  // into the latest Snapshot; if storage only contains the dummy entry the
  // first log entry is not available).
  auto FirstIndex() const -> func<std::tuple<uint64_t, error>>;
  // Snapshot returns the most recent snapshot.
  // If snapshot is temporarily unavailable, it should return ErrSnapshotTemporarilyUnavailable,
  // so raft state machine could know that Storage needs some time to prepare
  // snapshot and call Snapshot later.
  auto Snapshot() const -> func<std::tuple<ptr<pb::Snapshot>, error>>;

  using _eo_methods = eo::methods<eo::method<&Storage::InitialState, "InitialState">,
    eo::method<&Storage::Entries, "Entries">,
    eo::method<&Storage::Term, "Term">,
    eo::method<&Storage::LastIndex, "LastIndex">,
    eo::method<&Storage::FirstIndex, "FirstIndex">,
    eo::method<&Storage::Snapshot, "Snapshot">>;
};

struct Logger : interface<Logger> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "raft.Logger";

  void Debug(slice<any> v) const;
  void Debugf(std::string format, slice<any> v) const;

  void Error(slice<any> v) const;
  void Errorf(std::string format, slice<any> v) const;

  void Info(slice<any> v) const;
  void Infof(std::string format, slice<any> v) const;

  void Warning(slice<any> v) const;
  void Warningf(std::string format, slice<any> v) const;

  void Fatal(slice<any> v) const;
  void Fatalf(std::string format, slice<any> v) const;

  void Panic(slice<any> v) const;
  void Panicf(std::string format, slice<any> v) const;

  using _eo_methods = eo::methods<eo::method<&Logger::Debug, "Debug">,
    eo::method<&Logger::Debugf, "Debugf">,
    eo::method<&Logger::Error, "Error">,
    eo::method<&Logger::Errorf, "Errorf">,
    eo::method<&Logger::Info, "Info">,
    eo::method<&Logger::Infof, "Infof">,
    eo::method<&Logger::Warning, "Warning">,
    eo::method<&Logger::Warningf, "Warningf">,
    eo::method<&Logger::Fatal, "Fatal">,
    eo::method<&Logger::Fatalf, "Fatalf">,
    eo::method<&Logger::Panic, "Panic">,
    eo::method<&Logger::Panicf, "Panicf">>;
};

// unstable contains "unstable" log entries and snapshot state that has
// not yet been written to Storage. The type serves two roles. First, it
// holds on to new log entries and an optional snapshot until they are
// handed to a Ready struct for persistence. Second, it continues to
// hold on to this state after it has been handed off to provide raftLog
// with a view of the in-progress log entries and snapshot until their
// writes have been stabilized and are guaranteed to be reflected in
// queries of Storage. After this point, the corresponding log entries
// and/or snapshot can be cleared from unstable.
//
// unstable.entries[i] has raft log position i+unstable.offset.
// Note that unstable.offset may be less than the highest log
// position in storage; this means that the next write to storage
// might need to truncate the log before persisting unstable.entries.
struct unstable {
  static constexpr std::string_view _eo_name = "raft.unstable";

  // the incoming unstable snapshot, if any.
  ptr<pb::Snapshot> snapshot{};
  // all entries that have not yet been written to storage.
  eo::slice<ptr<pb::Entry>> entries{};
  // entries[i] has raft log position i+offset.
  uint64_t offset{};

  // if true, snapshot is being written to storage.
  bool snapshotInProgress{};

  // entries[:offsetInProgress-offset] are being written to storage.
  // Like offset, offsetInProgress is exclusive, meaning that it
  // contains the index following the largest in-progress entry.
  // Invariant: offset <= offsetInProgress
  uint64_t offsetInProgress{};

  _eo_package::Logger logger{};

  auto operator==(const unstable&) const -> bool = default;

  static auto maybeFirstIndex(ptr<unstable> u) -> std::tuple<uint64_t, bool>;
  static auto maybeLastIndex(ptr<unstable> u) -> std::tuple<uint64_t, bool>;
  static auto maybeTerm(ptr<unstable> u, uint64_t i) -> std::tuple<uint64_t, bool>;
  static auto nextEntries(ptr<unstable> u) -> eo::slice<ptr<pb::Entry>>;
  static auto nextSnapshot(ptr<unstable> u) -> ptr<pb::Snapshot>;
  static void acceptInProgress(ptr<unstable> u);
  static void stableTo(ptr<unstable> u, entryID id);
  static void shrinkEntriesArray(ptr<unstable> u);
  static void stableSnapTo(ptr<unstable> u, uint64_t i);
  static void restore(ptr<unstable> u, ptr<pb::Snapshot> s);
  static void truncateAndAppend(ptr<unstable> u, eo::slice<ptr<pb::Entry>> ents);
  static auto slice(ptr<unstable> u, uint64_t lo, uint64_t hi) -> eo::slice<ptr<pb::Entry>>;
  static void mustCheckOutOfBounds(ptr<unstable> u, uint64_t lo, uint64_t hi);

  using _eo_methods = eo::methods<eo::method<&unstable::maybeFirstIndex, "maybeFirstIndex">,
    eo::method<&unstable::maybeLastIndex, "maybeLastIndex">,
    eo::method<&unstable::maybeTerm, "maybeTerm">,
    eo::method<&unstable::nextEntries, "nextEntries">,
    eo::method<&unstable::nextSnapshot, "nextSnapshot">,
    eo::method<&unstable::acceptInProgress, "acceptInProgress">,
    eo::method<&unstable::stableTo, "stableTo">,
    eo::method<&unstable::shrinkEntriesArray, "shrinkEntriesArray">,
    eo::method<&unstable::stableSnapTo, "stableSnapTo">,
    eo::method<&unstable::restore, "restore">,
    eo::method<&unstable::truncateAndAppend, "truncateAndAppend">,
    eo::method<&unstable::slice, "slice">,
    eo::method<&unstable::mustCheckOutOfBounds, "mustCheckOutOfBounds">>;
};

// entryEncodingSize represents the protocol buffer encoding size of one or more
// entries.
struct entryEncodingSize : eo::defined<entryEncodingSize, uint64_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "raft.entryEncodingSize";
};

struct raftLog {
  static constexpr std::string_view _eo_name = "raft.raftLog";

  // storage contains all stable entries since the last snapshot.
  Storage storage{};

  // unstable contains all unstable entries and snapshot.
  // they will be saved into storage.
  _eo_package::unstable unstable{};

  // committed is the highest log position that is known to be in
  // stable storage on a quorum of nodes.
  uint64_t committed{};
  // applying is the highest log position that the application has
  // been instructed to apply to its state machine. Some of these
  // entries may be in the process of applying and have not yet
  // reached applied.
  // Use: The field is incremented when accepting a Ready struct.
  // Invariant: applied <= applying && applying <= committed
  uint64_t applying{};
  // applied is the highest log position that the application has
  // successfully applied to its state machine.
  // Use: The field is incremented when advancing after the committed
  // entries in a Ready struct have been applied (either synchronously
  // or asynchronously).
  // Invariant: applied <= committed
  uint64_t applied{};

  _eo_package::Logger logger{};

  // maxApplyingEntsSize limits the outstanding byte size of the messages
  // returned from calls to nextCommittedEnts that have not been acknowledged
  // by a call to appliedTo.
  entryEncodingSize maxApplyingEntsSize{};
  // applyingEntsSize is the current outstanding byte size of the messages
  // returned from calls to nextCommittedEnts that have not been acknowledged
  // by a call to appliedTo.
  entryEncodingSize applyingEntsSize{};
  // applyingEntsPaused is true when entry application has been paused until
  // enough progress is acknowledged.
  bool applyingEntsPaused{};

  auto operator==(const raftLog&) const -> bool = default;

  static auto String(ptr<raftLog> l) -> std::string;
  // maybeAppend returns (0, false) if the entries cannot be appended. Otherwise,
  // it returns (last index of new entries, true).
  static auto maybeAppend(ptr<raftLog> l, logSlice a, uint64_t committed) -> func<std::tuple<uint64_t, bool>>;
  static auto append(ptr<raftLog> l, eo::slice<ptr<pb::Entry>> ents) -> func<uint64_t>;
  // findConflict finds the index of the conflict.
  // It returns the first pair of conflicting entries between the existing
  // entries and the given entries, if there are any.
  // If there is no conflicting entries, and the existing entries contains
  // all the given entries, zero will be returned.
  // If there is no conflicting entries, but the given entries contains new
  // entries, the index of the first new entry will be returned.
  // An entry is considered to be conflicting if it has the same index but
  // a different term.
  // The index of the given entries MUST be continuously increasing.
  static auto findConflict(ptr<raftLog> l, eo::slice<ptr<pb::Entry>> ents) -> func<uint64_t>;
  // findConflictByTerm returns a best guess on where this log ends matching
  // another log, given that the only information known about the other log is the
  // (index, term) of its single entry.
  //
  // Specifically, the first returned value is the max guessIndex <= index, such
  // that term(guessIndex) <= term or term(guessIndex) is not known (because this
  // index is compacted or not yet stored).
  //
  // The second returned value is the term(guessIndex), or 0 if it is unknown.
  //
  // This function is used by a follower and leader to resolve log conflicts after
  // an unsuccessful append to a follower, and ultimately restore the steady flow
  // of appends.
  static auto findConflictByTerm(ptr<raftLog> l, uint64_t index, uint64_t term) -> func<std::tuple<uint64_t, uint64_t>>;
  // nextUnstableEnts returns all entries that are available to be written to the
  // local stable log and are not already in-progress.
  static auto nextUnstableEnts(ptr<raftLog> l) -> eo::slice<ptr<pb::Entry>>;
  // hasNextUnstableEnts returns if there are any entries that are available to be
  // written to the local stable log and are not already in-progress.
  static auto hasNextUnstableEnts(ptr<raftLog> l) -> bool;
  // hasNextOrInProgressUnstableEnts returns if there are any entries that are
  // available to be written to the local stable log or in the process of being
  // written to the local stable log.
  static auto hasNextOrInProgressUnstableEnts(ptr<raftLog> l) -> bool;
  // nextCommittedEnts returns all the available entries for execution.
  // Entries can be committed even when the local raft instance has not durably
  // appended them to the local raft log yet. If allowUnstable is true, committed
  // entries from the unstable log may be returned; otherwise, only entries known
  // to reside locally on stable storage will be returned.
  static auto nextCommittedEnts(ptr<raftLog> l, bool allowUnstable) -> func<eo::slice<ptr<pb::Entry>>>;
  // hasNextCommittedEnts returns if there is any available entries for execution.
  // This is a fast check without heavy raftLog.slice() in nextCommittedEnts().
  static auto hasNextCommittedEnts(ptr<raftLog> l, bool allowUnstable) -> bool;
  // maxAppliableIndex returns the maximum committed index that can be applied.
  // If allowUnstable is true, committed entries from the unstable log can be
  // applied; otherwise, only entries known to reside locally on stable storage
  // can be applied.
  static auto maxAppliableIndex(ptr<raftLog> l, bool allowUnstable) -> uint64_t;
  // nextUnstableSnapshot returns the snapshot, if present, that is available to
  // be applied to the local storage and is not already in-progress.
  static auto nextUnstableSnapshot(ptr<raftLog> l) -> ptr<pb::Snapshot>;
  // hasNextUnstableSnapshot returns if there is a snapshot that is available to
  // be applied to the local storage and is not already in-progress.
  static auto hasNextUnstableSnapshot(ptr<raftLog> l) -> bool;
  // hasNextOrInProgressSnapshot returns if there is pending snapshot waiting for
  // applying or in the process of being applied.
  static auto hasNextOrInProgressSnapshot(ptr<raftLog> l) -> bool;
  static auto snapshot(ptr<raftLog> l) -> func<std::tuple<ptr<pb::Snapshot>, error>>;
  static auto firstIndex(ptr<raftLog> l) -> func<uint64_t>;
  static auto lastIndex(ptr<raftLog> l) -> func<uint64_t>;
  static auto commitTo(ptr<raftLog> l, uint64_t tocommit) -> func<>;
  static void appliedTo(ptr<raftLog> l, uint64_t i, entryEncodingSize size);
  static void acceptApplying(ptr<raftLog> l, uint64_t i, entryEncodingSize size, bool allowUnstable);
  static void stableTo(ptr<raftLog> l, entryID id);
  static void stableSnapTo(ptr<raftLog> l, uint64_t i);
  // acceptUnstable indicates that the application has started persisting the
  // unstable entries in storage, and that the current unstable entries are thus
  // to be marked as being in-progress, to avoid returning them with future calls
  // to Ready().
  static void acceptUnstable(ptr<raftLog> l);
  // lastEntryID returns the ID of the last entry in the log.
  static auto lastEntryID(ptr<raftLog> l) -> func<entryID>;
  static auto term(ptr<raftLog> l, uint64_t i) -> func<std::tuple<uint64_t, error>>;
  static auto entries(
    ptr<raftLog> l, uint64_t i, entryEncodingSize maxSize) -> func<std::tuple<eo::slice<ptr<pb::Entry>>, error>>;
  // allEntries returns all entries in the log.
  static auto allEntries(ptr<raftLog> l) -> func<eo::slice<ptr<pb::Entry>>>;
  // isUpToDate determines if a log with the given last entry is more up-to-date
  // by comparing the index and term of the last entries in the existing logs.
  //
  // If the logs have last entries with different terms, then the log with the
  // later term is more up-to-date. If the logs end with the same term, then
  // whichever log has the larger lastIndex is more up-to-date. If the logs are
  // the same, the given log is up-to-date.
  static auto isUpToDate(ptr<raftLog> l, entryID their) -> func<bool>;
  static auto matchTerm(ptr<raftLog> l, entryID id) -> func<bool>;
  static auto maybeCommit(ptr<raftLog> l, entryID at) -> func<bool>;
  static void restore(ptr<raftLog> l, ptr<pb::Snapshot> s);
  // scan visits all log entries in the [lo, hi) range, returning them via the
  // given callback. The callback can be invoked multiple times, with consecutive
  // sub-ranges of the requested range. Returns up to pageSize bytes worth of
  // entries at a time. May return more if a single entry size exceeds the limit.
  //
  // The entries in [lo, hi) must exist, otherwise scan() eventually returns an
  // error (possibly after passing some entries through the callback).
  //
  // If the callback returns an error, scan terminates and returns this error
  // immediately. This can be used to stop the scan early ("break" the loop).
  static auto scan(ptr<raftLog> l,
    uint64_t lo,
    uint64_t hi,
    entryEncodingSize pageSize,
    fn<error(eo::slice<ptr<pb::Entry>>)> v) -> func<error>;
  // slice returns a slice of log entries from lo through hi-1, inclusive.
  static auto slice(ptr<raftLog> l,
    uint64_t lo,
    uint64_t hi,
    entryEncodingSize maxSize) -> func<std::tuple<eo::slice<ptr<pb::Entry>>, error>>;
  // l.firstIndex <= lo <= hi <= l.firstIndex + len(l.entries)
  static auto mustCheckOutOfBounds(ptr<raftLog> l, uint64_t lo, uint64_t hi) -> func<error>;
  static auto zeroTermOnOutOfBounds(ptr<raftLog> l, uint64_t t, error err) -> uint64_t;

  using _eo_methods = eo::methods<eo::method<&raftLog::String, "String">,
    eo::method<&raftLog::maybeAppend, "maybeAppend">,
    eo::method<&raftLog::append, "append">,
    eo::method<&raftLog::findConflict, "findConflict">,
    eo::method<&raftLog::findConflictByTerm, "findConflictByTerm">,
    eo::method<&raftLog::nextUnstableEnts, "nextUnstableEnts">,
    eo::method<&raftLog::hasNextUnstableEnts, "hasNextUnstableEnts">,
    eo::method<&raftLog::hasNextOrInProgressUnstableEnts, "hasNextOrInProgressUnstableEnts">,
    eo::method<&raftLog::nextCommittedEnts, "nextCommittedEnts">,
    eo::method<&raftLog::hasNextCommittedEnts, "hasNextCommittedEnts">,
    eo::method<&raftLog::maxAppliableIndex, "maxAppliableIndex">,
    eo::method<&raftLog::nextUnstableSnapshot, "nextUnstableSnapshot">,
    eo::method<&raftLog::hasNextUnstableSnapshot, "hasNextUnstableSnapshot">,
    eo::method<&raftLog::hasNextOrInProgressSnapshot, "hasNextOrInProgressSnapshot">,
    eo::method<&raftLog::snapshot, "snapshot">,
    eo::method<&raftLog::firstIndex, "firstIndex">,
    eo::method<&raftLog::lastIndex, "lastIndex">,
    eo::method<&raftLog::commitTo, "commitTo">,
    eo::method<&raftLog::appliedTo, "appliedTo">,
    eo::method<&raftLog::acceptApplying, "acceptApplying">,
    eo::method<&raftLog::stableTo, "stableTo">,
    eo::method<&raftLog::stableSnapTo, "stableSnapTo">,
    eo::method<&raftLog::acceptUnstable, "acceptUnstable">,
    eo::method<&raftLog::lastEntryID, "lastEntryID">,
    eo::method<&raftLog::term, "term">,
    eo::method<&raftLog::entries, "entries">,
    eo::method<&raftLog::allEntries, "allEntries">,
    eo::method<&raftLog::isUpToDate, "isUpToDate">,
    eo::method<&raftLog::matchTerm, "matchTerm">,
    eo::method<&raftLog::maybeCommit, "maybeCommit">,
    eo::method<&raftLog::restore, "restore">,
    eo::method<&raftLog::scan, "scan">,
    eo::method<&raftLog::slice, "slice">,
    eo::method<&raftLog::mustCheckOutOfBounds, "mustCheckOutOfBounds">,
    eo::method<&raftLog::zeroTermOnOutOfBounds, "zeroTermOnOutOfBounds">>;
};

// DefaultLogger is a default implementation of the Logger interface.
struct DefaultLogger {
  static constexpr std::string_view _eo_name = "raft.DefaultLogger";

  ptr<log::Logger> Logger{};
  bool debug{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {}};

  auto operator==(const DefaultLogger&) const -> bool = default;

  static void EnableTimestamps(ptr<DefaultLogger> l);
  static void EnableDebug(ptr<DefaultLogger> l);
  static void Debug(ptr<DefaultLogger> l, slice<any> v);
  static void Debugf(ptr<DefaultLogger> l, std::string format, slice<any> v);
  static void Info(ptr<DefaultLogger> l, slice<any> v);
  static void Infof(ptr<DefaultLogger> l, std::string format, slice<any> v);
  static void Error(ptr<DefaultLogger> l, slice<any> v);
  static void Errorf(ptr<DefaultLogger> l, std::string format, slice<any> v);
  static void Warning(ptr<DefaultLogger> l, slice<any> v);
  static void Warningf(ptr<DefaultLogger> l, std::string format, slice<any> v);
  static void Fatal(ptr<DefaultLogger> l, slice<any> v);
  static void Fatalf(ptr<DefaultLogger> l, std::string format, slice<any> v);
  static void Panic(ptr<DefaultLogger> l, slice<any> v);
  static void Panicf(ptr<DefaultLogger> l, std::string format, slice<any> v);
  static void Fatalln(DefaultLogger _eo_receiver, slice<any> v);
  static auto Flags(DefaultLogger _eo_receiver) -> int64_t;
  static auto Output(DefaultLogger _eo_receiver, int64_t calldepth, std::string s) -> error;
  static void Panicln(DefaultLogger _eo_receiver, slice<any> v);
  static auto Prefix(DefaultLogger _eo_receiver) -> std::string;
  static void Print(DefaultLogger _eo_receiver, slice<any> v);
  static void Printf(DefaultLogger _eo_receiver, std::string format, slice<any> v);
  static void Println(DefaultLogger _eo_receiver, slice<any> v);
  static void SetFlags(DefaultLogger _eo_receiver, int64_t flag);
  static void SetOutput(DefaultLogger _eo_receiver, io::Writer w);
  static void SetPrefix(DefaultLogger _eo_receiver, std::string prefix);
  static auto Writer(DefaultLogger _eo_receiver) -> io::Writer;

  using _eo_methods = eo::methods<eo::method<&DefaultLogger::EnableTimestamps, "EnableTimestamps">,
    eo::method<&DefaultLogger::EnableDebug, "EnableDebug">,
    eo::method<&DefaultLogger::Debug, "Debug">,
    eo::method<&DefaultLogger::Debugf, "Debugf">,
    eo::method<&DefaultLogger::Info, "Info">,
    eo::method<&DefaultLogger::Infof, "Infof">,
    eo::method<&DefaultLogger::Error, "Error">,
    eo::method<&DefaultLogger::Errorf, "Errorf">,
    eo::method<&DefaultLogger::Warning, "Warning">,
    eo::method<&DefaultLogger::Warningf, "Warningf">,
    eo::method<&DefaultLogger::Fatal, "Fatal">,
    eo::method<&DefaultLogger::Fatalf, "Fatalf">,
    eo::method<&DefaultLogger::Panic, "Panic">,
    eo::method<&DefaultLogger::Panicf, "Panicf">,
    eo::method<&DefaultLogger::Fatalln, "Fatalln">,
    eo::method<&DefaultLogger::Flags, "Flags">,
    eo::method<&DefaultLogger::Output, "Output">,
    eo::method<&DefaultLogger::Panicln, "Panicln">,
    eo::method<&DefaultLogger::Prefix, "Prefix">,
    eo::method<&DefaultLogger::Print, "Print">,
    eo::method<&DefaultLogger::Printf, "Printf">,
    eo::method<&DefaultLogger::Println, "Println">,
    eo::method<&DefaultLogger::SetFlags, "SetFlags">,
    eo::method<&DefaultLogger::SetOutput, "SetOutput">,
    eo::method<&DefaultLogger::SetPrefix, "SetPrefix">,
    eo::method<&DefaultLogger::Writer, "Writer">>;
};

struct SnapshotStatus : eo::defined<SnapshotStatus, int64_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "raft.SnapshotStatus";
};

// StateType represents the role of a node in a cluster.
struct StateType : eo::defined<StateType, uint64_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "raft.StateType";

  static auto MarshalJSON(StateType st) -> std::tuple<slice<uint8_t>, error>;
  static auto String(StateType st) -> std::string;

  using _eo_methods =
    eo::methods<eo::method<&StateType::MarshalJSON, "MarshalJSON">, eo::method<&StateType::String, "String">>;
};

// SoftState provides state that is useful for logging and debugging.
// The state is volatile and does not need to be persisted to the WAL.
struct SoftState {
  static constexpr std::string_view _eo_name = "raft.SoftState";

  uint64_t Lead{}; // must use atomic operations to access; keep 64-bit aligned.
  StateType RaftState{};

  auto operator==(const SoftState&) const -> bool = default;

  static auto equal(ptr<SoftState> a, ptr<SoftState> b) -> bool;

  using _eo_methods = eo::methods<eo::method<&SoftState::equal, "equal">>;
};

// Ready encapsulates the entries and messages that are ready to read,
// be saved to stable storage, committed or sent to other peers.
// All fields in Ready are read-only.
struct Ready {
  static constexpr std::string_view _eo_name = "raft.Ready";

  // The current volatile state of a Node.
  // SoftState will be nil if there is no update.
  // It is not required to consume or store SoftState.
  ptr<_eo_package::SoftState> SoftState{};

  // The current state of a Node to be saved to stable storage BEFORE
  // Messages are sent.
  //
  // HardState will be nil if there is no update.
  //
  // If async storage writes are enabled, this field does not need to be acted
  // on immediately. It will be reflected in a MsgStorageAppend message in the
  // Messages slice.
  ptr<pb::HardState> HardState{};

  // ReadStates can be used for node to serve linearizable read requests locally
  // when its applied index is greater than the index in ReadState.
  // Note that the readState will be returned when raft receives msgReadIndex.
  // The returned is only valid for the request that requested to read.
  slice<ReadState> ReadStates{};

  // Entries specifies entries to be saved to stable storage BEFORE
  // Messages are sent.
  //
  // If async storage writes are enabled, this field does not need to be acted
  // on immediately. It will be reflected in a MsgStorageAppend message in the
  // Messages slice.
  slice<ptr<pb::Entry>> Entries{};

  // Snapshot specifies the snapshot to be saved to stable storage.
  //
  // If async storage writes are enabled, this field does not need to be acted
  // on immediately. It will be reflected in a MsgStorageAppend message in the
  // Messages slice.
  ptr<pb::Snapshot> Snapshot{};

  // CommittedEntries specifies entries to be committed to a
  // store/state-machine. These have previously been appended to stable
  // storage.
  //
  // If async storage writes are enabled, this field does not need to be acted
  // on immediately. It will be reflected in a MsgStorageApply message in the
  // Messages slice.
  slice<ptr<pb::Entry>> CommittedEntries{};

  // Messages specifies outbound messages.
  //
  // If async storage writes are not enabled, these messages must be sent
  // AFTER Entries are appended to stable storage.
  //
  // If async storage writes are enabled, these messages can be sent
  // immediately as the messages that have the completion of the async writes
  // as a precondition are attached to the individual MsgStorage{Append,Apply}
  // messages instead.
  //
  // If it contains a MsgSnap message, the application MUST report back to raft
  // when the snapshot has been received or has failed by calling ReportSnapshot.
  slice<ptr<pb::Message>> Messages{};

  // MustSync indicates whether the HardState and Entries must be durably
  // written to disk or if a non-durable write is permissible.
  bool MustSync{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {.embedded = true}, {}, {}, {}, {}, {}, {}};

  auto operator==(const Ready&) const -> bool = default;

  static auto GetCommit(Ready _eo_receiver) -> uint64_t;
  static auto GetTerm(Ready _eo_receiver) -> uint64_t;
  static auto GetVote(Ready _eo_receiver) -> uint64_t;
  static void ProtoMessage(Ready _eo_receiver);
  static auto ProtoReflect(Ready _eo_receiver) -> ::google_golang_org_protobuf_reflect_protoreflect::Message;
  static void Reset(Ready _eo_receiver);
  static auto equal(Ready _eo_receiver, ptr<_eo_package::SoftState> b) -> bool;

  using _eo_methods = eo::methods<eo::method<&Ready::GetCommit, "GetCommit">,
    eo::method<&Ready::GetTerm, "GetTerm">,
    eo::method<&Ready::GetVote, "GetVote">,
    eo::method<&Ready::ProtoMessage, "ProtoMessage">,
    eo::method<&Ready::ProtoReflect, "ProtoReflect">,
    eo::method<&Ready::Reset, "Reset">,
    eo::method<&Ready::equal, "equal">>;
};

// Node represents a node in a raft cluster.
struct Node : interface<Node> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "raft.Node";

  // Tick increments the internal logical clock for the Node by a single tick. Election
  // timeouts and heartbeat timeouts are in units of ticks.
  void Tick() const;
  // Campaign causes the Node to transition to candidate state and start campaigning to become leader.
  auto Campaign(context::Context ctx) const -> func<error>;
  // Propose proposes that data be appended to the log. Note that proposals can be lost without
  // notice, therefore it is user's job to ensure proposal retries.
  auto Propose(context::Context ctx, slice<uint8_t> data) const -> func<error>;
  // ProposeConfChange proposes a configuration change. Like any proposal, the
  // configuration change may be dropped with or without an error being
  // returned. In particular, configuration changes are dropped unless the
  // leader has certainty that there is no prior unapplied configuration
  // change in its log.
  //
  // The method accepts either a pb.ConfChange (deprecated) or pb.ConfChangeV2
  // message. The latter allows arbitrary configuration changes via joint
  // consensus, notably including replacing a voter. Passing a ConfChangeV2
  // message is only allowed if all Nodes participating in the cluster run a
  // version of this library aware of the V2 API. See pb.ConfChangeV2 for
  // usage details and semantics.
  auto ProposeConfChange(context::Context ctx, pb::ConfChangeI cc) const -> func<error>;

  // Step advances the state machine using the given message. ctx.Err() will be returned, if any.
  auto Step(context::Context ctx, ptr<pb::Message> msg) const -> func<error>;

  // Ready returns a channel that returns the current point-in-time state.
  // Users of the Node must call Advance after retrieving the state returned by Ready (unless
  // async storage writes is enabled, in which case it should never be called).
  //
  // NOTE: No committed entries from the next Ready may be applied until all committed entries
  // and snapshots from the previous one have finished.
  auto Ready() const -> chan<_eo_package::Ready>;

  // Advance notifies the Node that the application has saved progress up to the last Ready.
  // It prepares the node to return the next available Ready.
  //
  // The application should generally call Advance after it applies the entries in last Ready.
  //
  // However, as an optimization, the application may call Advance while it is applying the
  // commands. For example. when the last Ready contains a snapshot, the application might take
  // a long time to apply the snapshot data. To continue receiving Ready without blocking raft
  // progress, it can call Advance before finishing applying the last ready.
  //
  // NOTE: Advance must not be called when using AsyncStorageWrites. Response messages from the
  // local append and apply threads take its place.
  auto Advance() const -> func<>;
  // ApplyConfChange applies a config change (previously passed to
  // ProposeConfChange) to the node. This must be called whenever a config
  // change is observed in Ready.CommittedEntries, except when the app decides
  // to reject the configuration change (i.e. treats it as a noop instead), in
  // which case it must not be called.
  //
  // Returns an opaque non-nil ConfState protobuf which must be recorded in
  // snapshots.
  auto ApplyConfChange(pb::ConfChangeI cc) const -> func<ptr<pb::ConfState>>;

  // TransferLeadership attempts to transfer leadership to the given transferee.
  auto TransferLeadership(context::Context ctx, uint64_t lead, uint64_t transferee) const -> func<>;

  // ForgetLeader forgets a follower's current leader, changing it to None. It
  // remains a leaderless follower in the current term, without campaigning.
  //
  // This is useful with PreVote+CheckQuorum, where followers will normally not
  // grant pre-votes if they've heard from the leader in the past election
  // timeout interval. Leaderless followers can grant pre-votes immediately, so
  // if a quorum of followers have strong reason to believe the leader is dead
  // (for example via a side-channel or external failure detector) and forget it
  // then they can elect a new leader immediately, without waiting out the
  // election timeout. They will also revert to normal followers if they hear
  // from the leader again, or transition to candidates on an election timeout.
  //
  // For example, consider a three-node cluster where 1 is the leader and 2+3
  // have just received a heartbeat from it. If 2 and 3 believe the leader has
  // now died (maybe they know that an orchestration system shut down 1's VM),
  // we can instruct 2 to forget the leader and 3 to campaign. 2 will then be
  // able to grant 3's pre-vote and elect 3 as leader immediately (normally 2
  // would reject the vote until an election timeout passes because it has heard
  // from the leader recently). However, 3 can not campaign unilaterally, a
  // quorum have to agree that the leader is dead, which avoids disrupting the
  // leader if individual nodes are wrong about it being dead.
  //
  // This does nothing with ReadOnlyLeaseBased, since it would allow a new
  // leader to be elected without the old leader knowing.
  auto ForgetLeader(context::Context ctx) const -> func<error>;

  // ReadIndex request a read state. The read state will be set in the ready.
  // Read state has a read index. Once the application advances further than the read
  // index, any linearizable read requests issued before the read request can be
  // processed safely. The read state will have the same rctx attached.
  // Note that request can be lost without notice, therefore it is user's job
  // to ensure read index retries.
  auto ReadIndex(context::Context ctx, slice<uint8_t> rctx) const -> func<error>;

  // Status returns the current status of the raft state machine.
  auto Status() const -> func<_eo_package::Status>;
  // ReportUnreachable reports the given node is not reachable for the last send.
  auto ReportUnreachable(uint64_t id) const -> func<>;
  // ReportSnapshot reports the status of the sent snapshot. The id is the raft ID of the follower
  // who is meant to receive the snapshot, and the status is SnapshotFinish or SnapshotFailure.
  // Calling ReportSnapshot with SnapshotFinish is a no-op. But, any failure in applying a
  // snapshot (for e.g., while streaming it from leader to follower), should be reported to the
  // leader with SnapshotFailure. When leader sends a snapshot to a follower, it pauses any raft
  // log probes until the follower can apply the snapshot and advance its state. If the follower
  // can't do that, for e.g., due to a crash, it could end up in a limbo, never getting any
  // updates from the leader. Therefore, it is crucial that the application ensures that any
  // failure in snapshot sending is caught and reported back to the leader; so it can resume raft
  // log probing in the follower.
  auto ReportSnapshot(uint64_t id, SnapshotStatus status) const -> func<>;
  // Stop performs any necessary termination of the Node.
  auto Stop() const -> func<>;

  using _eo_methods = eo::methods<eo::method<&Node::Tick, "Tick">,
    eo::method<&Node::Campaign, "Campaign">,
    eo::method<&Node::Propose, "Propose">,
    eo::method<&Node::ProposeConfChange, "ProposeConfChange">,
    eo::method<&Node::Step, "Step">,
    eo::method<&Node::Ready, "Ready">,
    eo::method<&Node::Advance, "Advance">,
    eo::method<&Node::ApplyConfChange, "ApplyConfChange">,
    eo::method<&Node::TransferLeadership, "TransferLeadership">,
    eo::method<&Node::ForgetLeader, "ForgetLeader">,
    eo::method<&Node::ReadIndex, "ReadIndex">,
    eo::method<&Node::Status, "Status">,
    eo::method<&Node::ReportUnreachable, "ReportUnreachable">,
    eo::method<&Node::ReportSnapshot, "ReportSnapshot">,
    eo::method<&Node::Stop, "Stop">>;
};

struct Peer {
  static constexpr std::string_view _eo_name = "raft.Peer";

  uint64_t ID{};
  slice<uint8_t> Context{};

  auto operator==(const Peer&) const -> bool = default;
};

struct msgWithResult {
  static constexpr std::string_view _eo_name = "raft.msgWithResult";

  ptr<pb::Message> m{};
  chan<error> result{};

  auto operator==(const msgWithResult&) const -> bool = default;
};

// node is the canonical implementation of the Node interface
struct node {
  static constexpr std::string_view _eo_name = "raft.node";

  chan<msgWithResult> propc{};
  chan<ptr<pb::Message>> recvc{};
  chan<ptr<pb::ConfChangeV2>> confc{};
  chan<ptr<pb::ConfState>> confstatec{};
  chan<_eo_package::Ready> readyc{};
  chan<empty_struct> advancec{};
  chan<empty_struct> tickc{};
  chan<empty_struct> done{};
  chan<empty_struct> stop{};
  chan<chan<_eo_package::Status>> status{};

  ptr<RawNode> rn{};

  auto operator==(const node&) const -> bool = default;

  static auto Stop(ptr<node> n) -> func<>;
  static auto run(ptr<node> n) -> func<>;
  // Tick increments the internal logical clock for this Node. Election timeouts
  // and heartbeat timeouts are in units of ticks.
  static void Tick(ptr<node> n);
  static auto Campaign(ptr<node> n, context::Context ctx) -> func<error>;
  static auto Propose(ptr<node> n, context::Context ctx, slice<uint8_t> data) -> func<error>;
  static auto Step(ptr<node> n, context::Context ctx, ptr<pb::Message> m) -> func<error>;
  static auto ProposeConfChange(ptr<node> n, context::Context ctx, pb::ConfChangeI cc) -> func<error>;
  static auto step(ptr<node> n, context::Context ctx, ptr<pb::Message> m) -> func<error>;
  static auto stepWait(ptr<node> n, context::Context ctx, ptr<pb::Message> m) -> func<error>;
  // Step advances the state machine using msgs. The ctx.Err() will be returned,
  // if any.
  static auto stepWithWaitOption(ptr<node> n, context::Context ctx, ptr<pb::Message> m, bool wait) -> func<error>;
  static auto Ready(ptr<node> n) -> chan<_eo_package::Ready>;
  static auto Advance(ptr<node> n) -> func<>;
  static auto ApplyConfChange(ptr<node> n, pb::ConfChangeI cc) -> func<ptr<pb::ConfState>>;
  static auto Status(ptr<node> n) -> func<_eo_package::Status>;
  static auto ReportUnreachable(ptr<node> n, uint64_t id) -> func<>;
  static auto ReportSnapshot(ptr<node> n, uint64_t id, SnapshotStatus status) -> func<>;
  static auto TransferLeadership(ptr<node> n, context::Context ctx, uint64_t lead, uint64_t transferee) -> func<>;
  static auto ForgetLeader(ptr<node> n, context::Context ctx) -> func<error>;
  static auto ReadIndex(ptr<node> n, context::Context ctx, slice<uint8_t> rctx) -> func<error>;

  using _eo_methods = eo::methods<eo::method<&node::Stop, "Stop">,
    eo::method<&node::run, "run">,
    eo::method<&node::Tick, "Tick">,
    eo::method<&node::Campaign, "Campaign">,
    eo::method<&node::Propose, "Propose">,
    eo::method<&node::Step, "Step">,
    eo::method<&node::ProposeConfChange, "ProposeConfChange">,
    eo::method<&node::step, "step">,
    eo::method<&node::stepWait, "stepWait">,
    eo::method<&node::stepWithWaitOption, "stepWithWaitOption">,
    eo::method<&node::Ready, "Ready">,
    eo::method<&node::Advance, "Advance">,
    eo::method<&node::ApplyConfChange, "ApplyConfChange">,
    eo::method<&node::Status, "Status">,
    eo::method<&node::ReportUnreachable, "ReportUnreachable">,
    eo::method<&node::ReportSnapshot, "ReportSnapshot">,
    eo::method<&node::TransferLeadership, "TransferLeadership">,
    eo::method<&node::ForgetLeader, "ForgetLeader">,
    eo::method<&node::ReadIndex, "ReadIndex">>;
};

struct ReadOnlyOption : eo::defined<ReadOnlyOption, int64_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "raft.ReadOnlyOption";
};

// lockedRand is a small wrapper around rand.Rand to provide
// synchronization among multiple raft groups. Only the methods needed
// by the code are exposed (e.g. Intn).
struct lockedRand {
  static constexpr std::string_view _eo_name = "raft.lockedRand";

  sync::Mutex mu{};

  auto operator==(const lockedRand&) const -> bool = default;

  static auto Intn(ptr<lockedRand> r, int64_t n) -> int64_t;

  using _eo_methods = eo::methods<eo::method<&lockedRand::Intn, "Intn">>;
};

// CampaignType represents the type of campaigning
// the reason we use the type of string instead of uint64
// is because it's simpler to compare and fill in raft entries
struct CampaignType : eo::defined<CampaignType, std::string> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "raft.CampaignType";
};

struct TraceLogger : interface<TraceLogger> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "raft.TraceLogger";

  using _eo_methods = eo::methods<>;
};

// Config contains the parameters to start a raft.
struct Config {
  static constexpr std::string_view _eo_name = "raft.Config";

  // ID is the identity of the local raft. ID cannot be 0.
  uint64_t ID{};

  // ElectionTick is the number of Node.Tick invocations that must pass between
  // elections. That is, if a follower does not receive any message from the
  // leader of current term before ElectionTick has elapsed, it will become
  // candidate and start an election. ElectionTick must be greater than
  // HeartbeatTick. We suggest ElectionTick = 10 * HeartbeatTick to avoid
  // unnecessary leader switching.
  int64_t ElectionTick{};
  // HeartbeatTick is the number of Node.Tick invocations that must pass between
  // heartbeats. That is, a leader sends heartbeat messages to maintain its
  // leadership every HeartbeatTick ticks.
  int64_t HeartbeatTick{};

  // Storage is the storage for raft. raft generates entries and states to be
  // stored in storage. raft reads the persisted entries and states out of
  // Storage when it needs. raft reads out the previous state and configuration
  // out of storage when restarting.
  _eo_package::Storage Storage{};
  // Applied is the last applied index. It should only be set when restarting
  // raft. raft will not return entries to the application smaller or equal to
  // Applied. If Applied is unset when restarting, raft might return previous
  // applied entries. This is a very application dependent configuration.
  uint64_t Applied{};

  // AsyncStorageWrites configures the raft node to write to its local storage
  // (raft log and state machine) using a request/response message passing
  // interface instead of the default Ready/Advance function call interface.
  // Local storage messages can be pipelined and processed asynchronously
  // (with respect to Ready iteration), facilitating reduced interference
  // between Raft proposals and increased batching of log appends and state
  // machine application. As a result, use of asynchronous storage writes can
  // reduce end-to-end commit latency and increase maximum throughput.
  //
  // When true, the Ready.Message slice will include MsgStorageAppend and
  // MsgStorageApply messages. The messages will target a LocalAppendThread
  // and a LocalApplyThread, respectively. Messages to the same target must be
  // reliably processed in order. In other words, they can't be dropped (like
  // messages over the network) and those targeted at the same thread can't be
  // reordered. Messages to different targets can be processed in any order.
  //
  // MsgStorageAppend carries Raft log entries to append, election votes /
  // term changes / updated commit indexes to persist, and snapshots to apply.
  // All writes performed in service of a MsgStorageAppend must be durable
  // before response messages are delivered. However, if the MsgStorageAppend
  // carries no response messages, durability is not required. The message
  // assumes the role of the Entries, HardState, and Snapshot fields in Ready.
  //
  // MsgStorageApply carries committed entries to apply. Writes performed in
  // service of a MsgStorageApply need not be durable before response messages
  // are delivered. The message assumes the role of the CommittedEntries field
  // in Ready.
  //
  // Local messages each carry one or more response messages which should be
  // delivered after the corresponding storage write has been completed. These
  // responses may target the same node or may target other nodes. The storage
  // threads are not responsible for understanding the response messages, only
  // for delivering them to the correct target after performing the storage
  // write.
  bool AsyncStorageWrites{};

  // MaxSizePerMsg limits the max byte size of each append message. Smaller
  // value lowers the raft recovery cost(initial probing and message lost
  // during normal operation). On the other side, it might affect the
  // throughput during normal replication. Note: math.MaxUint64 for unlimited,
  // 0 for at most one entry per message.
  uint64_t MaxSizePerMsg{};
  // MaxCommittedSizePerReady limits the size of the committed entries which
  // can be applying at the same time.
  //
  // Despite its name (preserved for compatibility), this quota applies across
  // Ready structs to encompass all outstanding entries in unacknowledged
  // MsgStorageApply messages when AsyncStorageWrites is enabled.
  uint64_t MaxCommittedSizePerReady{};
  // MaxUncommittedEntriesSize limits the aggregate byte size of the
  // uncommitted entries that may be appended to a leader's log. Once this
  // limit is exceeded, proposals will begin to return ErrProposalDropped
  // errors. Note: 0 for no limit.
  uint64_t MaxUncommittedEntriesSize{};
  // MaxInflightMsgs limits the max number of in-flight append messages during
  // optimistic replication phase. The application transportation layer usually
  // has its own sending buffer over TCP/UDP. Setting MaxInflightMsgs to avoid
  // overflowing that sending buffer. TODO (xiangli): feedback to application to
  // limit the proposal rate?
  int64_t MaxInflightMsgs{};
  // MaxInflightBytes limits the number of in-flight bytes in append messages.
  // Complements MaxInflightMsgs. Ignored if zero.
  //
  // This effectively bounds the bandwidth-delay product. Note that especially
  // in high-latency deployments setting this too low can lead to a dramatic
  // reduction in throughput. For example, with a peer that has a round-trip
  // latency of 100ms to the leader and this setting is set to 1 MB, there is a
  // throughput limit of 10 MB/s for this group. With RTT of 400ms, this drops
  // to 2.5 MB/s. See Little's law to understand the maths behind.
  uint64_t MaxInflightBytes{};

  // CheckQuorum specifies if the leader should check quorum activity. Leader
  // steps down when quorum is not active for an electionTimeout.
  bool CheckQuorum{};

  // PreVote enables the Pre-Vote algorithm described in raft thesis section
  // 9.6. This prevents disruption when a node that has been partitioned away
  // rejoins the cluster.
  bool PreVote{};

  // ReadOnlyOption specifies how the read only request is processed.
  //
  // ReadOnlySafe guarantees the linearizability of the read only request by
  // communicating with the quorum. It is the default and suggested option.
  //
  // ReadOnlyLeaseBased ensures linearizability of the read only request by
  // relying on the leader lease. It can be affected by clock drift.
  // If the clock drift is unbounded, leader might keep the lease longer than it
  // should (clock can move backward/pause without any bound). ReadIndex is not safe
  // in that case.
  // CheckQuorum MUST be enabled if ReadOnlyOption is ReadOnlyLeaseBased.
  _eo_package::ReadOnlyOption ReadOnlyOption{};

  // Logger is the logger used for raft log. For multinode which can host
  // multiple raft group, each raft group can have its own logger
  _eo_package::Logger Logger{};

  // DisableProposalForwarding set to true means that followers will drop
  // proposals, rather than forwarding them to the leader. One use case for
  // this feature would be in a situation where the Raft leader is used to
  // compute the data of a proposal, for example, adding a timestamp from a
  // hybrid logical clock to data in a monotonically increasing way. Forwarding
  // should be disabled to prevent a follower with an inaccurate hybrid
  // logical clock from assigning the timestamp and then forwarding the data
  // to the leader.
  bool DisableProposalForwarding{};

  // DisableConfChangeValidation turns off propose-time verification of
  // configuration changes against the currently active configuration of the
  // raft instance. These checks are generally sensible (cannot leave a joint
  // config unless in a joint config, et cetera) but they have false positives
  // because the active configuration may not be the most recent
  // configuration. This is because configurations are activated during log
  // application, and even the leader can trail log application by an
  // unbounded number of entries.
  // Symmetrically, the mechanism has false negatives - because the check may
  // not run against the "actual" config that will be the predecessor of the
  // newly proposed one, the check may pass but the new config may be invalid
  // when it is being applied. In other words, the checks are best-effort.
  //
  // Users should *not* use this option unless they have a reliable mechanism
  // (above raft) that serializes and verifies configuration changes. If an
  // invalid configuration change enters the log and gets applied, a panic
  // will result.
  //
  // This option may be removed once false positives are no longer possible.
  // See: https://github.com/etcd-io/raft/issues/80
  bool DisableConfChangeValidation{};

  // StepDownOnRemoval makes the leader step down when it is removed from the
  // group or demoted to a learner.
  //
  // This behavior will become unconditional in the future. See:
  // https://github.com/etcd-io/raft/issues/83
  bool StepDownOnRemoval{};

  // raft state tracer
  _eo_package::TraceLogger TraceLogger{};

  auto operator==(const Config&) const -> bool = default;

  static auto validate(ptr<Config> c) -> error;

  using _eo_methods = eo::methods<eo::method<&Config::validate, "validate">>;
};

// entryPayloadSize represents the size of one or more entries' payloads.
// Notably, it does not depend on its Index or Term. Entries with empty
// payloads, like those proposed after a leadership change, are considered
// to be zero size.
struct entryPayloadSize : eo::defined<entryPayloadSize, uint64_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "raft.entryPayloadSize";
};

struct stepFunc : eo::defined<stepFunc, fn<func<error>(ptr<raft>, ptr<pb::Message>)>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "raft.stepFunc";
};

struct raft {
  static constexpr std::string_view _eo_name = "raft.raft";

  uint64_t id{};

  uint64_t Term{};
  uint64_t Vote{};

  slice<ReadState> readStates{};

  // the log
  ptr<_eo_package::raftLog> raftLog{};

  entryEncodingSize maxMsgSize{};
  entryPayloadSize maxUncommittedSize{};

  tracker::ProgressTracker trk{};

  StateType state{};

  // isLearner is true if the local raft node is a learner.
  bool isLearner{};

  // msgs contains the list of messages that should be sent out immediately to
  // other nodes.
  //
  // Messages in this list must target other nodes.
  slice<ptr<pb::Message>> msgs{};
  // msgsAfterAppend contains the list of messages that should be sent after
  // the accumulated unstable state (e.g. term, vote, []entry, and snapshot)
  // has been persisted to durable storage. This includes waiting for any
  // unstable state that is already in the process of being persisted (i.e.
  // has already been handed out in a prior Ready struct) to complete.
  //
  // Messages in this list may target other nodes or may target this node.
  //
  // Messages in this list have the type MsgAppResp, MsgVoteResp, or
  // MsgPreVoteResp. See the comment in raft.send for details.
  slice<ptr<pb::Message>> msgsAfterAppend{};

  // the leader id
  uint64_t lead{};
  // leadTransferee is id of the leader transfer target when its value is not zero.
  // Follow the procedure defined in raft thesis 3.10.
  uint64_t leadTransferee{};
  // Only one conf change may be pending (in the log, but not yet
  // applied) at a time. This is enforced via pendingConfIndex, which
  // is set to a value >= the log index of the latest pending
  // configuration change (if any). Config changes are only allowed to
  // be proposed if the leader's applied index is greater than this
  // value.
  uint64_t pendingConfIndex{};
  // disableConfChangeValidation is Config.DisableConfChangeValidation,
  // see there for details.
  bool disableConfChangeValidation{};
  // an estimate of the size of the uncommitted tail of the Raft log. Used to
  // prevent unbounded log growth. Only maintained by the leader. Reset on
  // term changes.
  entryPayloadSize uncommittedSize{};

  ptr<_eo_package::readOnly> readOnly{};

  // number of ticks since it reached last electionTimeout when it is leader
  // or candidate.
  // number of ticks since it reached last electionTimeout or received a
  // valid message from current leader when it is a follower.
  int64_t electionElapsed{};

  // number of ticks since it reached last heartbeatTimeout.
  // only leader keeps heartbeatElapsed.
  int64_t heartbeatElapsed{};

  bool checkQuorum{};
  bool preVote{};

  int64_t heartbeatTimeout{};
  int64_t electionTimeout{};
  // randomizedElectionTimeout is a random number between
  // [electiontimeout, 2 * electiontimeout - 1]. It gets reset
  // when raft changes its state to follower or candidate.
  int64_t randomizedElectionTimeout{};
  bool disableProposalForwarding{};
  bool stepDownOnRemoval{};

  fn<func<>()> tick{};
  stepFunc step{};

  _eo_package::Logger logger{};

  // pendingReadIndexMessages is used to store messages of type MsgReadIndex
  // that can't be answered as new leader didn't committed any log in
  // current term. Those will be handled as fast as first log is committed in
  // current term.
  slice<ptr<pb::Message>> pendingReadIndexMessages{};

  _eo_package::TraceLogger traceLogger{};

  auto operator==(const raft&) const -> bool = default;

  static auto hasLeader(ptr<raft> r) -> bool;
  static auto softState(ptr<raft> r) -> SoftState;
  static auto hardState(ptr<raft> r) -> ptr<pb::HardState>;
  // send schedules persisting state to a stable storage and AFTER that
  // sending the message (as part of next Ready message processing).
  static void send(ptr<raft> r, ptr<pb::Message> m);
  // sendAppend sends an append RPC with new entries (if any) and the
  // current commit index to the given peer.
  static auto sendAppend(ptr<raft> r, uint64_t to) -> func<>;
  // maybeSendAppend sends an append RPC with new entries to the given peer,
  // if necessary. Returns true if a message was sent. The sendIfEmpty
  // argument controls whether messages with no entries will be sent
  // ("empty" messages are useful to convey updated Commit indexes, but
  // are undesirable when we're sending multiple messages in a batch).
  //
  // TODO(pav-kv): make invocation of maybeSendAppend stateless. The Progress
  // struct contains all the state necessary for deciding whether to send a
  // message.
  static auto maybeSendAppend(ptr<raft> r, uint64_t to, bool sendIfEmpty) -> func<bool>;
  // maybeSendSnapshot fetches a snapshot from Storage, and sends it to the given
  // node. Returns true iff the snapshot message has been emitted successfully.
  static auto maybeSendSnapshot(ptr<raft> r, uint64_t to, ptr<tracker::Progress> pr) -> func<bool>;
  // sendHeartbeat sends a heartbeat RPC to the given peer.
  static void sendHeartbeat(ptr<raft> r, uint64_t to, slice<uint8_t> ctx);
  // bcastAppend sends RPC, with entries to all peers that are not up-to-date
  // according to the progress recorded in r.trk.
  static auto bcastAppend(ptr<raft> r) -> func<>;
  // bcastHeartbeat sends RPC, without entries to all the peers.
  static auto bcastHeartbeat(ptr<raft> r) -> func<>;
  static auto bcastHeartbeatWithCtx(ptr<raft> r, slice<uint8_t> ctx) -> func<>;
  static auto appliedTo(ptr<raft> r, uint64_t index, entryEncodingSize size) -> func<>;
  static auto appliedSnap(ptr<raft> r, ptr<pb::Snapshot> snap) -> func<>;
  // maybeCommit attempts to advance the commit index. Returns true if the commit
  // index changed (in which case the caller should call r.bcastAppend). This can
  // only be called in StateLeader.
  static auto maybeCommit(ptr<raft> r) -> func<bool>;
  static auto reset(ptr<raft> r, uint64_t term) -> func<>;
  static auto appendEntry(ptr<raft> r, slice<ptr<pb::Entry>> es) -> func<bool>;
  // tickElection is run by followers and candidates after r.electionTimeout.
  static auto tickElection(ptr<raft> r) -> func<>;
  // tickHeartbeat is run by leaders to send a MsgBeat after r.heartbeatTimeout.
  static auto tickHeartbeat(ptr<raft> r) -> func<>;
  static auto becomeFollower(ptr<raft> r, uint64_t term, uint64_t lead) -> func<>;
  static auto becomeCandidate(ptr<raft> r) -> func<>;
  static void becomePreCandidate(ptr<raft> r);
  static auto becomeLeader(ptr<raft> r) -> func<>;
  static auto hup(ptr<raft> r, CampaignType t) -> func<>;
  static auto hasUnappliedConfChanges(ptr<raft> r) -> func<bool>;
  // campaign transitions the raft instance to candidate state. This must only be
  // called after verifying that this is a legitimate transition.
  static auto campaign(ptr<raft> r, CampaignType t) -> func<>;
  static auto poll(
    ptr<raft> r, uint64_t id, pb::MessageType t, bool v) -> std::tuple<int64_t, int64_t, quorum::VoteResult>;
  static auto Step(ptr<raft> r, ptr<pb::Message> m) -> func<error>;
  static auto handleAppendEntries(ptr<raft> r, ptr<pb::Message> m) -> func<>;
  static auto handleHeartbeat(ptr<raft> r, ptr<pb::Message> m) -> func<>;
  static auto handleSnapshot(ptr<raft> r, ptr<pb::Message> m) -> func<>;
  // restore recovers the state machine from a snapshot. It restores the log and the
  // configuration of state machine. If this method returns false, the snapshot was
  // ignored, either because it was obsolete or because of an error.
  static auto restore(ptr<raft> r, ptr<pb::Snapshot> s) -> func<bool>;
  // promotable indicates whether state machine can be promoted to leader,
  // which is true when its own id is in progress list.
  static auto promotable(ptr<raft> r) -> bool;
  static auto applyConfChange(ptr<raft> r, ptr<pb::ConfChangeV2> cc) -> func<ptr<pb::ConfState>>;
  // switchToConfig reconfigures this node to use the provided configuration. It
  // updates the in-memory state and, when necessary, carries out additional
  // actions such as reacting to the removal of nodes or changed quorum
  // requirements.
  //
  // The inputs usually result from restoring a ConfState or applying a ConfChange.
  static auto switchToConfig(ptr<raft> r, tracker::Config cfg, tracker::ProgressMap trk) -> func<ptr<pb::ConfState>>;
  static auto loadState(ptr<raft> r, ptr<pb::HardState> state) -> func<>;
  // pastElectionTimeout returns true if r.electionElapsed is greater
  // than or equal to the randomized election timeout in
  // [electiontimeout, 2 * electiontimeout - 1].
  static auto pastElectionTimeout(ptr<raft> r) -> bool;
  static void resetRandomizedElectionTimeout(ptr<raft> r);
  static void sendTimeoutNow(ptr<raft> r, uint64_t to);
  static void abortLeaderTransfer(ptr<raft> r);
  // committedEntryInCurrentTerm return true if the peer has committed an entry in its term.
  static auto committedEntryInCurrentTerm(ptr<raft> r) -> func<bool>;
  // responseToReadIndexReq constructs a response for `req`. If `req` comes from the peer
  // itself, a blank value will be returned.
  static auto responseToReadIndexReq(ptr<raft> r, ptr<pb::Message> req, uint64_t readIndex) -> ptr<pb::Message>;
  // increaseUncommittedSize computes the size of the proposed entries and
  // determines whether they would push leader over its maxUncommittedSize limit.
  // If the new entries would exceed the limit, the method returns false. If not,
  // the increase in uncommitted entry size is recorded and the method returns
  // true.
  //
  // Empty payloads are never refused. This is used both for appending an empty
  // entry at a new leader's term, as well as leaving a joint configuration.
  static auto increaseUncommittedSize(ptr<raft> r, slice<ptr<pb::Entry>> ents) -> bool;
  // reduceUncommittedSize accounts for the newly committed entries by decreasing
  // the uncommitted entry size limit.
  static void reduceUncommittedSize(ptr<raft> r, entryPayloadSize s);

#ifdef RAFT_TESTING
  // raft_test.go declares these methods of raft, so they are declared and defined only when the
  // package is built with its tests, as go test builds it (see raft_testing in tests).
  static auto readMessages(ptr<raft> r) -> func<slice<ptr<pb::Message>>>;
  static auto advanceMessagesAfterAppend(ptr<raft> r) -> func<>;
  static auto takeMessagesAfterAppend(ptr<raft> r) -> slice<ptr<pb::Message>>;
  static auto stepOrSend(ptr<raft> r, slice<ptr<pb::Message>> msgs) -> func<error>;
#endif

  using _eo_methods = eo::methods<eo::method<&raft::hasLeader, "hasLeader">,
    eo::method<&raft::softState, "softState">,
    eo::method<&raft::hardState, "hardState">,
    eo::method<&raft::send, "send">,
    eo::method<&raft::sendAppend, "sendAppend">,
    eo::method<&raft::maybeSendAppend, "maybeSendAppend">,
    eo::method<&raft::maybeSendSnapshot, "maybeSendSnapshot">,
    eo::method<&raft::sendHeartbeat, "sendHeartbeat">,
    eo::method<&raft::bcastAppend, "bcastAppend">,
    eo::method<&raft::bcastHeartbeat, "bcastHeartbeat">,
    eo::method<&raft::bcastHeartbeatWithCtx, "bcastHeartbeatWithCtx">,
    eo::method<&raft::appliedTo, "appliedTo">,
    eo::method<&raft::appliedSnap, "appliedSnap">,
    eo::method<&raft::maybeCommit, "maybeCommit">,
    eo::method<&raft::reset, "reset">,
    eo::method<&raft::appendEntry, "appendEntry">,
    eo::method<&raft::tickElection, "tickElection">,
    eo::method<&raft::tickHeartbeat, "tickHeartbeat">,
    eo::method<&raft::becomeFollower, "becomeFollower">,
    eo::method<&raft::becomeCandidate, "becomeCandidate">,
    eo::method<&raft::becomePreCandidate, "becomePreCandidate">,
    eo::method<&raft::becomeLeader, "becomeLeader">,
    eo::method<&raft::hup, "hup">,
    eo::method<&raft::hasUnappliedConfChanges, "hasUnappliedConfChanges">,
    eo::method<&raft::campaign, "campaign">,
    eo::method<&raft::poll, "poll">,
    eo::method<&raft::Step, "Step">,
    eo::method<&raft::handleAppendEntries, "handleAppendEntries">,
    eo::method<&raft::handleHeartbeat, "handleHeartbeat">,
    eo::method<&raft::handleSnapshot, "handleSnapshot">,
    eo::method<&raft::restore, "restore">,
    eo::method<&raft::promotable, "promotable">,
    eo::method<&raft::applyConfChange, "applyConfChange">,
    eo::method<&raft::switchToConfig, "switchToConfig">,
    eo::method<&raft::loadState, "loadState">,
    eo::method<&raft::pastElectionTimeout, "pastElectionTimeout">,
    eo::method<&raft::resetRandomizedElectionTimeout, "resetRandomizedElectionTimeout">,
    eo::method<&raft::sendTimeoutNow, "sendTimeoutNow">,
    eo::method<&raft::abortLeaderTransfer, "abortLeaderTransfer">,
    eo::method<&raft::committedEntryInCurrentTerm, "committedEntryInCurrentTerm">,
    eo::method<&raft::responseToReadIndexReq, "responseToReadIndexReq">,
    eo::method<&raft::increaseUncommittedSize, "increaseUncommittedSize">,
    eo::method<&raft::reduceUncommittedSize, "reduceUncommittedSize">
#ifdef RAFT_TESTING
    ,
    eo::method<&raft::readMessages, "readMessages">,
    eo::method<&raft::advanceMessagesAfterAppend, "advanceMessagesAfterAppend">,
    eo::method<&raft::takeMessagesAfterAppend, "takeMessagesAfterAppend">,
    eo::method<&raft::stepOrSend, "stepOrSend">
#endif
    >;
};

// RawNode is a thread-unsafe Node.
// The methods of this struct correspond to the methods of Node and are described
// more fully there.
struct RawNode {
  static constexpr std::string_view _eo_name = "raft.RawNode";

  ptr<_eo_package::raft> raft{};
  bool asyncStorageWrites{};

  // Mutable fields.
  ptr<SoftState> prevSoftSt{};
  ptr<pb::HardState> prevHardSt{};
  slice<ptr<pb::Message>> stepsOnAdvance{};

  auto operator==(const RawNode&) const -> bool = default;

  // Tick advances the internal logical clock by a single tick.
  static auto Tick(ptr<RawNode> rn) -> func<>;
  // TickQuiesced advances the internal logical clock by a single tick without
  // performing any other state machine processing. It allows the caller to avoid
  // periodic heartbeats and elections when all of the peers in a Raft group are
  // known to be at the same state. Expected usage is to periodically invoke Tick
  // or TickQuiesced depending on whether the group is "active" or "quiesced".
  //
  // WARNING: Be very careful about using this method as it subverts the Raft
  // state machine. You should probably be using Tick instead.
  //
  // DEPRECATED: This method will be removed in a future release.
  static void TickQuiesced(ptr<RawNode> rn);
  // Campaign causes this RawNode to transition to candidate state.
  static auto Campaign(ptr<RawNode> rn) -> func<error>;
  // Propose proposes data be appended to the raft log.
  static auto Propose(ptr<RawNode> rn, slice<uint8_t> data) -> func<error>;
  // ProposeConfChange proposes a config change. See (Node).ProposeConfChange for
  // details.
  static auto ProposeConfChange(ptr<RawNode> rn, pb::ConfChangeI cc) -> func<error>;
  // ApplyConfChange applies a config change to the local node. The app must call
  // this when it applies a configuration change, except when it decides to reject
  // the configuration change, in which case no call must take place.
  static auto ApplyConfChange(ptr<RawNode> rn, pb::ConfChangeI cc) -> func<ptr<pb::ConfState>>;
  // Step advances the state machine using the given message.
  static auto Step(ptr<RawNode> rn, ptr<pb::Message> m) -> func<error>;
  // Ready returns the outstanding work that the application needs to handle. This
  // includes appending and applying entries or a snapshot, updating the HardState,
  // and sending messages. The returned Ready() *must* be handled and subsequently
  // passed back via Advance().
  static auto Ready(ptr<RawNode> rn) -> func<_eo_package::Ready>;
  // readyWithoutAccept returns a Ready. This is a read-only operation, i.e. there
  // is no obligation that the Ready must be handled.
  static auto readyWithoutAccept(ptr<RawNode> rn) -> func<_eo_package::Ready>;
  // acceptReady is called when the consumer of the RawNode has decided to go
  // ahead and handle a Ready. Nothing must alter the state of the RawNode between
  // this call and the prior call to Ready().
  static auto acceptReady(ptr<RawNode> rn, _eo_package::Ready rd) -> func<>;
  // The caller owns rd for the full co_await expression.
  static auto acceptReadyBorrowed(ptr<RawNode> rn, const _eo_package::Ready& rd) -> func<>;
  // applyUnstableEntries returns whether entries are allowed to be applied once
  // they are known to be committed but before they have been written locally to
  // stable storage.
  static auto applyUnstableEntries(ptr<RawNode> rn) -> bool;
  // HasReady called when RawNode user need to check if any Ready pending.
  static auto HasReady(ptr<RawNode> rn) -> bool;
  // Advance notifies the RawNode that the application has applied and saved progress in the
  // last Ready results.
  //
  // NOTE: Advance must not be called when using AsyncStorageWrites. Response messages from
  // the local append and apply threads take its place.
  static auto Advance(ptr<RawNode> rn, const _eo_package::Ready&) -> func<>;
  static auto advanceMethod(ptr<RawNode> rn, _eo_package::Ready rd) -> func<>;
  // Status returns the current status of the given group. This allocates, see
  // BasicStatus and WithProgress for allocation-friendlier choices.
  static auto Status(ptr<RawNode> rn) -> func<_eo_package::Status>;
  // BasicStatus returns a BasicStatus. Notably this does not contain the
  // Progress map; see WithProgress for an allocation-free way to inspect it.
  static auto BasicStatus(ptr<RawNode> rn) -> _eo_package::BasicStatus;
  // WithProgress is a helper to introspect the Progress for this node and its
  // peers.
  static auto WithProgress(ptr<RawNode> rn, fn<void(uint64_t, ProgressType, tracker::Progress)> visitor) -> func<>;
  // ReportUnreachable reports the given node is not reachable for the last send.
  static auto ReportUnreachable(ptr<RawNode> rn, uint64_t id) -> func<>;
  // ReportSnapshot reports the status of the sent snapshot.
  static auto ReportSnapshot(ptr<RawNode> rn, uint64_t id, SnapshotStatus status) -> func<>;
  // TransferLeader tries to transfer leadership to the given transferee.
  static auto TransferLeader(ptr<RawNode> rn, uint64_t transferee) -> func<>;
  // ForgetLeader forgets a follower's current leader, changing it to None.
  // See (Node).ForgetLeader for details.
  static auto ForgetLeader(ptr<RawNode> rn) -> func<error>;
  // ReadIndex requests a read state. The read state will be set in ready.
  // Read State has a read index. Once the application advances further than the read
  // index, any linearizable read requests issued before the read request can be
  // processed safely. The read state will have the same rctx attached.
  static auto ReadIndex(ptr<RawNode> rn, slice<uint8_t> rctx) -> func<>;
  // Bootstrap initializes the RawNode for first use by appending configuration
  // changes for the supplied peers. This method returns an error if the Storage
  // is nonempty.
  //
  // It is recommended that instead of calling this method, applications bootstrap
  // their state manually by setting up a Storage that has a first index > 1 and
  // which stores the desired ConfState as its InitialState.
  static auto Bootstrap(ptr<RawNode> rn, slice<Peer> peers) -> func<error>;

  using _eo_methods = eo::methods<eo::method<&RawNode::Bootstrap, "Bootstrap">,
    eo::method<&RawNode::Tick, "Tick">,
    eo::method<&RawNode::TickQuiesced, "TickQuiesced">,
    eo::method<&RawNode::Campaign, "Campaign">,
    eo::method<&RawNode::Propose, "Propose">,
    eo::method<&RawNode::ProposeConfChange, "ProposeConfChange">,
    eo::method<&RawNode::ApplyConfChange, "ApplyConfChange">,
    eo::method<&RawNode::Step, "Step">,
    eo::method<&RawNode::Ready, "Ready">,
    eo::method<&RawNode::readyWithoutAccept, "readyWithoutAccept">,
    eo::method<&RawNode::acceptReady, "acceptReady">,
    eo::method<&RawNode::applyUnstableEntries, "applyUnstableEntries">,
    eo::method<&RawNode::HasReady, "HasReady">,
    eo::method<&RawNode::advanceMethod, "Advance">,
    eo::method<&RawNode::Status, "Status">,
    eo::method<&RawNode::BasicStatus, "BasicStatus">,
    eo::method<&RawNode::WithProgress, "WithProgress">,
    eo::method<&RawNode::ReportUnreachable, "ReportUnreachable">,
    eo::method<&RawNode::ReportSnapshot, "ReportSnapshot">,
    eo::method<&RawNode::TransferLeader, "TransferLeader">,
    eo::method<&RawNode::ForgetLeader, "ForgetLeader">,
    eo::method<&RawNode::ReadIndex, "ReadIndex">>;
};

// ProgressType indicates the type of replica a Progress corresponds to.
struct ProgressType : eo::defined<ProgressType, uint8_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "raft.ProgressType";
};

// ReadState provides state for read only query.
// It's caller's responsibility to call ReadIndex first before getting
// this state from ready, it's also caller's duty to differentiate if this
// state is what it requests through RequestCtx, eg. given a unique id as
// RequestCtx
struct ReadState {
  static constexpr std::string_view _eo_name = "raft.ReadState";

  uint64_t Index{};
  slice<uint8_t> RequestCtx{};

  auto operator==(const ReadState&) const -> bool = default;
};

struct readIndexRequest {
  static constexpr std::string_view _eo_name = "raft.readIndexRequest";

  ptr<pb::Message> req{};
  uint64_t index{};

  auto operator==(const readIndexRequest&) const -> bool = default;
};

struct readOnly {
  static constexpr std::string_view _eo_name = "raft.readOnly";

  ReadOnlyOption option{};
  map<uint64_t, uint64_t> acks{};

  slice<ptr<readIndexRequest>> unconfirmedReads{};
  // Number of readIndexRequests that were confirmed in the past by this
  // readOnly, which were removed from the beginning of `unconfirmedReads`.
  uint64_t confirmedReads{};

  auto operator==(const readOnly&) const -> bool = default;

  // addRequest adds a read only request into the `readOnly`.
  // `commitIndex` is the commit index of the raft state machine when it received
  // the read only request.
  // `req` is the original read only request message from the local or remote node.
  static void addRequest(ptr<readOnly> ro, uint64_t commitIndex, ptr<pb::Message> req);
  // recvAck notifies the `readOnly` of an acknowledgment of a heartbeat response.
  static void recvAck(ptr<readOnly> ro, uint64_t from, slice<uint8_t> ctx);
  // AckedIndex allows for using `CommittedIndex` in `maybeAdvance`.
  static auto AckedIndex(ptr<readOnly> ro, uint64_t voterID) -> std::tuple<quorum::Index, bool>;
  // maybeAdvance uses the existing acknowledgements and current raft
  // configuration to confirm and return as many unconfirmed reads as possible.
  static auto maybeAdvance(ptr<readOnly> ro, quorum::JointConfig c) -> slice<ptr<readIndexRequest>>;
  // heartbeatCtx returns the `Context` that should be sent in order to confirm
  // all currently unconfirmed reads.
  static auto heartbeatCtx(ptr<readOnly> ro) -> slice<uint8_t>;

  using _eo_methods = eo::methods<eo::method<&readOnly::addRequest, "addRequest">,
    eo::method<&readOnly::recvAck, "recvAck">,
    eo::method<&readOnly::AckedIndex, "AckedIndex">,
    eo::method<&readOnly::maybeAdvance, "maybeAdvance">,
    eo::method<&readOnly::heartbeatCtx, "heartbeatCtx">>;
};

struct TracingEvent {
  static constexpr std::string_view _eo_name = "raft.TracingEvent";

  auto operator==(const TracingEvent&) const -> bool = default;
};

// BasicStatus contains basic information about the Raft peer. It does not allocate.
struct BasicStatus {
  static constexpr std::string_view _eo_name = "raft.BasicStatus";

  uint64_t ID{};

  ptr<pb::HardState> HardState{};
  _eo_package::SoftState SoftState{};

  uint64_t Applied{};

  uint64_t LeadTransferee{};

  static constexpr eo::field _eo_fields[] = {{}, {.embedded = true}, {.embedded = true}, {}, {}};

  auto operator==(const BasicStatus&) const -> bool = default;

  static auto GetCommit(BasicStatus _eo_receiver) -> uint64_t;
  static auto GetTerm(BasicStatus _eo_receiver) -> uint64_t;
  static auto GetVote(BasicStatus _eo_receiver) -> uint64_t;
  static void ProtoMessage(BasicStatus _eo_receiver);
  static auto ProtoReflect(BasicStatus _eo_receiver) -> ::google_golang_org_protobuf_reflect_protoreflect::Message;
  static void Reset(BasicStatus _eo_receiver);
  static auto equal(ptr<BasicStatus> _eo_receiver, ptr<_eo_package::SoftState> b) -> bool;

  using _eo_methods = eo::methods<eo::method<&BasicStatus::GetCommit, "GetCommit">,
    eo::method<&BasicStatus::GetTerm, "GetTerm">,
    eo::method<&BasicStatus::GetVote, "GetVote">,
    eo::method<&BasicStatus::ProtoMessage, "ProtoMessage">,
    eo::method<&BasicStatus::ProtoReflect, "ProtoReflect">,
    eo::method<&BasicStatus::Reset, "Reset">,
    eo::method<&BasicStatus::equal, "equal">>;
};

// Status contains information about this Raft peer and its view of the system.
// The Progress is only populated on the leader.
struct Status {
  static constexpr std::string_view _eo_name = "raft.Status";

  _eo_package::BasicStatus BasicStatus{};
  tracker::Config Config{};
  map<uint64_t, tracker::Progress> Progress{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {}, {}};

  auto operator==(const Status&) const -> bool = default;

  // MarshalJSON translates the raft status into JSON.
  // TODO: try to simplify this by introducing ID type into raft
  static auto MarshalJSON(Status s) -> std::tuple<slice<uint8_t>, error>;
  static auto String(Status s) -> std::string;
  static auto GetCommit(Status _eo_receiver) -> uint64_t;
  static auto GetTerm(Status _eo_receiver) -> uint64_t;
  static auto GetVote(Status _eo_receiver) -> uint64_t;
  static void ProtoMessage(Status _eo_receiver);
  static auto ProtoReflect(Status _eo_receiver) -> ::google_golang_org_protobuf_reflect_protoreflect::Message;
  static void Reset(Status _eo_receiver);
  static auto equal(ptr<Status> _eo_receiver, ptr<SoftState> b) -> bool;

  using _eo_methods = eo::methods<eo::method<&Status::MarshalJSON, "MarshalJSON">,
    eo::method<&Status::String, "String">,
    eo::method<&Status::GetCommit, "GetCommit">,
    eo::method<&Status::GetTerm, "GetTerm">,
    eo::method<&Status::GetVote, "GetVote">,
    eo::method<&Status::ProtoMessage, "ProtoMessage">,
    eo::method<&Status::ProtoReflect, "ProtoReflect">,
    eo::method<&Status::Reset, "Reset">,
    eo::method<&Status::equal, "equal">>;
};

struct inMemStorageCallStats {
  static constexpr std::string_view _eo_name = "raft.inMemStorageCallStats";

  int64_t initialState{}, firstIndex{}, lastIndex{}, entries{}, term{}, snapshot{};

  auto operator==(const inMemStorageCallStats&) const -> bool = default;
};

// MemoryStorage implements the Storage interface backed by an
// in-memory array.
struct MemoryStorage {
  static constexpr std::string_view _eo_name = "raft.MemoryStorage";

  // Protects access to all fields. Most methods of MemoryStorage are
  // run on the raft goroutine, but Append() is run on an application
  // goroutine.
  sync::Mutex Mutex{};

  ptr<pb::HardState> hardState{};
  ptr<pb::Snapshot> snapshot{};
  // ents[i] has raft log position i+ms.snapshot.GetMetadata().GetIndex()
  slice<ptr<pb::Entry>> ents{};

  inMemStorageCallStats callStats{};

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {}, {}, {}, {}};

  auto operator==(const MemoryStorage&) const -> bool = default;

  // InitialState implements the Storage interface.
  static auto InitialState(ptr<MemoryStorage> ms) -> std::tuple<ptr<pb::HardState>, ptr<pb::ConfState>, error>;
  // SetHardState saves the current HardState.
  static auto SetHardState(ptr<MemoryStorage> ms, ptr<pb::HardState> st) -> func<error>;
  // Entries implements the Storage interface.
  static auto Entries(ptr<MemoryStorage> ms,
    uint64_t lo,
    uint64_t hi,
    uint64_t maxSize) -> func<std::tuple<slice<ptr<pb::Entry>>, error>>;
  // Term implements the Storage interface.
  static auto Term(ptr<MemoryStorage> ms, uint64_t i) -> func<std::tuple<uint64_t, error>>;
  // Shared by the regular coroutine and the uncontended lookup. The caller holds Mutex.
  static auto termLocked(ptr<MemoryStorage> ms, uint64_t i) -> std::tuple<uint64_t, error>;
  // LastIndex implements the Storage interface.
  static auto LastIndex(ptr<MemoryStorage> ms) -> func<std::tuple<uint64_t, error>>;
  static auto lastIndex(ptr<MemoryStorage> ms) -> uint64_t;
  // FirstIndex implements the Storage interface.
  static auto FirstIndex(ptr<MemoryStorage> ms) -> func<std::tuple<uint64_t, error>>;
  static auto firstIndex(ptr<MemoryStorage> ms) -> uint64_t;
  // Snapshot implements the Storage interface.
  static auto Snapshot(ptr<MemoryStorage> ms) -> func<std::tuple<ptr<pb::Snapshot>, error>>;
  // ApplySnapshot overwrites the contents of this Storage object with
  // those of the given snapshot.
  static auto ApplySnapshot(ptr<MemoryStorage> ms, ptr<pb::Snapshot> snap) -> func<error>;
  // CreateSnapshot makes a snapshot which can be retrieved with Snapshot() and
  // can be used to reconstruct the state at that point.
  // If any configuration changes have been made since the last compaction,
  // the result of the last ApplyConfChange must be passed in.
  static auto CreateSnapshot(ptr<MemoryStorage> ms,
    uint64_t i,
    ptr<pb::ConfState> cs,
    slice<uint8_t> data) -> func<std::tuple<ptr<pb::Snapshot>, error>>;
  // Compact discards all log entries prior to compactIndex.
  // It is the application's responsibility to not attempt to compact an index
  // greater than raftLog.applied.
  static auto Compact(ptr<MemoryStorage> ms, uint64_t compactIndex) -> func<error>;
  // Append the new entries to storage.
  // TODO (xiangli): ensure the entries are continuous and
  // entries[0].Index > ms.entries[0].Index
  static auto Append(ptr<MemoryStorage> ms, slice<ptr<pb::Entry>> entries) -> func<error>;
  static auto Lock(ptr<MemoryStorage> _eo_receiver) -> func<>;
  static auto TryLock(ptr<MemoryStorage> _eo_receiver) -> bool;
  static void Unlock(ptr<MemoryStorage> _eo_receiver);

  using _eo_methods = eo::methods<eo::method<&MemoryStorage::InitialState, "InitialState">,
    eo::method<&MemoryStorage::SetHardState, "SetHardState">,
    eo::method<&MemoryStorage::Entries, "Entries">,
    eo::method<&MemoryStorage::Term, "Term">,
    eo::method<&MemoryStorage::LastIndex, "LastIndex">,
    eo::method<&MemoryStorage::lastIndex, "lastIndex">,
    eo::method<&MemoryStorage::FirstIndex, "FirstIndex">,
    eo::method<&MemoryStorage::firstIndex, "firstIndex">,
    eo::method<&MemoryStorage::Snapshot, "Snapshot">,
    eo::method<&MemoryStorage::ApplySnapshot, "ApplySnapshot">,
    eo::method<&MemoryStorage::CreateSnapshot, "CreateSnapshot">,
    eo::method<&MemoryStorage::Compact, "Compact">,
    eo::method<&MemoryStorage::Append, "Append">,
    eo::method<&MemoryStorage::Lock, "Lock">,
    eo::method<&MemoryStorage::TryLock, "TryLock">,
    eo::method<&MemoryStorage::Unlock, "Unlock">>;
};

// entryID uniquely identifies a raft log entry.
//
// Every entry is associated with a leadership term which issued this entry and
// initially appended it to the log. There can only be one leader at any term,
// and a leader never issues two entries with the same index.
struct entryID {
  static constexpr std::string_view _eo_name = "raft.entryID";

  uint64_t term{};
  uint64_t index{};

  auto operator==(const entryID&) const -> bool = default;
};

// logSlice describes a correct slice of a raft log.
//
// Every log slice is considered in a context of a specific leader term. This
// term does not necessarily match entryID.term of the entries, since a leader
// log contains both entries from its own term, and some earlier terms.
//
// Two slices with a matching logSlice.term are guaranteed to be consistent,
// i.e. they never contain two different entries at the same index. The reverse
// is not true: two slices with different logSlice.term may contain both
// matching and mismatching entries. Specifically, logs at two different leader
// terms share a common prefix, after which they *permanently* diverge.
//
// A well-formed logSlice conforms to raft safety properties. It provides the
// following guarantees:
//
//  1. entries[i].Index == prev.index + 1 + i,
//  2. prev.term <= entries[0].Term,
//  3. entries[i-1].Term <= entries[i].Term,
//  4. entries[len-1].Term <= term.
//
// Property (1) means the slice is contiguous. Properties (2) and (3) mean that
// the terms of the entries in a log never regress. Property (4) means that a
// leader log at a specific term never has entries from higher terms.
//
// Users of this struct can assume the invariants hold true. Exception is the
// "gateway" code that initially constructs logSlice, such as when its content
// is sourced from a message that was received via transport, or from Storage,
// or in a test code that manually hard-codes this struct. In these cases, the
// invariants should be validated using the valid() method.
struct logSlice {
  static constexpr std::string_view _eo_name = "raft.logSlice";

  // term is the leader term containing the given entries in its log.
  uint64_t term{};
  // prev is the ID of the entry immediately preceding the entries.
  entryID prev{};
  // entries contains the consecutive entries representing this slice.
  slice<ptr<pb::Entry>> entries{};

  auto operator==(const logSlice&) const -> bool = default;

  // lastIndex returns the index of the last entry in this log slice. Returns
  // prev.index if there are no entries.
  static auto lastIndex(logSlice s) -> uint64_t;
  // lastEntryID returns the ID of the last entry in this log slice, or prev if
  // there are no entries.
  static auto lastEntryID(logSlice s) -> entryID;
  // valid returns nil iff the logSlice is a well-formed log slice. See logSlice
  // comment for details on what constitutes a valid raft log slice.
  static auto valid(logSlice s) -> error;

  using _eo_methods = eo::methods<eo::method<&logSlice::lastIndex, "lastIndex">,
    eo::method<&logSlice::lastEntryID, "lastEntryID">,
    eo::method<&logSlice::valid, "valid">>;
};

// EntryFormatter can be implemented by the application to provide human-readable formatting
// of entry data. Nil is a valid EntryFormatter and will use a default format.
struct EntryFormatter : eo::defined<EntryFormatter, fn<std::string(slice<uint8_t>)>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "raft.EntryFormatter";
};

inline constexpr SnapshotStatus SnapshotFinish = SnapshotStatus{1};
inline constexpr SnapshotStatus SnapshotFailure = SnapshotStatus{2};

inline constexpr StateType StateFollower = StateType{0u};
inline constexpr StateType StateCandidate = StateType{1u};
inline constexpr StateType StateLeader = StateType{2u};
inline constexpr StateType StatePreCandidate = StateType{3u};
inline constexpr StateType numStates = StateType{4u};

// ReadOnlySafe guarantees the linearizability of the read only request by
// communicating with the quorum. It is the default and suggested option.
inline constexpr ReadOnlyOption ReadOnlySafe = ReadOnlyOption{0};
// ReadOnlyLeaseBased ensures linearizability of the read only request by
// relying on the leader lease. It can be affected by clock drift.
// If the clock drift is unbounded, leader might keep the lease longer than it
// should (clock can move backward/pause without any bound). ReadIndex is not safe
// in that case.
inline constexpr ReadOnlyOption ReadOnlyLeaseBased = ReadOnlyOption{1};

// campaignPreElection represents the first phase of a normal election when
// Config.PreVote is true.
inline const CampaignType campaignPreElection = CampaignType{"CampaignPreElection"s};
// campaignElection represents a normal (time-based) election (the second phase
// of the election when Config.PreVote is true).
inline const CampaignType campaignElection = CampaignType{"CampaignElection"s};
// campaignTransfer represents the type of leader transfer
inline const CampaignType campaignTransfer = CampaignType{"CampaignTransfer"s};

// ProgressTypePeer accompanies a Progress for a regular peer replica.
inline constexpr ProgressType ProgressTypePeer = ProgressType{0u};
// ProgressTypeLearner accompanies a Progress for a learner replica.
inline constexpr ProgressType ProgressTypeLearner = ProgressType{1u};

// newLog returns log using the given storage and default options. It
// recovers the log to the state that it just commits and applies the
// latest snapshot.
auto newLog(Storage storage, Logger logger) -> func<ptr<raftLog>>;
// newLogWithSize returns a log using the given storage and max
// message size.
auto newLogWithSize(Storage storage, Logger logger, entryEncodingSize maxApplyingEntsSize) -> func<ptr<raftLog>>;
void SetLogger(Logger l);
void ResetDefaultLogger();
auto getLogger() -> Logger;
auto header(std::string lvl, std::string msg) -> std::string;
auto isHardStateEqual(ptr<pb::HardState> a, ptr<pb::HardState> b) -> bool;
// IsEmptyHardState returns true if the given HardState is empty.
auto IsEmptyHardState(ptr<pb::HardState> st) -> bool;
// IsEmptySnap returns true if the given Snapshot is empty.
auto IsEmptySnap(ptr<pb::Snapshot> sp) -> bool;
auto setupNode(ptr<Config> c, slice<Peer> peers) -> func<ptr<node>>;
// StartNode returns a new Node given configuration and a list of raft peers.
// It appends a ConfChangeAddNode entry for each given peer to the initial log.
//
// Peers must not be zero length; call RestartNode in that case.
auto StartNode(ptr<Config> c, slice<Peer> peers) -> func<Node>;
// RestartNode is similar to StartNode but does not take a list of peers.
// The current membership of the cluster will be restored from the Storage.
// If the caller has an existing state machine, pass in the last log index that
// has been applied to it; otherwise use zero.
auto RestartNode(ptr<Config> c) -> func<Node>;
auto newNode(ptr<RawNode> rn) -> node;
auto confChangeToMsg(pb::ConfChangeI c) -> std::tuple<ptr<pb::Message>, error>;
auto newRaft(ptr<Config> c) -> func<ptr<raft>>;
auto stepLeader(ptr<raft> r, ptr<pb::Message> m) -> func<error>;
// stepCandidate is shared by StateCandidate and StatePreCandidate; the difference is
// whether they respond to MsgVoteResp or MsgPreVoteResp.
auto stepCandidate(ptr<raft> r, ptr<pb::Message> m) -> func<error>;
auto stepFollower(ptr<raft> r, ptr<pb::Message> m) -> func<error>;
// logSliceFromMsgApp extracts the appended logSlice from a MsgApp message.
auto logSliceFromMsgApp(ptr<pb::Message> m) -> logSlice;
auto releasePendingReadIndexMessages(ptr<raft> r) -> func<>;
auto sendMsgReadIndexResponse(ptr<raft> r, ptr<pb::Message> m) -> func<>;
// NewRawNode instantiates a RawNode from the given configuration.
//
// See Bootstrap() for bootstrapping an initial state; this replaces the former
// 'peers' argument to this method (with identical behavior). However, It is
// recommended that instead of calling Bootstrap, applications bootstrap their
// state manually by setting up a Storage that has a first index > 1 and which
// stores the desired ConfState as its InitialState.
auto NewRawNode(ptr<Config> config) -> func<std::tuple<ptr<RawNode>, error>>;
// MustSync returns true if the hard state and count of Raft entries indicate
// that a synchronous write to persistent storage is required.
auto MustSync(ptr<pb::HardState> st, ptr<pb::HardState> prevst, int64_t entsnum) -> bool;
auto needStorageAppendMsg(ptr<raft> r, const Ready& rd) -> bool;
auto needStorageAppendRespMsg(ptr<raft> r, const Ready& rd) -> bool;
// newStorageAppendMsg creates the message that should be sent to the local
// append thread to instruct it to append log entries, write an updated hard
// state, and apply a snapshot. The message also carries a set of responses
// that should be delivered after the rest of the message is processed. Used
// with AsyncStorageWrites.
auto newStorageAppendMsg(ptr<raft> r, const Ready& rd) -> func<ptr<pb::Message>>;
// newStorageAppendRespMsg creates the message that should be returned to node
// after the unstable log entries, hard state, and snapshot in the current Ready
// (along with those in all prior Ready structs) have been saved to stable
// storage.
auto newStorageAppendRespMsg(ptr<raft> r, const Ready& rd) -> func<ptr<pb::Message>>;
auto needStorageApplyMsg(const Ready& rd) -> bool;
auto needStorageApplyRespMsg(const Ready& rd) -> bool;
// newStorageApplyMsg creates the message that should be sent to the local
// apply thread to instruct it to apply committed log entries. The message
// also carries a response that should be delivered after the rest of the
// message is processed. Used with AsyncStorageWrites.
auto newStorageApplyMsg(ptr<raft> r, const Ready& rd) -> ptr<pb::Message>;
// newStorageApplyRespMsg creates the message that should be returned to node
// after the committed entries in the current Ready (along with those in all
// prior Ready structs) have been applied to the local state machine.
auto newStorageApplyRespMsg(ptr<raft> r, slice<ptr<pb::Entry>> ents) -> ptr<pb::Message>;
auto newReadOnly(ReadOnlyOption option) -> ptr<readOnly>;
void traceInitState(ptr<raft> _eo_arg_0);
void traceReady(ptr<raft> _eo_arg_0);
void traceCommit(ptr<raft> _eo_arg_0);
void traceReplicate(ptr<raft> _eo_arg_0, slice<ptr<raftpb::Entry>> _eo_arg_1);
void traceBecomeFollower(ptr<raft> _eo_arg_0);
void traceBecomeCandidate(ptr<raft> _eo_arg_0);
void traceBecomeLeader(ptr<raft> _eo_arg_0);
void traceChangeConfEvent(raftpb::ConfChangeI _eo_arg_0, ptr<raft> _eo_arg_1);
void traceConfChangeEvent(tracker::Config _eo_arg_0, ptr<raft> _eo_arg_1);
void traceSendMessage(ptr<raft> _eo_arg_0, ptr<raftpb::Message> _eo_arg_1);
void traceReceiveMessage(ptr<raft> _eo_arg_0, ptr<raftpb::Message> _eo_arg_1);
auto getProgressCopy(ptr<raft> r) -> func<map<uint64_t, tracker::Progress>>;
auto getBasicStatus(ptr<raft> r) -> BasicStatus;
// getStatus gets a copy of the current raft status.
auto getStatus(ptr<raft> r) -> func<Status>;
// NewMemoryStorage creates an empty MemoryStorage.
auto NewMemoryStorage() -> ptr<MemoryStorage>;
auto pbEntryID(ptr<pb::Entry> entry) -> entryID;
auto isMsgInArray(pb::MessageType msgt, slice<bool> arr) -> bool;
auto IsLocalMsg(pb::MessageType msgt) -> bool;
auto IsResponseMsg(pb::MessageType msgt) -> bool;
auto IsLocalMsgTarget(uint64_t id) -> bool;
// voteResponseType maps vote and prevote message types to their corresponding responses.
auto voteRespMsgType(pb::MessageType msgt) -> pb::MessageType;
auto DescribeHardState(ptr<pb::HardState> hs) -> std::string;
auto DescribeSoftState(SoftState ss) -> std::string;
auto DescribeConfState(ptr<pb::ConfState> state) -> std::string;
auto DescribeSnapshot(ptr<pb::Snapshot> snap) -> std::string;
auto DescribeReady(Ready rd, EntryFormatter f) -> std::string;
// DescribeMessage returns a concise human-readable description of a
// Message for debugging.
auto DescribeMessage(ptr<pb::Message> m, EntryFormatter f) -> std::string;
auto describeMessageWithIndent(std::string indent, ptr<pb::Message> m, EntryFormatter f) -> std::string;
auto describeTarget(uint64_t id) -> std::string;
// DescribeEntry returns a concise human-readable description of an
// Entry for debugging.
auto DescribeEntry(ptr<pb::Entry> e, EntryFormatter f) -> std::string;
// DescribeConfChange returns a deterministic, human-readable representation of
// a ConfChangeI. It avoids using the proto text format (which adds random extra
// spaces via detrand, producing unstable output across architectures/builds).
auto DescribeConfChange(pb::ConfChangeI cc) -> std::string;
// DescribeEntries calls DescribeEntry for each Entry, adding a newline to
// each.
auto DescribeEntries(slice<ptr<pb::Entry>> ents, EntryFormatter f) -> std::string;
auto entsSize(slice<ptr<pb::Entry>> ents) -> entryEncodingSize;
// limitSize returns the longest prefix of the given entries slice, such that
// its total byte size does not exceed maxSize. Always returns a non-empty slice
// if the input is non-empty, so, as an exception, if the size of the first
// entry exceeds maxSize, a non-empty slice with just this entry is returned.
auto limitSize(slice<ptr<pb::Entry>> ents, entryEncodingSize maxSize) -> slice<ptr<pb::Entry>>;
// payloadSize is the size of the payload of the provided entry.
auto payloadSize(ptr<pb::Entry> e) -> entryPayloadSize;
// payloadsSize is the size of the payloads of the provided entries.
auto payloadsSize(slice<ptr<pb::Entry>> ents) -> entryPayloadSize;
void assertConfStatesEquivalent(Logger l, ptr<pb::ConfState> cs1, ptr<pb::ConfState> cs2);
// extend appends vals to the given dst slice. It differs from the standard
// slice append only in the way it allocates memory. If cap(dst) is not enough
// for appending the values, precisely size len(dst)+len(vals) is allocated.
//
// Use this instead of standard append in situations when this is the last
// append to dst, so there is no sense in allocating more than needed.
auto extend(slice<ptr<pb::Entry>> dst, slice<ptr<pb::Entry>> vals) -> slice<ptr<pb::Entry>>;

inline ptr<DefaultLogger> defaultLogger{};
inline ptr<DefaultLogger> discardLogger{};
inline sync::Mutex raftLoggerMu{};
inline Logger raftLogger{};
inline ptr<pb::HardState> emptyState{};
inline error ErrStopped{};
// ErrProposalDropped is returned when the proposal is ignored by some cases,
// so that the proposer can be notified and fail fast.
inline error ErrProposalDropped{};
inline ptr<lockedRand> globalRand{};
inline std::array<std::string, 4> stmap{};
// errBreak is a sentinel error used to break a callback-based loop.
inline error errBreak{};
// ErrStepLocalMsg is returned when try to step a local raft message
inline error ErrStepLocalMsg{};
// ErrStepPeerNotFound is returned when try to step a response message
// but there is no peer found in raft.trk for that node.
inline error ErrStepPeerNotFound{};
// ErrCompacted is returned by Storage.Entries/Compact when a requested
// index is unavailable because it predates the last snapshot.
inline error ErrCompacted{};
// ErrSnapOutOfDate is returned by Storage.CreateSnapshot when a requested
// index is older than the existing snapshot.
inline error ErrSnapOutOfDate{};
// ErrUnavailable is returned by Storage interface when the requested log entries
// are unavailable.
inline error ErrUnavailable{};
// ErrSnapshotTemporarilyUnavailable is returned by the Storage interface when the required
// snapshot is temporarily unavailable.
inline error ErrSnapshotTemporarilyUnavailable{};
inline std::array<bool, 23> isLocalMsg{};
inline std::array<bool, 23> isResponseMsg{};

inline func<> eo_init() {
  defaultLogger = New<DefaultLogger>(DefaultLogger{.Logger = log::New(os::Stderr, "raft"s, log::LstdFlags)});
  discardLogger = New<DefaultLogger>(DefaultLogger{.Logger = log::New(io::Discard, ""s, 0)});
  raftLogger = Logger(defaultLogger);
  emptyState = New<pb::HardState>(pb::HardState{});
  ErrStopped = errors::New("raft: stopped"s);
  ErrProposalDropped = errors::New("raft proposal dropped"s);
  globalRand = New<lockedRand>(lockedRand{});
  stmap = std::array<std::string, 4>{"StateFollower"s, "StateCandidate"s, "StateLeader"s, "StatePreCandidate"s};
  errBreak = errors::New("break"s);
  ErrStepLocalMsg = errors::New("raft: cannot step raft local message"s);
  ErrStepPeerNotFound = errors::New("raft: cannot step as peer not found"s);
  ErrCompacted = errors::New("requested index is unavailable due to compaction"s);
  ErrSnapOutOfDate = errors::New("requested index is older than the existing snapshot"s);
  ErrUnavailable = errors::New("requested entry at index is unavailable"s);
  ErrSnapshotTemporarilyUnavailable = errors::New("snapshot is temporarily unavailable"s);
  isLocalMsg = eo::keyed_array<std::array<bool, 23>>(
    {{0, true}, {1, true}, {10, true}, {11, true}, {12, true}, {19, true}, {20, true}, {21, true}, {22, true}});
  isResponseMsg = eo::keyed_array<std::array<bool, 23>>(
    {{4, true}, {6, true}, {9, true}, {10, true}, {16, true}, {18, true}, {20, true}, {22, true}});
  co_return;
}

} // namespace go_etcd_io_raft_v3
