# etcd raft, in C++ with Eo

A literal C++ translation of [etcd raft](https://github.com/etcd-io/raft), `go.etcd.io/raft/v3`,
written with [Eo](../../README.md) and its
[translation rules](../../docs/TRANSLATION_RULES.md). It keeps
Go's semantics, so its behavior is raft's own, and it is checked against the Go package with raft's
own datadriven scenarios.

## Layout

- `upstream/raft` is raft at `v3.7.0`, a submodule, read only.
- `raft` holds the translation, and its tree mirrors `upstream/raft`: the Go package
  `go.etcd.io/raft/v3/quorum` is in `raft/quorum`, as `package.h` and one `.cpp` file per Go file,
  by the Packages rules. The build maps raft's module path to `raft`, so a translation includes
  `"go.etcd.io/raft/v3/quorum/package.h"`.
- `shim` holds the packages outside raft that are not translated but written over a C or C++
  library, or by hand from their Go sources, under their import paths, with the same Go API as far
  as raft uses it.
- `tools/gen_raftpb.py` generates `raft/raftpb/package.h` and `raft/raftpb/raft.pb.cpp` from
  `raft.pb.go`: the messages, their getters, each message's codec, and its String method. The rest
  of raftpb is translated by hand. The protobuf runtime under it, `google.golang.org/protobuf`
  v1.36.11, is in `shim`: `protowire` translated literally, and `proto` written from Go's fast path,
  so the encoding of every message is byte for byte Go's. String writes Go's single-line text format,
  with one space between fields; Go writes two when a hash of its binary is odd.
- `tests/<name>` holds a Go program, `main.go`, that uses upstream packages, and its translation in
  `tests/<name>/cpp`. The test builds both and requires the same stdout and exit code. `go.work`
  puts the test module and raft in one workspace.
- `tests/unit` runs the translations of raft's `_test.go` files, `raft/*_test.cpp`, against
  `go test` on the same tests. As `go test` does, it builds package raft again with them, as the
  library `raft_testing` with `RAFT_TESTING` defined, which declares the methods that the test files
  add to raft's types, so a program that is not a test does not have them. `unit-<package>` does the
  same for `tracker`, `raftpb`, `quorum`, `confchange`, and `rafttest`, from `raft/<package>/*_test.cpp`
  and the test main in `tests/unit/<package>`. Every `_test.go` file is translated, except
  `quorum/datadriven_test.go`, `confchange/datadriven_test.go`, and `interaction_test.go`. Those three
  run raft's datadriven scenarios, which `tests/quorum`, `tests/confchange`, and `tests/interaction`
  compare with Go instead. `TestProtoMemorySizes` is translated but not run, because it compares
  `unsafe.Sizeof` with Go's layout. In package `rafttest`, only `network.go` and `node.go` are
  translated in `raft/rafttest`. `tests/interaction` runs its own copy of the interaction
  environment.
- `tests/cluster` runs Go and C++ nodes in one cluster. `tests/cluster/node` is a raft node that
  reads commands on its standard input, and `tests/cluster/node/cpp` is its translation.
  `tests/cluster/main.go`, which is not translated, starts a process for each node, routes the
  messages that they send in protobuf's wire format, and drives them through schedules drawn from a
  seeded generator: ticks, proposals, elections, leadership transfers, configuration changes, log
  compaction and snapshots, and messages that are reordered, dropped, or duplicated. Each schedule
  runs on several assignments of languages to nodes, such as all Go, all C++, and mixed, and every
  node must give the same answer to every command in each. Every run must also stay safe and
  settle with all nodes agreeing.
- `tests/chaos` runs the same nodes concurrently in real time. Elections time out on raft's
  randomized timeouts, a ticker ticks every node, and a network delays, loses, and partitions
  messages at random, so no two runs are alike. The test cannot compare answers, so it checks
  properties: at most one leader per term, no two nodes applying different entries at one index,
  and, once the network heals, a leader that commits a new proposal with every node agreeing.

Packages are translated bottom-up, in the order of `go list -deps`. A Go form that the rules do not
cover goes to Eo first, as a rule with a parity case, and the translation follows the merged rule.

## Build

The port is a CMake project of its own, which builds against the Eo of the repository that holds it.
Eo's own build does not include it. From this directory:

```sh
git submodule update --init upstream/raft
cmake -S . -B build -G Ninja
cmake --build build -j 16
ctest --test-dir build -j 8 --output-on-failure
```

Go 1.26 must be on `PATH` for the tests. `-DEO_DIR=<path>` builds against another Eo checkout. A compile
job takes up to about 4 GB of memory.

### Ownership pass experiment

Configure with `-DCMAKE_EXPORT_COMPILE_COMMANDS=ON` and use a compatible `clang-query`:

```sh
python3 tools/optimize_ownership.py --build-dir build raft/node.cpp raft/raft.cpp
```

The pass emits a diff for directly resolved scalar protobuf getters and simple tail calls. It checks
getter bodies in the generated sources and uses the C++ AST to identify copies. Pass `--apply` to
write the changes. Run the same Go and C++ parity tests after applying the pass to a translated
checkout.

[Raft performance research](research/README.md) records the benchmark results,
optimization variants and reproduction steps.

## License

The translation is a derivative of etcd raft, so this directory is licensed under the
[Apache License 2.0](LICENSE), raft's license, and not under Eo's MIT license.
