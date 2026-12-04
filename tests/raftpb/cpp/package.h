#pragma once

#include <eo/fmt.h>
#include <eo/os.h>
#include <eo/strings.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

#include "go.etcd.io/raft/v3/raftpb/package.h"
#include "google.golang.org/protobuf/proto/package.h"

using namespace eo;

namespace github_com_conr2d_raft_tests_raftpb {

namespace _eo_package = ::github_com_conr2d_raft_tests_raftpb;
namespace raftpb = ::go_etcd_io_raft_v3_raftpb;
namespace proto = ::google_golang_org_protobuf_proto;

struct rng;
struct field;
struct leaveJointCase;
struct equivalentCase;

// rng is a linear congruential generator, so that Go and C++ see the same inputs.
struct rng {
  static constexpr std::string_view _eo_name = "main.rng";

  uint64_t state{};

  auto operator==(const rng&) const -> bool = default;

  static auto next(ptr<rng> r) -> uint64_t;
  static auto intn(ptr<rng> r, int64_t n) -> int64_t;
  static auto varint(ptr<rng> r) -> uint64_t;

  using _eo_methods =
    eo::methods<eo::method<&rng::next, "next">, eo::method<&rng::intn, "intn">, eo::method<&rng::varint, "varint">>;
};

// A field of a message schema: its number, and its kind: 'v' an optional varint, 'b' optional
// bytes, 'r' a repeated varint, 'm' an optional message, and 'M' a repeated message, of type sub.
struct field {
  static constexpr std::string_view _eo_name = "main.field";

  uint64_t num{};
  uint8_t kind{};
  std::string sub{};

  auto operator==(const field&) const -> bool = default;
};

struct leaveJointCase {
  static constexpr std::string_view _eo_name = "main.leaveJointCase";

  std::string name{};
  ptr<raftpb::ConfChangeV2> cc{};
  bool expected{};

  auto operator==(const leaveJointCase&) const -> bool = default;
};

struct equivalentCase {
  static constexpr std::string_view _eo_name = "main.equivalentCase";

  ptr<raftpb::ConfState> cs{}, cs2{};
  bool ok{};

  auto operator==(const equivalentCase&) const -> bool = default;
};

void emit(std::string s);
void flush();
auto errText(error err) -> std::string;
auto text(any v) -> std::string;
auto appendVarint(slice<uint8_t> b, uint64_t v) -> slice<uint8_t>;
auto appendTag(slice<uint8_t> b, uint64_t num, uint64_t typ) -> slice<uint8_t>;
auto randBytes(ptr<rng> r) -> slice<uint8_t>;
auto genValue(ptr<rng> r, slice<uint8_t> b, uint64_t num, uint64_t typ, int64_t depth) -> slice<uint8_t>;
auto gen(ptr<rng> r, std::string name, int64_t depth) -> slice<uint8_t>;
auto newMessage(std::string name) -> proto::Message;
auto u64(ptr<uint64_t> p) -> std::string;
auto boolean(ptr<bool> p) -> std::string;
auto bytesText(slice<uint8_t> b) -> std::string;
auto u64s(slice<uint64_t> s) -> std::string;
auto dump(proto::Message m) -> std::string;
auto marshalText(proto::Message m) -> std::string;
auto fnv(uint64_t h, std::string s) -> uint64_t;
void testLeaveJoint();
void testConfStateEquivalent();
void testEdges();
void testRandom(uint64_t seed, int64_t n, int64_t full);
func<> eo_main();

inline strings::Builder out{};

inline bool doubled{};

inline map<std::string, slice<field>> schema{};

inline slice<std::string> typeNames{};

inline func<> eo_init() {
  doubled = fmt::Sprint(New<raftpb::HardState>(raftpb::HardState{.Term = New<uint64_t>(uint64_t(1)),
              .Vote = New<uint64_t>(uint64_t(2))})) == "term:1  vote:2"s;
  schema = map<std::string, slice<field>>::of({
    {"Entry"s, slice<field>::of({{1, 'v', ""s}, {2, 'v', ""s}, {3, 'v', ""s}, {4, 'b', ""s}})},
    {"SnapshotMetadata"s, slice<field>::of({{1, 'm', "ConfState"s}, {2, 'v', ""s}, {3, 'v', ""s}})},
    {"Snapshot"s, slice<field>::of({{1, 'b', ""s}, {2, 'm', "SnapshotMetadata"s}})},
    {"Message"s,
      slice<field>::of({{1, 'v', ""s},
        {2, 'v', ""s},
        {3, 'v', ""s},
        {4, 'v', ""s},
        {5, 'v', ""s},
        {6, 'v', ""s},
        {7, 'M', "Entry"s},
        {8, 'v', ""s},
        {9, 'm', "Snapshot"s},
        {10, 'v', ""s},
        {11, 'v', ""s},
        {12, 'b', ""s},
        {13, 'v', ""s},
        {14, 'M', "Message"s}})},
    {"HardState"s, slice<field>::of({{1, 'v', ""s}, {2, 'v', ""s}, {3, 'v', ""s}})},
    {"ConfState"s, slice<field>::of({{1, 'r', ""s}, {2, 'r', ""s}, {3, 'r', ""s}, {4, 'r', ""s}, {5, 'v', ""s}})},
    {"ConfChange"s, slice<field>::of({{1, 'v', ""s}, {2, 'v', ""s}, {3, 'v', ""s}, {4, 'b', ""s}})},
    {"ConfChangeSingle"s, slice<field>::of({{1, 'v', ""s}, {2, 'v', ""s}})},
    {"ConfChangeV2"s, slice<field>::of({{1, 'v', ""s}, {2, 'M', "ConfChangeSingle"s}, {3, 'b', ""s}})},
  });
  typeNames = slice<std::string>::of({"Entry"s,
    "SnapshotMetadata"s,
    "Snapshot"s,
    "Message"s,
    "HardState"s,
    "ConfState"s,
    "ConfChange"s,
    "ConfChangeSingle"s,
    "ConfChangeV2"s});
  co_return;
}

} // namespace github_com_conr2d_raft_tests_raftpb
