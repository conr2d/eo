#!/usr/bin/env python3
"""Generates the C++ of raftpb's generated code, raft.pb.go, as protoc-gen-go generates the Go.

raft.pb.go is generated from raft.proto, and most of it builds descriptors for reflection, which
the proto shim does not have. This script reads the Go struct, enum, and getter declarations from
raft.pb.go and writes:

- raft/raftpb/package.h, the package header, with the declarations of every file of the package:
  the generated types, and the methods and functions of alias.go, confchange.go, confstate.go, and
  util.go, which are translated by hand and declared here;
- raft/raftpb/raft.pb.cpp, the methods of the generated types, and each message's codec: the size,
  append, unmarshal, merge, and equal functions that Go's internal/impl derives from the descriptor
  at init, over the field coders of the protoimpl shim, in field-number order.

Usage: tools/gen_raftpb.py (from the repository root)
"""

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "upstream/raft/raftpb/raft.pb.go"
OUT = ROOT / "raft/raftpb"
NS = "go_etcd_io_raft_v3_raftpb"

go = SRC.read_text()


def comments_before(lines, i):
    """The // comment lines directly above line i, without indentation."""
    out = []
    j = i - 1
    while j >= 0 and lines[j].strip().startswith("//"):
        out.insert(0, lines[j].strip())
        j -= 1
    return out


lines = go.split("\n")

# Enums: type T int32, its constants with trailing comments, and its getters' default.
enums = []
for i, line in enumerate(lines):
    m = re.match(r"^type (\w+) int32$", line)
    if not m:
        continue
    name = m.group(1)
    doc = comments_before(lines, i)
    values = []
    k = i + 1
    while not lines[k].startswith("const ("):
        k += 1
    k += 1
    while lines[k] != ")":
        cm = re.match(r"^\t(\w+)\s+" + name + r" = (-?\d+)(\s*//.*)?$", lines[k])
        if cm:
            values.append((cm.group(1), int(cm.group(2)), (cm.group(3) or "").strip()))
        k += 1
    enums.append({"name": name, "doc": doc, "values": values})


# Messages: the struct fields in declaration order, with comments and tags.
KIND_RE = re.compile(r'protobuf:"(\w+),(\d+),(opt|rep),name=(\w+)(?:,json=\w+)?(?:,enum=[\w.]+)?"')
messages = []
for i, line in enumerate(lines):
    m = re.match(r"^type (\w+) struct \{$", line)
    if not m:
        continue
    name = m.group(1)
    doc = comments_before(lines, i)
    fields = []
    k = i + 1
    pending = []
    while lines[k] != "}":
        s = lines[k].strip()
        if s.startswith("//"):
            pending.append(s)
        else:
            fm = re.match(r"^(\w+)\s+(\S+)\s*(`.*`)?$", s)
            fname, ftype, tag = fm.group(1), fm.group(2), fm.group(3)
            f = {"name": fname, "gotype": ftype, "tag": tag[1:-1] if tag else None, "doc": pending}
            pending = []
            km = KIND_RE.search(tag or "")
            if km:
                f["wire"], f["num"], f["card"] = km.group(1), int(km.group(2)), km.group(3)
            fields.append(f)
        k += 1
    messages.append({"name": name, "doc": doc, "fields": fields})

# Getter defaults for enum fields.
enum_default = {}
for m in re.finditer(r"func \(x \*(\w+)\) Get(\w+)\(\) (\w+) \{\n.*\n.*\n\t\}\n\treturn (\w+)\n\}", go):
    enum_default[(m.group(1), m.group(2))] = m.group(4)

enum_names = {e["name"] for e in enums}
field_names = {m["name"]: {f["name"] for f in m["fields"]} for m in messages}
msg_names = {m["name"] for m in messages}


