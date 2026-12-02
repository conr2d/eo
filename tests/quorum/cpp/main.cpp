// The test of etcd raft's quorum package: quorum/datadriven_test.go, run on the files of
// quorum/testdata, with alternativeMajorityCommittedIndex from quorum/quick_test.go. The test is in
// package quorum and this program is not, so mapAckIndexer is declared here, the names of the
// package are qualified, and require and t.Fatalf become panics.
#include "github.com/conr2d/raft/tests/quorum/package.h"

namespace github_com_conr2d_raft_tests_quorum {

auto mapAckIndexer::AckedIndex(mapAckIndexer m, uint64_t id) -> std::tuple<quorum::Index, bool> {
  auto [idx, ok] = eo::map_get_ok(m, id);
  return {idx, ok};
}

// alternativeMajorityCommittedIndex is a smoke test of CommittedIndex, from quick_test.go.
auto alternativeMajorityCommittedIndex(quorum::MajorityConfig c, quorum::AckedIndexer l) -> quorum::Index {
  if (eo::len(c) == 0) {
    return quorum::Index{math::MaxUint64};
  }

  auto idToIdx = map<uint64_t, quorum::Index>::of({});
  for (auto [id, _eo_range_value] : eo::range(c)) {
    if (auto [idx, ok] = l.AckedIndex(id); ok) {
      eo::map_entry(idToIdx, id) = idx;
    }
  }

  // Build a map from index to voters who have acked that or any higher index.
  auto idxToVotes = map<quorum::Index, int64_t>::of({});
  for (auto [_eo_range_key, idx] : eo::range(idToIdx)) {
    eo::map_entry(idxToVotes, idx) = 0;
  }

  for (auto [_eo_range_key, idx] : eo::range(idToIdx)) {
    for (auto [idy, _eo_range_value] : eo::range(idxToVotes)) {
      if (idy > idx) {
        continue;
      }
      eo::map_entry(idxToVotes, idy)++;
    }
  }

  // Find the maximum index that has achieved quorum.
  auto q = eo::len(c) / 2 + 1;
  quorum::Index maxQuorumIdx{};
  for (auto [idx, n] : eo::range(idxToVotes)) {
    if (n >= q && idx > maxQuorumIdx) {
      maxQuorumIdx = idx;
    }
  }

  return maxQuorumIdx;
}

auto makeLookuper(slice<quorum::Index> idxs, slice<uint64_t> ids, slice<uint64_t> idsj) -> mapAckIndexer {
  auto l = mapAckIndexer(map<uint64_t, quorum::Index>::of({}));
  int64_t p{}; // next to consume from idxs
  for (auto [_eo_range_key, id] : eo::range(eo::append_slice(eo::append_slice(slice<uint64_t>(nullptr), ids), idsj))) {
    if (auto ok = std::get<1>(eo::map_get_ok(l, id)); ok) {
      continue;
    }
    if (p < eo::len(idxs)) {
      // NB: this creates zero entries for placeholders that we remove later.
      // The upshot of doing it that way is to avoid having to specify place-
      // holders multiple times when omitting voters present in both halves of
      // a joint config.
      eo::map_entry(l, id) = eo::at(idxs, p);
      p++;
    }
  }

  for (auto [id, _eo_range_value] : eo::range(l)) {
    // Zero entries are created by _ placeholders; we don't want
    // them in the lookuper because "no entry" is different from
    // "zero entry". Note that we prevent tests from specifying
    // zero commit indexes, so that there's no confusion between
    // the two concepts.
    if (eo::map_get(l, id) == quorum::Index{0}) {
      eo::delete_(l, id);
    }
  }
  return l;
}

auto overlay(quorum::MajorityConfig c, quorum::AckedIndexer l, uint64_t id, quorum::Index idx) -> quorum::AckedIndexer {
  auto ll = mapAckIndexer(map<uint64_t, quorum::Index>::of({}));
  for (auto [iid, _eo_range_value] : eo::range(c)) {
    if (iid == id) {
      eo::map_entry(ll, iid) = idx;
    } else if (auto [idx, ok] = l.AckedIndex(iid); ok) {
      eo::map_entry(ll, iid) = idx;
    }
  }
  return ll;
}

auto run(ptr<datadriven::TestData> d) -> std::string {
  // Example input:
  //
  // committed cfg=(1,2,3) cfgj=(1,2,3) idx=(100,101,99)
  //
  // "committed" is the operation, a majority config and a joint config are
  // given, and the indexes acked by voters 1, 2 and 3 are 100, 101 and 99.
  bool joint{};
  slice<uint64_t> ids{};
  slice<uint64_t> idsj{};
  slice<quorum::Index> idxs{};
  slice<quorum::Index> votes{};

  for (auto [_eo_range_key, arg] : eo::range(d->CmdArgs)) {
    for (auto i : eo::range(eo::len(arg.Vals))) {
      if (auto _eo_switch = arg.Key; _eo_switch == "cfg"s) {
        auto n = New<uint64_t>();
        datadriven::CmdArg::Scan(arg, i, n);
        ids = eo::append(ids, {*n});
      } else if (_eo_switch == "cfgj"s) {
        joint = true;
        if (eo::at(arg.Vals, i) == "zero"s) {
          if (eo::len(arg.Vals) != 1) {
            panic("cannot mix 'zero' into configuration"s);
          }
        } else {
          auto n = New<uint64_t>();
          datadriven::CmdArg::Scan(arg, i, n);
          idsj = eo::append(idsj, {*n});
        }
      } else if (_eo_switch == "idx"s) {
        auto n = New<uint64_t>();
        // Register placeholders as zeroes.
        if (eo::at(arg.Vals, i) != "_"s) {
          datadriven::CmdArg::Scan(arg, i, n);
          if (*n == 0) {
            // This is a restriction caused by the above
            // special-casing for _.
            panic("cannot use 0 as idx"s);
          }
        }
        idxs = eo::append(idxs, {quorum::Index(*n)});
      } else if (_eo_switch == "votes"s) {
        auto s = New<std::string>();
        datadriven::CmdArg::Scan(arg, i, s);
        if (auto _eo_switch = *s; _eo_switch == "y"s) {
          votes = eo::append(votes, {quorum::Index{2}});
        } else if (_eo_switch == "n"s) {
          votes = eo::append(votes, {quorum::Index{1}});
        } else if (_eo_switch == "_"s) {
          votes = eo::append(votes, {quorum::Index{0}});
        } else {
          panic(fmt::Sprintf("unknown vote: %s"s, *s));
        }
      } else {
        panic(fmt::Sprintf("unknown arg %s"s, arg.Key));
      }
    }
  }

  // Build the two majority configs.
  auto c = quorum::MajorityConfig(map<uint64_t, eo::empty_struct>::of({}));
  for (auto [_eo_range_key, id] : eo::range(ids)) {
    eo::map_entry(c, id) = eo::empty_struct{};
  }
  auto cj = quorum::MajorityConfig(map<uint64_t, eo::empty_struct>::of({}));
  for (auto [_eo_range_key, id] : eo::range(idsj)) {
    eo::map_entry(cj, id) = eo::empty_struct{};
  }

  // Verify that the inputs make sense.
  {
    auto input = idxs;
    if (d->Cmd == "vote"s) {
      input = votes;
    }
    if (auto voters = quorum::JointConfig::IDs(quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{c, cj}));
        eo::len(voters) != eo::len(input)) {
      return fmt::Sprintf("error: mismatched input (explicit or _) for voters %v: %v"s, voters, input);
    }
  }

