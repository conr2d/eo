#!/usr/bin/env python3
"""Find conservative Eo ownership rewrites in a translated raft checkout.

Run with a Clang-compatible CMake compilation database. The default output is a
unified diff, and --apply writes the same changes to the supplied source files.
"""

import argparse
import concurrent.futures
import difflib
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
REPOSITORY = ROOT.parents[1]
RAFTPB = ROOT / "raft/raftpb/raft.pb.cpp"
SCALAR_TYPES = {"bool", "uint64_t", "EntryType", "MessageType", "ConfChangeType", "ConfChangeTransition"}

GETTER = re.compile(
    r"^auto (\w+)::(Get\w+)\(ptr<\1> x\) -> (\w+) \{\n"
    r"  if \(x != nullptr && x->(\w+) != nullptr\) \{\n"
    r"    return \*x->\4;\n"
    r"  \}\n  return (?:0|false|\w+_\w+);\n\}", re.MULTILINE
)
NOTE = re.compile(r'^(.+):(\d+):(\d+): note: "(borrow|move)" binds here$')
MARK = re.compile(r"^\s*\|\s*(\^~*)\s*$")
TAIL = re.compile(r"\s*(?:return|co_return\s+co_await)\s+(?:\w+::)*\w+\(([\w, ]*)\);\s*")
RAFT_COROUTINE = 'hasName("::go_etcd_io_raft_v3::node::stepWithWaitOption")'


def match(name, *patterns):
    return f"{name}({','.join(patterns)})"


def matchers():
    # Only consider generated bodies which read a single scalar field and have no calls,
    # writes, or aliases that could survive the call.
    names = [
        json.dumps(f"::go_etcd_io_raft_v3_raftpb::{owner}::{getter}")
        for owner, getter, result, _ in GETTER.findall(RAFTPB.read_text())
        if result in SCALAR_TYPES
    ]
    if not names:
        raise ValueError(f"no generated read-only scalar getters in {RAFTPB}")

    def copy_of(operand):
        return match("ignoringImplicit", match("cxxConstructExpr",
            "hasDeclaration(cxxConstructorDecl(isCopyConstructor()))",
            match("hasArgument", "0", match("ignoringImplicit", operand))))

    borrow_call = 'callExpr(callee(functionDecl(hasName("::eo::borrow"))))'
    bound_borrow = match("declRefExpr", match("to",
        match("varDecl", match("hasInitializer", match("ignoringImplicit", borrow_call)))))
    borrowed_operand = match("expr", match("unless", bound_borrow)) + '.bind("borrow")'
    borrow = match("callExpr", "isExpansionInMainFile()",
        match("callee", match("cxxMethodDecl", match("hasAnyName", *names))),
        match("hasArgument", "0", copy_of(borrowed_operand)))

    # A single tail statement has no deferred work or later uses. Check both ends
    # of the copy: the source is a by-value parameter and the destination is ptr.
    param = "parmVarDecl(unless(hasType(referenceType())),unless(hasType(qualType(isConstQualified()))))"
    argument = copy_of(match("declRefExpr", match("to", param)) + '.bind("move")')
    destination = 'parmVarDecl(hasType(qualType(hasDeclaration(classTemplateSpecializationDecl(hasName("::eo::ptr"))))))'
    moves = []
    for statement, parent in (("returnStmt", "functionDecl"), ("coreturnStmt", "coroutineBodyStmt")):
        body = f"compoundStmt(statementCountIs(1),hasParent({parent}()))"
        tail = f"hasAncestor({statement}(hasParent({body})))"
        # A call refers to its declaration, which can precede the coroutine body.
        # Check the corresponding definition and the absence of overloads separately.
        callee = (f"callee(cxxMethodDecl({RAFT_COROUTINE}))"
                  if statement == "coreturnStmt" else "callee(functionDecl())")
        moves.append(match("callExpr", "isExpansionInMainFile()", callee, tail,
            "unless(hasAncestor(cxxMethodDecl(ofClass(cxxRecordDecl(isLambda())))))",
            match("forEachArgumentWithParam", argument, destination)))
    declarations = f'cxxMethodDecl({RAFT_COROUTINE}).bind("declaration")'
    definitions = (f'cxxMethodDecl({RAFT_COROUTINE},isDefinition(),isExpansionInMainFile(),'
                   'hasBody(coroutineBodyStmt())).bind("coroutine")')
    return borrow, *moves, declarations, definitions


