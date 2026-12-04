#pragma once

#include <eo/cmp.h>
#include <eo/fmt.h>
#include <eo/math.h>
#include <eo/slices.h>
#include <eo/strconv.h>
#include <eo/strings.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

namespace go_etcd_io_raft_v3_quorum {

namespace _eo_package = ::go_etcd_io_raft_v3_quorum;

inline const std::string _VoteResult_name = "VotePendingVoteLostVoteWon"s;

struct JointConfig;
struct MajorityConfig;
struct Index;
struct AckedIndexer;
struct mapAckIndexer;
struct VoteResult;

// MajorityConfig is a set of IDs that uses majority quorums to make decisions.
struct MajorityConfig : eo::defined<MajorityConfig, map<uint64_t, eo::empty_struct>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "quorum.MajorityConfig";

  static auto String(MajorityConfig c) -> std::string;
  // Describe returns a (multi-line) representation of the commit indexes for the
  // given lookuper.
  static auto Describe(MajorityConfig c, AckedIndexer l) -> std::string;
  // Slice returns the MajorityConfig as a sorted slice.
  static auto Slice(MajorityConfig c) -> slice<uint64_t>;
  // CommittedIndex computes the committed index from those supplied via the
  // provided AckedIndexer (for the active config).
  static auto CommittedIndex(MajorityConfig c, AckedIndexer l) -> Index;
  // VoteResult takes a mapping of voters to yes/no (true/false) votes and returns
  // a result indicating whether the vote is pending (i.e. neither a quorum of
  // yes/no has been reached), won (a quorum of yes has been reached), or lost (a
  // quorum of no has been reached).
  static auto VoteResult(MajorityConfig c, map<uint64_t, bool> votes) -> _eo_package::VoteResult;

  using _eo_methods = eo::methods<eo::method<&MajorityConfig::String, "String">,
    eo::method<&MajorityConfig::Describe, "Describe">,
    eo::method<&MajorityConfig::Slice, "Slice">,
    eo::method<&MajorityConfig::CommittedIndex, "CommittedIndex">,
    eo::method<&MajorityConfig::VoteResult, "VoteResult">>;
};

// JointConfig is a configuration of two groups of (possibly overlapping)
// majority configurations. Decisions require the support of both majorities.
struct JointConfig : eo::defined<JointConfig, std::array<MajorityConfig, 2>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "quorum.JointConfig";

  static auto String(JointConfig c) -> std::string;
  // IDs returns a newly initialized map representing the set of voters present
  // in the joint configuration.
  static auto IDs(JointConfig c) -> map<uint64_t, eo::empty_struct>;
  // Describe returns a (multi-line) representation of the commit indexes for the
  // given lookuper.
  static auto Describe(JointConfig c, AckedIndexer l) -> std::string;
  // CommittedIndex returns the largest committed index for the given joint
  // quorum. An index is jointly committed if it is committed in both constituent
  // majorities.
  static auto CommittedIndex(JointConfig c, AckedIndexer l) -> Index;
  // VoteResult takes a mapping of voters to yes/no (true/false) votes and returns
  // a result indicating whether the vote is pending, lost, or won. A joint quorum
  // requires both majority quorums to vote in favor.
  static auto VoteResult(JointConfig c, map<uint64_t, bool> votes) -> _eo_package::VoteResult;

  using _eo_methods = eo::methods<eo::method<&JointConfig::String, "String">,
    eo::method<&JointConfig::IDs, "IDs">,
    eo::method<&JointConfig::Describe, "Describe">,
    eo::method<&JointConfig::CommittedIndex, "CommittedIndex">,
    eo::method<&JointConfig::VoteResult, "VoteResult">>;
};

// Index is a Raft log position.
struct Index : eo::defined<Index, uint64_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "quorum.Index";

  static auto String(Index i) -> std::string;

  using _eo_methods = eo::methods<eo::method<&Index::String, "String">>;
};

// AckedIndexer allows looking up a commit index for a given ID of a voter
// from a corresponding MajorityConfig.
struct AckedIndexer : interface<AckedIndexer> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "quorum.AckedIndexer";

  auto AckedIndex(uint64_t voterID) const -> std::tuple<Index, bool>;

  using _eo_methods = eo::methods<eo::method<&AckedIndexer::AckedIndex, "AckedIndex">>;
};

struct mapAckIndexer : eo::defined<mapAckIndexer, map<uint64_t, Index>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "quorum.mapAckIndexer";

  static auto AckedIndex(mapAckIndexer m, uint64_t id) -> std::tuple<Index, bool>;

  using _eo_methods = eo::methods<eo::method<&mapAckIndexer::AckedIndex, "AckedIndex">>;
};

// VoteResult indicates the outcome of a vote.
//
//go:generate stringer -type=VoteResult
struct VoteResult : eo::defined<VoteResult, uint8_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "quorum.VoteResult";

  static auto String(VoteResult i) -> std::string;

  using _eo_methods = eo::methods<eo::method<&VoteResult::String, "String">>;
};

// VotePending indicates that the decision of the vote depends on future
// votes, i.e. neither "yes" or "no" has reached quorum yet.
inline constexpr VoteResult VotePending = VoteResult{1};
// VoteLost indicates that the quorum has voted "no".
inline constexpr VoteResult VoteLost = VoteResult{2};
// VoteWon indicates that the quorum has voted "yes".
inline constexpr VoteResult VoteWon = VoteResult{3};

inline std::array<uint8_t, 4> _VoteResult_index{};

inline func<> eo_init() {
  _VoteResult_index = std::array<uint8_t, 4>{0, 11, 19, 26};
  co_return;
}

} // namespace go_etcd_io_raft_v3_quorum
