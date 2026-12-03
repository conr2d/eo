# Parity cases

Each directory here is one behavioral parity case:

| File | Purpose |
| --- | --- |
| `main.go` | Go reference program. |
| `main.cpp` | C++ translation, written by following [the deterministic translation rules](../../docs/TRANSLATION_RULES.md). A case of several files has a `cpp` directory instead (see [Several files](#several-files)). |
| `expected.stdout` | Golden stdout, generated from `main.go`. |
| `stdin` | Optional. The standard input of both programs. |
| `expected.exitcode` | Golden exit status, present only when it is not 0. |
| `normalize.cmake` | Optional. A CMake script that rewrites `actual_stdout` before it is compared, for output that a translation cannot reproduce, such as the source positions and timings in a `testing` report. `expected.stdout` holds Go's output rewritten the same way. |
| `KNOWN_GAP` | Optional. Marks the C++ translation as a known gap. The first line names the one expected mismatch (`exitcode`, `stdout`, or `timeout`). The rest says why. |
| `KNOWN_GAP.<variant>` | Same as `KNOWN_GAP`, for a variant registered with `eo_add_parity_variant`. |
| `KNOWN_GAP.stdout`, `KNOWN_GAP.<variant>.stdout` | The exact stdout the C++ side writes, before it is killed for a `timeout` gap. Required for `stdout` and `timeout` gaps, and compared whenever present. |
| `KNOWN_GAP.exitcode`, `KNOWN_GAP.<variant>.exitcode` | The exact exit status the C++ side returns. Required for an `exitcode` gap, and allowed only for one. |

Only the Select, Defer, panic and recover, program termination, WaitGroup, Mutex, basic type, constant, package-level variable, pointer, boxed variable, function literal capture, function value, string, slice, map, channel, range loop, struct, defined type, interface, multiple result, error, formatted printing, evaluation order, switch statement, labeled statement, and package forms used here are frozen in the translation rules, and the goroutine launch shape where a case uses the canonical `[=]() mutable` thunk. Everything else in these translations is provisional. Do not copy those forms as canonical. A case that uses a provisional form says so in the first line of `main.cpp`.

## Tests

For a case `<name>`, CTest runs:

- `parity.<name>.cpp`: the C++ translation compared with the golden output.
- `parity.<name>.go`: the Go reference compared with the same golden output. It is registered only when CMake finds `go`.
- `parity.<name>.cpp.<variant>` and `parity.<name>.go.<variant>`: both sides run again under a different environment, for example `EOMAXPROCS=1` for C++ and `GOMAXPROCS=1` for Go.

Both sides are checked against the same golden files, so the C++ tests run without Go installed and the Go tests catch golden files that have gone stale.

Only stdout and the exit status are compared. Stderr is shown when a test fails but is not compared, because Go and Eo format panics differently. Programs run with no arguments, and with the case's `stdin` file, if it has one, as their standard input. Cases that need arguments are not supported yet.

A known-gap test passes only when the declared mismatch, and nothing else, occurs. It fails on a missing binary, a crash, or a different mismatch. Once the gap is fixed it fails with "known gap closed", which is the signal to delete the marker and its `.stdout` or `.exitcode` file. Markers are read when the test runs, so adding or removing one does not need a CMake reconfigure.

A gap also pins what the C++ side actually does, so a different wrong behavior does not pass for the known one. A `stdout` gap must print exactly `KNOWN_GAP.stdout`, and an `exitcode` gap must exit with exactly `KNOWN_GAP.exitcode`. A `timeout` gap must print exactly `KNOWN_GAP.stdout` before it is killed, and that output must also be a prefix of `expected.stdout`.

A crash that takes longer than `TIMEOUT` to terminate is reported as a timeout. A core dump handler such as apport can take 1 to 2 seconds per crash, so timeout gaps use `TIMEOUT 10`.

CTest only registers a Go test when `go env GOVERSION` runs at configure time and reports go1.22 or newer. The Go side sets `GOTOOLCHAIN=local`, so it never downloads a toolchain.

## Adding a case

1. Write `<name>/main.go`. Its output must be guaranteed by the Go specification and memory model: no scheduler-dependent ordering, no map iteration order, and no pseudo-random sequences.
2. Run `tests/parity/update-golden.sh <name>` to generate the golden files.
3. Write `<name>/main.cpp`, or the `cpp` directory of a case of several files, by following the canonical mappings literally. For a construct that is not frozen yet, use the closest documented shape and say so in the first line of `main.cpp`.
4. Add `eo_add_parity_case(<name>)` to `CMakeLists.txt`. A directory with a `main.go` that is not registered gets a configure warning and a failing `parity.<name>.unregistered` test.
5. If the translation cannot match Go yet, add `<name>/KNOWN_GAP` with the mismatch kind on the first line and the reason below, and list it under [Known gaps](#known-gaps). Add `KNOWN_GAP.stdout` for a `stdout` or `timeout` gap and `KNOWN_GAP.exitcode` for an `exitcode` gap, and give a `timeout` case `TIMEOUT 10`.

The Go module in this directory pins the language version (`go 1.22`), so semantics such as per-iteration loop variables do not depend on the installed toolchain. A case that needs a newer language feature says so in a `//go:build go1.N` line in its `main.go`, which gives that file the newer language version, and registers with `GO_VERSION 1.N`, so its Go test is skipped with an older toolchain rather than failing to build.

## Several files

A case can hold a Go program of several files or several packages, as `package_files` and `package_imports` do. Its packages are directories of `<name>` with import paths under this module, `github.com/conr2d/eo/tests/parity/<name>/...`, and both the golden files and the Go test build `go build ./<name>`, where a case of one file builds `./<name>/main.go`.

`go build` rejects a package directory that holds `.cpp` files, so the translation goes in `<name>/cpp`, which mirrors the Go package tree: the translation of `<name>/a/a.go` is `<name>/cpp/a/a.cpp`, with the package header `<name>/cpp/a/package.h` (see [Packages](../../docs/TRANSLATION_RULES.md#packages)). CMake builds every `.cpp` file under `<name>/cpp` into the case's program, and links the import path of `<name>` in its build directory to `<name>/cpp`, so `#include "github.com/conr2d/eo/tests/parity/<name>/a/package.h"` finds the header.

## Known gaps

There are no known gaps. List each new one here as `| Case | Mismatch | Marker |` with a link to its marker file, which gives the reason.