  auto buf = New<strings::Builder>();
  if (auto _eo_switch = d->Cmd; _eo_switch == "committed"s) {
    auto l = makeLookuper(idxs, ids, idsj);

    // Branch based on whether this is a majority or joint quorum
    // test case.
    if (!joint) {
      auto idx = quorum::MajorityConfig::CommittedIndex(c, l);
      fmt::Fprint(buf, quorum::MajorityConfig::Describe(c, l));
      // These alternative computations should return the same
      // result. If not, print to the output.
      if (auto aIdx = alternativeMajorityCommittedIndex(c, l); aIdx != idx) {
        fmt::Fprintf(buf, "%s <-- via alternative computation\n"s, aIdx);
      }
      // Joining a majority with the empty majority should give same result.
      if (auto aIdx =
            quorum::JointConfig::CommittedIndex(quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{c,
                                                  quorum::MajorityConfig(map<uint64_t, eo::empty_struct>::of({}))}),
              l);
          aIdx != idx) {
        fmt::Fprintf(buf, "%s <-- via zero-joint quorum\n"s, aIdx);
      }
      // Joining a majority with itself should give same result.
      if (auto aIdx =
            quorum::JointConfig::CommittedIndex(quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{c, c}), l);
          aIdx != idx) {
        fmt::Fprintf(buf, "%s <-- via self-joint quorum\n"s, aIdx);
      }
      for (auto [id, _eo_range_value] : eo::range(c)) {
        auto iidx = std::get<0>(mapAckIndexer::AckedIndex(l, id));
        if (idx > iidx && iidx > quorum::Index{0}) {
          // If the committed index was definitely above the currently
          // inspected idx, the result shouldn't change if we lower it
          // further.
          auto lo = overlay(c, l, id, iidx - quorum::Index{1});
          if (auto aIdx = quorum::MajorityConfig::CommittedIndex(c, lo); aIdx != idx) {
            fmt::Fprintf(buf, "%s <-- overlaying %d->%d"s, aIdx, id, iidx);
          }
          lo = overlay(c, l, id, quorum::Index{0});
          if (auto aIdx = quorum::MajorityConfig::CommittedIndex(c, lo); aIdx != idx) {
            fmt::Fprintf(buf, "%s <-- overlaying %d->0"s, aIdx, id);
          }
        }
      }
      fmt::Fprintf(buf, "%s\n"s, idx);
    } else {
      auto cc = quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{c, cj});
      fmt::Fprint(buf, quorum::JointConfig::Describe(cc, l));
      auto idx = quorum::JointConfig::CommittedIndex(cc, l);
      // Interchanging the majorities shouldn't make a difference. If it does, print.
      if (auto aIdx =
            quorum::JointConfig::CommittedIndex(quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{cj, c}), l);
          aIdx != idx) {
        fmt::Fprintf(buf, "%s <-- via symmetry\n"s, aIdx);
      }
      fmt::Fprintf(buf, "%s\n"s, idx);
    }
  } else if (_eo_switch == "vote"s) {
    auto ll = makeLookuper(votes, ids, idsj);
    auto l = map<uint64_t, bool>::of({});
    for (auto [id, v] : eo::range(ll)) {
      eo::map_entry(l, id) = v != quorum::Index{1}; // NB: 1 == false, 2 == true
    }

    if (!joint) {
      // Test a majority quorum.
      auto r = quorum::MajorityConfig::VoteResult(c, l);
      fmt::Fprintf(buf, "%v\n"s, r);
    } else {
      // Run a joint quorum test case.
      auto r = quorum::JointConfig::VoteResult(quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{c, cj}), l);
      // Interchanging the majorities shouldn't make a difference. If it does, print.
      if (auto ar =
            quorum::JointConfig::VoteResult(quorum::JointConfig(std::array<quorum::MajorityConfig, 2>{cj, c}), l);
          ar != r) {
        fmt::Fprintf(buf, "%v <-- via symmetry\n"s, ar);
      }
      fmt::Fprintf(buf, "%v\n"s, r);
    }
  } else {
    panic(fmt::Sprintf("unknown command: %s"s, d->Cmd));
  }
  return buf->String();
}

func<> eo_main() {
  auto mismatches = int64_t{0};
  for (auto [_eo_range_key, name] : eo::range(slice<std::string>::of(
         {"joint_commit.txt"s, "joint_vote.txt"s, "majority_commit.txt"s, "majority_vote.txt"s}))) {
    mismatches += co_await datadriven::RunFile("../../upstream/raft/quorum/testdata/"s + name, name, run);
  }
  fmt::Println("mismatches:"s, mismatches);
  if (mismatches != 0) {
    os::Exit(1);
  }
  co_return;
}

} // namespace github_com_conr2d_raft_tests_quorum

func<> eo_init() {
  co_await github_com_conr2d_raft_tests_datadriven::eo_init();
  co_await go_etcd_io_raft_v3_quorum::eo_init();
  co_await github_com_conr2d_raft_tests_quorum::eo_init();
}

func<> eo_main() {
  co_await github_com_conr2d_raft_tests_quorum::eo_main();
}