def cpp_type(gotype, hidden=()):
    """The C++ type of a field. A type named like a field of the struct is hidden by the member in
    the struct's scope, so it is qualified."""

    def q(t):
        return f"_eo_package::{t}" if t in hidden else t

    if gotype == "protoimpl.MessageState":
        return "protoimpl::MessageState"
    if gotype == "protoimpl.UnknownFields":
        return "protoimpl::UnknownFields"
    if gotype == "protoimpl.SizeCache":
        return "protoimpl::SizeCache"
    if gotype == "*uint64":
        return "ptr<uint64_t>"
    if gotype == "*bool":
        return "ptr<bool>"
    if gotype == "[]byte":
        return "slice<uint8_t>"
    if gotype == "[]uint64":
        return "slice<uint64_t>"
    if gotype.startswith("[]*"):
        return f"slice<ptr<{q(gotype[3:])}>>"
    if gotype.startswith("*") and gotype[1:] in enum_names | msg_names:
        return f"ptr<{q(gotype[1:])}>"
    raise SystemExit(f"unknown field type {gotype}")


def kind(f):
    t = f["gotype"]
    if t == "*uint64":
        return "Uint64Ptr"
    if t == "*bool":
        return "BoolPtr"
    if t == "[]byte":
        return "Bytes"
    if t == "[]uint64":
        return "Uint64Slice"
    if t.startswith("[]*"):
        return "MessageSlice"
    if t[1:] in enum_names:
        return "EnumPtr"
    if t[1:] in msg_names:
        return "Message"
    raise SystemExit(f"no coder for {t}")


WIRETYPE = {"Uint64Ptr": 0, "BoolPtr": 0, "EnumPtr": 0, "Uint64Slice": 0, "Bytes": 2, "Message": 2, "MessageSlice": 2}


def wiretag(f):
    return (f["num"] << 3) | WIRETYPE[kind(f)]


def tagsize(f):
    v = f["num"] << 3
    n = 1
    while v >= 0x80:
        v >>= 7
        n += 1
    return n


def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def getter(msg, f):
    """The C++ result type and default of field f's getter."""
    k = kind(f)
    t = f["gotype"]
    hidden = field_names[msg]
    if k == "Uint64Ptr":
        return "uint64_t", "0"
    if k == "BoolPtr":
        return "bool", "false"
    if k == "EnumPtr":
        return cpp_type(t, hidden)[4:-1], enum_default[(msg, f["name"])]
    return cpp_type(t, hidden), "nullptr"


# Declarations of the hand-translated files, in file order, by type.
HAND_METHODS = {
    "ConfChange": [
        ("confchange.go", "// AsV2 returns a V2 configuration change carrying out the same operation.",
         "static auto AsV2(ptr<ConfChange> c) -> ptr<ConfChangeV2>;", "AsV2"),
        ("confchange.go", "// AsV1 returns the ConfChange and true.",
         "static auto AsV1(ptr<ConfChange> c) -> std::tuple<ptr<ConfChange>, bool>;", "AsV1"),
    ],
    "ConfChangeV2": [
        ("confchange.go", "// AsV2 is the identity.", "static auto AsV2(ptr<ConfChangeV2> c) -> ptr<ConfChangeV2>;", "AsV2"),
        ("confchange.go", "// AsV1 returns nil and false.",
         "static auto AsV1(ptr<ConfChangeV2> c) -> std::tuple<ptr<ConfChange>, bool>;", "AsV1"),
        ("confchange.go",
         "// EnterJoint returns two bools. The second bool is true if and only if this\n"
         "// config change will use Joint Consensus, which is the case if it contains more\n"
         "// than one change or if the use of Joint Consensus was requested explicitly.\n"
         "// The first bool can only be true if second one is, and indicates whether the\n"
         "// Joint State will be left automatically.",
         "static auto EnterJoint(ptr<ConfChangeV2> c) -> std::tuple<bool, bool>;", "EnterJoint"),
        ("confchange.go",
         "// LeaveJoint is true if the configuration change leaves a joint configuration.\n"
         "// This is the case if the ConfChangeV2 is zero, with the possible exception of\n"
         "// the Context field.",
         "static auto LeaveJoint(ptr<ConfChangeV2> c) -> bool;", "LeaveJoint"),
    ],
    "ConfState": [
        ("confstate.go",
         "// Equivalent returns a nil error if the inputs describe the same configuration.\n"
         "// On mismatch, returns a descriptive error showing the differences.",
         "static auto Equivalent(ptr<ConfState> cs, ptr<ConfState> cs2) -> error;", "Equivalent"),
    ],
}

