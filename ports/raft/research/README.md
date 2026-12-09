# Raft performance research, December 2026

The study started from Eo 0.1.0 (`0be2fe2`) and etcd Raft `v3.7.0`.
It measured how far an optimized C++ port could close the gap with Go, and which
changes could be replayed when the port follows upstream. The research branch
records an intermediate shared-pointer baseline (`b2d512e`) and the final
parity-tested implementation (`163cef3`). The intermediate commit also keeps
the more conservative revision of the ownership tool.

## Final results

The figures are medians in µs/op from the same batch. The samples ran in a
shuffled order, with one warm-up trial discarded and seven trials retained.
Go and Eo used matching worker counts and CPU affinity. Allocation counting was
disabled in the C++ timing binaries and measured separately. The workloads are
in-process Raft benchmarks without disk or network I/O.

| Benchmark | Workers | Go | Before final pass | Final Eo | Eo / Go | Final Eo vs. before |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| RawNode, one voter | 1 | 1.968 | 6.134 | 5.302 | 2.69× | −13.6% |
| RawNode, two voters | 1 | 3.022 | 9.778 | 8.408 | 2.78× | −14.0% |
| OneNode | 1 | 2.441 | 4.894 | 4.938 | 2.02× | +0.9% |
| OneNode | 4 | 2.282 | 5.201 | 5.288 | 2.32× | +1.7% |

The OneNode before/after sample ranges overlap. RawNode with two voters went
from 51 to 39 allocations/op and 4,806 to 3,891 bytes/op in the final pass.
The corresponding Go result was 56 allocations/op and 2,427 bytes/op.
[Timing ranges and allocation measurements](measurements/final.txt)

## Changes kept in the research implementation

- **Ownership.** Start with the literal port and test it against Go. A Clang
  AST pass can then borrow from checked scalar protobuf getters and move
  by-value parameters at selected tail calls. The trial found 128 borrows
  and four moves. The archived script tightened the coroutine matcher after
  that trial. Its coroutine rule is scoped to Raft's `node::stepWithWaitOption`,
  and the script emits a diff by default. For an upstream update, regenerate
  the literal port, review the emitted edits, and run parity before and after
  optimization. [Ownership experiment](measurements/ownership.txt)
- **Runtime.** The custom atomic owner combines the control block and object in
  one allocation and uses iterative destruction. Intrusive channel wait queues,
  direct Asio completion initiation and single-active-case `select` reduce
  bookkeeping and coroutine frames. The last select change improved the
  one-worker round trip from 558.8 to 444.2 ns in the microbenchmark.
  [Channel wakeup](measurements/channel-wakeup.txt) · [Select and scheduling](measurements/channel-select.txt)
- **Protobuf.** Typed size/clone paths skip generic dispatch and selected
  freshly owned scalar fields use inline storage, while boxed fields preserve
  existing pointer aliases. The compact representation takes 16 bytes per
  field instead of 24. `Entry` went from 152 to 128 bytes, `Message` from 400
  to 320, and `HardState` from 120 to 96 in this build.
  [Inline scalar trial](measurements/inline-scalars.txt)
- **Raft-specific paths.** Exact-type, uncontended `MemoryStorage` reads
  complete synchronously, with the existing async interface retained for
  contention and custom implementations. Internal `Ready` processing can
  borrow while the caller keeps the value alive across the immediate await.
  These changes depend on the current C++ port's control flow and need review
  when upstream changes it. [Final pass measurements by stage](measurements/final-stages.txt)

The final snapshot passed Go/C++ Raft and raftpb unit parity, differential
protobuf (including its depth limit), and interaction parity. Other checks on
the experimental snapshot covered 225 Eo tests, channel/select TSan, storage
contention and interface dispatch, and scalar alias and move behavior under
ASan/UBSan. The archived implementation was rebuilt from a separate checkout
and passed the four Raft parity targets again at 8 MiB.
[Archive parity run](measurements/archive-parity.txt)

## Changes excluded

