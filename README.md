# etcd raft, in C++ with Eo

A literal C++ translation of [etcd raft](https://github.com/etcd-io/raft), `go.etcd.io/raft/v3`,
written with [Eo](https://github.com/conr2d/eo) and its
[translation rules](https://github.com/conr2d/eo/blob/main/docs/TRANSLATION_RULES.md). It keeps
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
- `tests/<name>` holds a Go program, `main.go`, that uses upstream packages, and its translation in
  `tests/<name>/cpp`. The test builds both and requires the same stdout and exit code. `go.work`
  puts the test module and raft in one workspace.

Packages are translated bottom-up, in the order of `go list -deps`. A Go form that the rules do not
cover goes to Eo first, as a rule with a parity case, and the translation follows the merged rule.

## Build

```sh
git submodule update --init
cmake -S . -B build -G Ninja -DEO_DIR=../eo
cmake --build build -j 16
ctest --test-dir build -j 8 --output-on-failure
```

Go 1.26 must be on `PATH` for the tests.