ALIAS_CONSTS = re.findall(r"^\t(\w+)\s+(?:\w+\s+)?= (\w+)$", (ROOT / "upstream/raft/raftpb/alias.go").read_text(), re.M)


def enum_type_of(const):
    for e in enums:
        for v in e["values"]:
            if v[0] == const:
                return e["name"], v[1]
    raise SystemExit(f"unknown constant {const}")


def gen_header():
    o = []
    w = o.append
    w("#pragma once")
    w("")
    w("// Generated by tools/gen_raftpb.py from raft.pb.go; DO NOT EDIT.")
    w("")
    for h in ["eo/fmt.h", "eo/slices.h", "eo/strconv.h", "eo/strings.h", "eo/struct.h"]:
        w(f"#include <{h}>")
    w("")
    for h in ["cstdint", "string", "string_view", "tuple"]:
        w(f"#include <{h}>")
    w("")
    for h in ["encoding/protowire", "proto", "reflect/protoreflect", "runtime/protoimpl"]:
        w(f'#include "google.golang.org/protobuf/{h}/package.h"')
    w("")
    w("using namespace eo;")
    w("")
    w(f"namespace {NS} {{")
    w("")
    w(f"namespace _eo_package = ::{NS};")
    w("namespace protowire = ::google_golang_org_protobuf_encoding_protowire;")
    w("namespace proto = ::google_golang_org_protobuf_proto;")
    w("namespace protoreflect = ::google_golang_org_protobuf_reflect_protoreflect;")
    w("namespace protoimpl = ::google_golang_org_protobuf_runtime_protoimpl;")
    w("")
    # Forward declarations, in file order: confchange.go, then raft.pb.go.
    w("struct ConfChangeI;")
    for e in enums:
        w(f"struct {e['name']};")
    for m in messages:
        w(f"struct {m['name']};")
    w("")
    w("// ConfChangeI abstracts over ConfChangeV2 and (legacy) ConfChange to allow")
    w("// treating them in a unified manner.")
    w("struct ConfChangeI : interface<ConfChangeI> {")
    w("  using interface::interface;")
    w('  static constexpr std::string_view _eo_name = "raftpb.ConfChangeI";')
    w("")
    w("  // AsV2 should always return a non-nil object")
    w("  auto AsV2() const -> ptr<ConfChangeV2>;")
    w("  // AsV1 should always return a non-nil object")
    w("  auto AsV1() const -> std::tuple<ptr<ConfChange>, bool>;")
    w("")
    w('  using _eo_methods = eo::methods<eo::method<&ConfChangeI::AsV2, "AsV2">, eo::method<&ConfChangeI::AsV1, "AsV1">>;')
    w("};")
    w("")
    for e in enums:
        for d in e["doc"]:
            w(d)
        n = e["name"]
        w(f"struct {n} : eo::defined<{n}, int32_t> {{")
        w("  using defined::defined;")
        w(f'  static constexpr std::string_view _eo_name = "raftpb.{n}";')
        w("")
        w(f"  static auto Enum({n} x) -> ptr<{n}>;")
        w(f"  static auto String({n} x) -> std::string;")
        w("")
        w(f'  using _eo_methods = eo::methods<eo::method<&{n}::Enum, "Enum">, eo::method<&{n}::String, "String">>;')
        w("};")
        w("")
    for m in messages:
        n = m["name"]
        for d in m["doc"]:
            w(d)
        w(f"struct {n} {{")
        w(f'  static constexpr std::string_view _eo_name = "raftpb.{n}";')
        w("")
        for f in m["fields"]:
            for d in f["doc"]:
                w("  " + d)
            field_type = cpp_type(f["gotype"], field_names[n])
            if n in {"Entry", "Message", "HardState"} and "num" in f:
                if kind(f) in {"Uint64Ptr", "BoolPtr", "EnumPtr"}:
                    field_type = f"protoimpl::ScalarField<{field_type[4:-1]}>"
            w(f"  {field_type} {f['name']}{{}};")
        w("")
        tags = ", ".join("{.tag = " + cstr(f["tag"]) + "}" if f["tag"] else "{}" for f in m["fields"])
        w(f"  static constexpr eo::field _eo_fields[] = {{{tags}}};")
        w("")
        w(f"  auto operator==(const {n}&) const -> bool = delete;")
        w("")
        methods = []
        for file, doc, decl, mname in HAND_METHODS.get(n, []):
            if file < "raft.pb.go":
                for d in doc.split("\n"):
                    w("  " + d)
                w("  " + decl)
                methods.append(mname)
        w(f"  static void Reset(ptr<{n}> x);")
        w(f"  static auto String(ptr<{n}> x) -> std::string;")
        w(f"  static void ProtoMessage(ptr<{n}>);")
        w(f"  static auto ProtoReflect(ptr<{n}> x) -> protoreflect::Message;")
        methods += ["Reset", "String", "ProtoMessage", "ProtoReflect"]
        for f in m["fields"]:
            if "num" not in f:
                continue
            rt, _ = getter(n, f)
            w(f"  static auto Get{f['name']}(ptr<{n}> x) -> {rt};")
            methods.append("Get" + f["name"])
        for file, doc, decl, mname in HAND_METHODS.get(n, []):
            if file > "raft.pb.go":
                for d in doc.split("\n"):
                    w("  " + d)
                w("  " + decl)
                methods.append(mname)
        w("")
        w("  // The codec of Go's internal/impl for this message (see the protoimpl shim).")
        w(f"  static auto _eo_proto_size(ptr<{n}> x) -> int64_t;")
        w(f"  static auto _eo_proto_append(slice<uint8_t> b, ptr<{n}> x) -> slice<uint8_t>;")
        w(f"  static auto _eo_proto_unmarshal(slice<uint8_t> b, ptr<{n}> x, int64_t depth) -> error;")
        w(f"  static void _eo_proto_merge(ptr<{n}> dst, ptr<{n}> src);")
        w(f"  static auto _eo_proto_equal(ptr<{n}> x, ptr<{n}> y) -> bool;")
        w(f"  static void _eo_proto_text(protoimpl::TextEncoder& e, ptr<{n}> x);")
        w("")
        entries = [f'eo::method<&{n}::{mn}, "{mn}">' for mn in methods]
        w("  using _eo_methods = eo::methods<" + ",\n    ".join(entries) + ">;")
        w("};")
        w("")
    # Constants of defined types, in file order: alias.go, then raft.pb.go.
    for cname, target in ALIAS_CONSTS:
        t, v = enum_type_of(target)
        w(f"inline constexpr {t} {cname} = {t}{{{v}}};")
    w("")
    for e in enums:
        for vname, v, comment in e["values"]:
            w(f"inline constexpr {e['name']} {vname} = {e['name']}{{{v}}};" + (f" {comment}" if comment else ""))
        w("")
    w("inline auto ConfChangeI::AsV2() const -> ptr<ConfChangeV2> {")
    w("  return _eo_call<&ConfChangeI::AsV2>();")
    w("}")
    w("")
    w("inline auto ConfChangeI::AsV1() const -> std::tuple<ptr<ConfChange>, bool> {")
    w("  return _eo_call<&ConfChangeI::AsV1>();")
    w("}")
    w("")
    # Function prototypes, in file order.
    w("auto MarshalConfChange(ConfChangeI c) -> std::tuple<EntryType, slice<uint8_t>, error>;")
    w("auto ConfChangesFromString(std::string s) -> std::tuple<slice<ptr<ConfChangeSingle>>, error>;")
    w("auto ConfChangesToString(slice<ptr<ConfChangeSingle>> ccs) -> std::string;")
    w("auto EnsureConfState(ptr<ConfState> cs) -> ptr<ConfState>;")
    w("auto EnsureSnapshotMetadata(ptr<SnapshotMetadata> m) -> ptr<SnapshotMetadata>;")
    w("auto EnsureSnapshot(ptr<Snapshot> s) -> ptr<Snapshot>;")
    w("")
    # Package-level variables: the enum value maps.
    for e in enums:
        w(f"// Enum value maps for {e['name']}.")
        w(f"inline map<int32_t, std::string> {e['name']}_name{{}};")
        w(f"inline map<std::string, int32_t> {e['name']}_value{{}};")
    w("")
    w("inline func<> eo_init() {")
    for e in enums:
        names = ", ".join(f"{{{v}, {cstr(vn[len(e['name']) + 1:])}s}}" for vn, v, _ in e["values"])
        vals = ", ".join(f"{{{cstr(vn[len(e['name']) + 1:])}s, {v}}}" for vn, v, _ in e["values"])
        w(f"  {e['name']}_name = map<int32_t, std::string>::of({{{names}}});")
        w(f"  {e['name']}_value = map<std::string, int32_t>::of({{{vals}}});")
    w("  co_return;")
    w("}")
    w("")
    w(f"}} // namespace {NS}")
    return "\n".join(o) + "\n"