- **Thread-confined reference counts.** The three prototypes use relaxed
  atomic loads and stores for local retains/releases and an explicit
  `publish()` before a synchronized handoff. The address-tag variant improved
  the single-worker medians by 8.9–13.3% and reduced shared atomic RMWs from
  about 716 to 2 per two-voter RawNode operation in a separate accounting
  build. Local references still update the count. With the local mode off,
  the address-tag build took 5.449 µs in four-worker OneNode, versus 5.279 µs
  for the previous implementation. The single-worker Raft fixtures did not
  publish an owner. A separate test exercised explicit publication and final
  release across threads.
- **Stack regression.** All three thread-confined variants failed the existing
  deep protobuf case with an 8 MiB stack, including when local mode was off.
  At 12 MiB the depth checks passed. In the Clang build the immediate
  `Message::_eo_proto_unmarshal` stack reservation grew from 312 to 792 bytes
  with address tagging and to 808 bytes after outlining the tagged path.
  [Raft timings](measurements/local-rc-address-bench.txt) · [RMW accounting](measurements/local-rc-accounting-summary.txt) · [Stack check](measurements/local-rc-stack-check.txt)
- **Cross-worker channel scheduling.** Replacing `defer` with `post`
  produced no convincing gain under forced cross-worker handoff and hurt
  shared-pool round trips. [Channel timings](measurements/channel-select.txt)
- **LTO.** The tested configuration regressed both RawNode cases.
  [LTO comparison](measurements/lto.txt)

Each reference-count [patch](patches) applies independently on the final Eo
branch. To reproduce the previous timing checkpoint, reverse-apply
`patches/final-pass.patch` in a throwaway checkout. The `channel-post.patch`
applies to that earlier checkout. The earlier stage logs use separate batches,
and some use different toolchain settings. Compare variants measured in the
same batch when attributing a change.

## Reproduction

The original timing host was Linux x86-64 on an Intel Xeon Platinum 8468.
The final batch used Clang 23.1.8, LLD, a Release build, Boost 1.92.0, fmt
12.2.1 and Go 1.26.10. Run from the repository root with those dependencies
available to CMake and Go.

```sh
git submodule update --init ports/raft/upstream/raft
cmake -S ports/raft -B build/raft -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld
cmake --build build/raft --target raft_unit raft_unit_raftpb raft_test_raftpb raft_test_interaction
(ulimit -s 8192; EOMAXPROCS=4 GOMAXPROCS=4 ctest --test-dir build/raft \
  --output-on-failure -R '^(unit|unit-raftpb|raftpb|interaction)$')
(cd ports/raft/upstream/raft && go test -c -o /tmp/raft-go .)
```

Copy the allocation-enabled `build/raft/tests/raft_unit` binary. For the
timing build only, remove the two standalone `countAlloc(size);` calls in
the Linux allocation hooks in `src/eo/testing.cpp` in a throwaway checkout
and rebuild `raft_unit`. Repeat for each Eo variant. The measurement driver
takes a timing binary and an allocation binary per label. For Go supply the
same binary for both. Pick an allowed run of four adjacent logical CPUs and
keep their SMT siblings free where possible. CPU 40 was the first CPU in the
original batch.

```sh
python3 ports/raft/research/compare.py --cpu 40 \
  go /tmp/raft-go /tmp/raft-go \
  wakeup /tmp/raft-wakeup-time /tmp/raft-wakeup-alloc \
  final /tmp/raft-final-time /tmp/raft-final-alloc
```

Run the reference-count patches in separate checkouts. Add `--local LABEL`
to enable `EO_BENCH_LOCAL_OWNER=1` for a labeled variant on one worker. Build separately with `-DEO_RC_ACCOUNTING` to count RMWs
and publications. Re-run the protobuf comparison at 8 MiB with the local
mode off to reproduce the regression. The [fixtures](fixtures) also hold
the isolated copy/drop, publication and channel/select probes.

## Stopping point

The final CPU samples attributed about 15% of leaf samples to allocation in
both workloads and 11.1% to futex/pthread synchronization in four-worker
OneNode. These are remaining costs. The study did not establish a further
change with a repeatable end-to-end win and passing parity. The final stack
can serve as a comparison point for future ports, with the AST ownership pass
and parity checks as the portions most directly reusable for upstream updates.
[Final profile](measurements/final-profile.txt)
