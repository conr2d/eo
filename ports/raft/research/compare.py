"""Compare warmed Raft runs with identical affinity and worker counts."""

import argparse
import os
from pathlib import Path
import random
import re
from statistics import median
import subprocess


CASES = (
    (1, "^BenchmarkRawNode$", 2),
    (1, "^BenchmarkOneNode$", 1),
    (4, "^BenchmarkOneNode$", 1),
)
TIMING = re.compile(r"^(Benchmark\S+)\s+\d+\s+([\d.]+) ns/op", re.MULTILINE)


def run(binary, cpu, workers, pattern, allocations=False, local=False):
    command = [
        "taskset", "-c", f"{cpu}-{cpu + workers - 1}", binary, "-test.run=^$",
        f"-test.bench={pattern}", f"-test.benchtime={'200ms' if allocations else '250ms'}",
    ]
    if allocations:
        command.append("-test.benchmem")
    env = dict(os.environ, EOMAXPROCS=str(workers), GOMAXPROCS=str(workers))
    env.pop("EO_BENCH_LOCAL_OWNER", None)
    if local:
        env["EO_BENCH_LOCAL_OWNER"] = "1"
    return subprocess.check_output(command, env=env, text=True, timeout=90)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpu", type=int, required=True, help="first of four adjacent logical CPUs")
    parser.add_argument("--trials", type=int, default=7, help="measured trials after one warm-up")
    parser.add_argument("--local", action="append", default=[], metavar="LABEL",
                        help="enable thread-confined counting for this label on one worker only")
    parser.add_argument("binaries", nargs="+", metavar="LABEL TIME_BINARY ALLOC_BINARY")
    args = parser.parse_args()
    if args.trials < 1 or len(args.binaries) % 3:
        parser.error("Supply positive trial count and complete label/timing/allocation triples")
    variants = {}
    for start in range(0, len(args.binaries), 3):
        label, timing, allocations = args.binaries[start:start + 3]
        if label in variants:
            parser.error(f"Duplicate label: {label}")
        variants[label] = (Path(timing).resolve(), Path(allocations).resolve())
    if not set(args.local) <= variants.keys():
        parser.error("--local requires a label present in the binary list")

    rng = random.Random(837650)
    for workers, pattern, expected_rows in CASES:
        labels = [label for label in variants if workers == 1 or label not in args.local]
        if not labels:
            continue
        samples = {}
        for trial in range(args.trials + 1):
            order = labels.copy()
            rng.shuffle(order)
            for label in order:
                output = run(variants[label][0], args.cpu, workers, pattern, local=label in args.local)
                rows = TIMING.findall(output)
                if len(rows) != expected_rows:
                    raise RuntimeError(f"Unexpected benchmark output from {label}:\n{output}")
                if trial:
                    for name, ns in rows:
                        samples.setdefault((name, label), []).append(float(ns))
        for name in sorted({name for name, _ in samples}):
            for label in labels:
                values = samples[name, label]
                print(f"{workers} {name} {label} {median(values):.1f} ns/op "
                      f"[{min(values):.1f}, {max(values):.1f}]", flush=True)
        for label in labels:
            output = run(variants[label][1], args.cpu, workers, pattern,
                         allocations=True, local=label in args.local)
            print(label, *[line for line in output.splitlines() if line.startswith("Benchmark")],
                  sep="\n", flush=True)


if __name__ == "__main__":
    main()