def gen_source():
    o = []
    w = o.append
    w("// Code generated by protoc-gen-go. DO NOT EDIT.")
    w("// versions:")
    w("// \tprotoc-gen-go v1.36.11")
    w("// \tprotoc        v6.33.1")
    w("// source: raft.proto")
    w("")
    w("// Translated by tools/gen_raftpb.py; DO NOT EDIT.")
    w("")
    w('#include "go.etcd.io/raft/v3/raftpb/package.h"')
    w("")
    w(f"namespace {NS} {{")
    w("")
    for e in enums:
        n = e["name"]
        w(f"auto {n}::Enum({n} x) -> ptr<{n}> {{")
        w(f"  auto p = eo::New<{n}>();")
        w("  *p = x;")
        w("  return p;")
        w("}")
        w("")
        w(f"auto {n}::String({n} x) -> std::string {{")
        w(f"  return protoimpl::EnumStringOf({n}_name, x);")
        w("}")
        w("")
    for m in messages:
        n = m["name"]
        pf = sorted([f for f in m["fields"] if "num" in f], key=lambda f: f["num"])
        w(f"void {n}::Reset(ptr<{n}> x) {{")
        w(f"  *x = {n}{{}};")
        w("}")
        w("")
        w(f"auto {n}::String(ptr<{n}> x) -> std::string {{")
        w("  return protoimpl::MessageStringOf(x);")
        w("}")
        w("")
        w(f"void {n}::ProtoMessage(ptr<{n}>) {{}}")
        w("")
        w(f"auto {n}::ProtoReflect(ptr<{n}> x) -> protoreflect::Message {{")
        w("  return protoimpl::MessageStateOf(x);")
        w("}")
        w("")
        for f in m["fields"]:
            if "num" not in f:
                continue
            rt, dflt = getter(n, f)
            k = kind(f)
            w(f"auto {n}::Get{f['name']}(ptr<{n}> x) -> {rt} {{")
            if k in ("Uint64Ptr", "BoolPtr", "EnumPtr"):
                w(f"  if (x != nullptr && x->{f['name']} != nullptr) {{")
                w(f"    return *x->{f['name']};")
            else:
                w("  if (x != nullptr) {")
                w(f"    return x->{f['name']};")
            w("  }")
            w(f"  return {dflt};")
            w("}")
            w("")
        # text: the fields in declaration order, as prototext's order.IndexNameFieldOrder.
        w(f"void {n}::_eo_proto_text(protoimpl::TextEncoder& e, ptr<{n}> x) {{")
        w("  if (x == nullptr) {")
        w("    return;")
        w("  }")
        for f in m["fields"]:
            if "num" not in f:
                continue
            k, fn = kind(f), f["name"]
            tn = cstr(re.search(r"name=([A-Za-z0-9_]+)", f["tag"]).group(1))
            if k == "Uint64Slice":
                w(f"  for (auto [_, v] : eo::range(x->{fn})) {{")
                w(f"    e.WriteName({tn});")
                w("    e.WriteUint(v);")
                w("  }")
                continue
            if k == "MessageSlice":
                w(f"  for (auto [_, v] : eo::range(x->{fn})) {{")
                w(f"    e.WriteName({tn});")
                w("    e.StartMessage();")
                w(f"    _eo_package::{f['gotype'][3:]}::_eo_proto_text(e, v);")
                w("    e.EndMessage();")
                w("  }")
                continue
            w(f"  if (x->{fn} != nullptr) {{")
            w(f"    e.WriteName({tn});")
            if k == "Uint64Ptr":
                w(f"    e.WriteUint(*x->{fn});")
            elif k == "BoolPtr":
                w(f"    e.WriteBool(*x->{fn});")
            elif k == "EnumPtr":
                w(f"    e.WriteLiteral({f['gotype'][1:]}::String(*x->{fn}));")
            elif k == "Bytes":
                w(f"    e.WriteString(eo::string_from_bytes(x->{fn}));")
            else:
                t = f["gotype"][1:]
                w("    e.StartMessage();")
                w(f"    _eo_package::{t}::_eo_proto_text(e, x->{fn});")
                w("    e.EndMessage();")
            w("  }")
        w("  protoimpl::marshalUnknown(e, x->unknownFields);")
        w("}")
        w("")
        # size
        w(f"auto {n}::_eo_proto_size(ptr<{n}> x) -> int64_t {{")
        w("  if (x == nullptr) {")
        w("    return 0;")
        w("  }")
        w("  int64_t size = 0;")
        for f in pf:
            k, fn = kind(f), f["name"]
            if k in ("Uint64Ptr", "BoolPtr", "EnumPtr", "Bytes", "Message"):
                w(f"  if (x->{fn} != nullptr) {{")
                w(f"    size += protoimpl::size{k if k != 'Message' else 'MessageInfo'}(x->{fn}, {tagsize(f)});")
                w("  }")
            elif k == "Uint64Slice":
                w(f"  size += protoimpl::sizeUint64Slice(x->{fn}, {tagsize(f)});")
            else:
                w(f"  size += protoimpl::sizeMessageSliceInfo(x->{fn}, {tagsize(f)});")
        w("  size += eo::len(x->unknownFields);")
        w("  return size;")
        w("}")
        w("")
        # append
        w(f"auto {n}::_eo_proto_append(slice<uint8_t> b, ptr<{n}> x) -> slice<uint8_t> {{")
        w("  if (x == nullptr) {")
        w("    return b;")
        w("  }")
        for f in pf:
            k, fn = kind(f), f["name"]
            if k in ("Uint64Ptr", "BoolPtr", "EnumPtr", "Bytes", "Message"):
                w(f"  if (x->{fn} != nullptr) {{")
                w(f"    b = protoimpl::append{k if k != 'Message' else 'MessageInfo'}(b, x->{fn}, {wiretag(f)});")
                w("  }")
            elif k == "Uint64Slice":
                w(f"  b = protoimpl::appendUint64Slice(b, x->{fn}, {wiretag(f)});")
            else:
                w(f"  b = protoimpl::appendMessageSliceInfo(b, x->{fn}, {wiretag(f)});")
        w("  b = eo::append_slice(b, x->unknownFields);")
        w("  return b;")
        w("}")
        w("")
        # unmarshal
        w(f"auto {n}::_eo_proto_unmarshal(slice<uint8_t> b, ptr<{n}> x, int64_t depth) -> error {{")
        w("  return protoimpl::unmarshalPointer(b, x, depth,")
        w("    [&](protowire::Number num, protowire::Type wtyp, slice<uint8_t> b, int64_t depth) -> std::tuple<int64_t, error> {")
        w("      (void)depth;")
        w("      switch (int32_t(num)) {")
        for f in pf:
            k, fn = kind(f), f["name"]
            w(f"      case {f['num']}:")
            if k == "Message":
                w(f"        return protoimpl::consumeMessageInfo(b, x->{fn}, wtyp, depth);")
            elif k == "MessageSlice":
                w(f"        return protoimpl::consumeMessageSliceInfo(b, x->{fn}, wtyp, depth);")
            else:
                w(f"        return protoimpl::consume{k}(b, x->{fn}, wtyp);")
        w("      default:")
        w("        return {0, protoimpl::errUnknown};")
        w("      }")
        w("    });")
        w("}")
        w("")
        # merge
        w(f"void {n}::_eo_proto_merge(ptr<{n}> dst, ptr<{n}> src) {{")
        w("  if (src == nullptr) {")
        w("    return;")
        w("  }")
        for f in pf:
            k, fn = kind(f), f["name"]
            if k in ("Uint64Ptr", "BoolPtr", "EnumPtr"):
                w(f"  protoimpl::merge{k}(dst->{fn}, src->{fn});")
            elif k == "Bytes":
                w(f"  if (src->{fn} != nullptr) {{")
                w(f"    protoimpl::mergeBytes(dst->{fn}, src->{fn});")
                w("  }")
            elif k == "Message":
                w(f"  if (src->{fn} != nullptr) {{")
                w(f"    protoimpl::mergeMessageInfo(dst->{fn}, src->{fn});")
                w("  }")
            elif k == "Uint64Slice":
                w(f"  if (src->{fn} != nullptr) {{")
                w(f"    protoimpl::mergeUint64Slice(dst->{fn}, src->{fn});")
                w("  }")
            else:
                w(f"  if (src->{fn} != nullptr) {{")
                w(f"    protoimpl::mergeMessageSlice(dst->{fn}, src->{fn});")
                w("  }")
        w("  protoimpl::mergeUnknown(dst->unknownFields, src->unknownFields);")
        w("}")
        w("")
        # equal
        w(f"auto {n}::_eo_proto_equal(ptr<{n}> x, ptr<{n}> y) -> bool {{")
        w(f"  auto zero = {n}{{}};")
        w("  const auto& a = x != nullptr ? *x : zero;")
        w("  const auto& c = y != nullptr ? *y : zero;")
        for f in m["fields"]:
            if "num" not in f:
                continue
            k, fn = kind(f), f["name"]
            fn_eq = {
                "Uint64Ptr": "equalPtr",
                "BoolPtr": "equalPtr",
                "EnumPtr": "equalPtr",
                "Bytes": "equalBytes",
                "Uint64Slice": "equalUint64Slice",
                "Message": "equalMessageField",
                "MessageSlice": "equalMessageList",
            }[k]
            w(f"  if (!protoimpl::{fn_eq}(a.{fn}, c.{fn})) {{")
            w("    return false;")
            w("  }")
        w("  return protoimpl::equalUnknown(a.unknownFields, c.unknownFields);")
        w("}")
        w("")
    w(f"}} // namespace {NS}")
    return "\n".join(o) + "\n"


OUT.mkdir(parents=True, exist_ok=True)
(OUT / "package.h").write_text(gen_header())
(OUT / "raft.pb.cpp").write_text(gen_source())
fmt = Path.home() / ".cache/eo/venv/bin/clang-format"
if fmt.exists():
    subprocess.run([str(fmt), "-i", str(OUT / "package.h"), str(OUT / "raft.pb.cpp")], check=True)
print("wrote", OUT / "package.h", "and", OUT / "raft.pb.cpp", file=sys.stderr)