def rewrite(file, output):
    lines = file.read_text().splitlines(keepends=True)
    diagnostics = output.splitlines()
    declarations = {line for line in diagnostics if 'note: "declaration" binds here' in line}
    definitions = {diagnostics[i + 1] for i, note in enumerate(diagnostics[:-1])
                   if 'note: "coroutine" binds here' in note}
    verified_coroutine = (
        len(declarations) == 2 and len(definitions) == 1
        and re.search(r"\| auto node::stepWithWaitOption\(", next(iter(definitions)))
    )
    edits = {}
    for i, note in enumerate(diagnostics[:-2]):
        found = NOTE.fullmatch(note)
        marker = MARK.fullmatch(diagnostics[i + 2])
        if not found or not marker or Path(found[1]).resolve() != file:
            continue
        row, column = int(found[2]) - 1, int(found[3]) - 1
        mode = found[4]
        line = lines[row]
        if not line.isascii() or "\t" in line:
            continue
        end = column + len(marker[1])
        operand = line[column:end]
        if mode == "borrow":
            if not re.search(r"::Get\w+\(\s*$", line[:column]) or not re.match(r"\s*\)", line[end:]):
                continue
            if not re.fullmatch(r"[\w:>.,+*()\- ]+", operand) or operand.count("(") != operand.count(")"):
                continue
        else:
            call = TAIL.fullmatch(line)
            if line.lstrip().startswith("co_return") and not verified_coroutine:
                continue
            if not call or not re.fullmatch(r"[A-Za-z_]\w*", operand):
                continue
            if [arg.strip() for arg in call[1].split(",")].count(operand) != 1:
                continue
        # Either transform can remove a copy, but borrowing preserves the existing owner.
        key = row, column, end
        if key not in edits or mode == "borrow":
            edits[key] = mode
    for (row, start, end), mode in sorted(edits.items(), reverse=True):
        line = lines[row]
        helper = "eo::borrow" if mode == "borrow" else "std::move"
        lines[row] = f"{line[:start]}{helper}({line[start:end]}){line[end:]}"
    return "".join(lines), edits.values()


def optimize(file, query, build, patterns):
    command = [query, "-p", str(build), str(file), "--extra-arg=-w", "-c", "set bind-root false"]
    for pattern in patterns:
        command += ["-c", f"match {pattern}"]
    output = subprocess.run(command, capture_output=True, text=True, check=False)
    if output.returncode or "Error parsing matcher" in output.stdout:
        raise RuntimeError(f"{file}: {output.stderr}{output.stdout}")
    return rewrite(file, output.stdout)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", required=True, type=Path, help="directory containing compile_commands.json")
    parser.add_argument("--clang-query", default="clang-query")
    parser.add_argument("--apply", action="store_true")
    parser.add_argument("sources", nargs="+", type=Path)
    args = parser.parse_args()
    patterns = matchers()
    files = [source.resolve() for source in args.sources]
    total = {"borrow": 0, "move": 0}
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        futures = [pool.submit(optimize, file, args.clang_query, args.build_dir.resolve(), patterns) for file in files]
        changes = [future.result() for future in futures]
    for file, (revised, modes) in zip(files, changes):
        original = file.read_text()
        if args.apply and original != revised:
            file.write_text(revised)
        elif original != revised:
            name = file.relative_to(REPOSITORY)
            print("".join(difflib.unified_diff(original.splitlines(keepends=True), revised.splitlines(keepends=True),
                                               f"a/{name}", f"b/{name}")), end="")
        for mode in modes:
            total[mode] += 1
    print(f'{total["borrow"]} borrow, {total["move"]} move', file=sys.stderr)


if __name__ == "__main__":
    main()
