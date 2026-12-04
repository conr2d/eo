#pragma once

#include <eo/fmt.h>
#include <eo/math.h>
#include <eo/os.h>
#include <eo/strings.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

#include "github.com/conr2d/raft/tests/datadriven/package.h"
#include "go.etcd.io/raft/v3/quorum/package.h"

using namespace eo;

namespace github_com_conr2d_raft_tests_quorum {

namespace _eo_package = ::github_com_conr2d_raft_tests_quorum;
namespace datadriven = ::github_com_conr2d_raft_tests_datadriven;
namespace quorum = ::go_etcd_io_raft_v3_quorum;

struct mapAckIndexer;

struct mapAckIndexer : eo::defined<mapAckIndexer, map<uint64_t, quorum::Index>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "main.mapAckIndexer";

  static auto AckedIndex(mapAckIndexer m, uint64_t id) -> std::tuple<quorum::Index, bool>;

  using _eo_methods = eo::methods<eo::method<&mapAckIndexer::AckedIndex, "AckedIndex">>;
};

auto alternativeMajorityCommittedIndex(quorum::MajorityConfig c, quorum::AckedIndexer l) -> quorum::Index;
auto makeLookuper(slice<quorum::Index> idxs, slice<uint64_t> ids, slice<uint64_t> idsj) -> mapAckIndexer;
auto overlay(quorum::MajorityConfig c, quorum::AckedIndexer l, uint64_t id, quorum::Index idx) -> quorum::AckedIndexer;
auto run(ptr<datadriven::TestData> d) -> std::string;
func<> eo_main();

inline func<> eo_init() {
  co_return;
}

} // namespace github_com_conr2d_raft_tests_quorum
