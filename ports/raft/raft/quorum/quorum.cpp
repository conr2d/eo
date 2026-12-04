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

#include "go.etcd.io/raft/v3/quorum/package.h"

namespace go_etcd_io_raft_v3_quorum {

auto AckedIndexer::AckedIndex(uint64_t voterID) const -> std::tuple<Index, bool> {
  return _eo_call<&AckedIndexer::AckedIndex>(voterID);
}

auto Index::String(Index i) -> std::string {
  if (i == Index{math::MaxUint64}) {
    return "∞"s;
  }
  return strconv::FormatUint(uint64_t(i), 10);
}

auto mapAckIndexer::AckedIndex(mapAckIndexer m, uint64_t id) -> std::tuple<Index, bool> {
  auto [idx, ok] = eo::map_get_ok(m, id);
  return {idx, ok};
}

} // namespace go_etcd_io_raft_v3_quorum
