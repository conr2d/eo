#pragma once

// google.golang.org/protobuf/proto at v1.36.11, the module version of raft's go.mod: the functions
// that raft calls, written by hand from size.go, encode.go, decode.go, merge.go, and equal.go, on
// the fast path that Go takes for every generated message. A message is a protoreflect.ProtoMessage,
// whose ProtoReflect returns protoimpl's message state.
//
// - Marshal sizes the message first and appends into a buffer of exactly that capacity, as Go does
//   with MarshalUseCachedSize. It returns nil for a nil message, and an empty slice that is not nil
//   for an empty one.
// - Unmarshal resets the message, then decodes with Go's default recursion limit of 10000, and
//   keeps unknown fields. On an error, the message keeps the fields decoded before it, as in Go.
// - Each nested message takes a few C++ frames, and a goroutine runs on a thread with a fixed
//   stack, where Go's stack grows. An optimized build reaches the limit of 10000 levels; a build
//   without optimization can overflow the stack before it, so the build is optimized by default.
// - Errors have Go's text, with the prefix "proto: " in regular spaces; see internal/errors.
//
// Not covered: MarshalOptions, UnmarshalOptions, Merge, Reset, and the rest of the package.

#include <eo/core.h>

#include "google.golang.org/protobuf/encoding/protowire/package.h"
#include "google.golang.org/protobuf/reflect/protoreflect/package.h"
#include "google.golang.org/protobuf/runtime/protoimpl/package.h"

#include <cstdint>
#include <tuple>

using namespace eo;

namespace google_golang_org_protobuf_proto {

namespace _eo_package = ::google_golang_org_protobuf_proto;
namespace protowire = ::google_golang_org_protobuf_encoding_protowire;
namespace protoreflect = ::google_golang_org_protobuf_reflect_protoreflect;
namespace protoimpl = ::google_golang_org_protobuf_runtime_protoimpl;

// Message is the top-level interface that all messages implement.
using Message = protoreflect::ProtoMessage;

// Size returns the size in bytes of the wire-format encoding of m.
inline auto Size(Message m) -> int64_t {
  if (m == nullptr) {
    return 0;
  }
  return m.ProtoReflect()._eo_size();
}

// A generated message already has the exact fast-path method selected by ProtoReflect.
template<typename T>
  requires requires(ptr<T> m) { T::_eo_proto_size(m); }
auto Size(const ptr<T>& m) -> int64_t {
  return m != nullptr ? T::_eo_proto_size(eo::borrow(m)) : 0;
}

// Marshal returns the wire-format encoding of m.
inline auto Marshal(Message m) -> std::tuple<slice<uint8_t>, error> {
  // Treat nil message interface as an empty message; nothing to output.
  if (m == nullptr) {
    return {nullptr, nullptr};
  }
  auto mr = m.ProtoReflect();
  slice<uint8_t> buf{};
  if (auto size = mr._eo_size(); size > 0) {
    buf = eo::make_slice<uint8_t>(0, size);
  }
  buf = mr._eo_marshal(buf);
  if (eo::len(buf) == 0) {
    // emptyBytesForMessage: an empty slice that is not nil for a valid message.
    if (!mr.IsValid()) {
      return {nullptr, nullptr};
    }
    return {protoimpl::emptyBuf(), nullptr};
  }
  return {buf, nullptr};
}

// Unmarshal parses the wire-format message in b and places the result in m.
// The provided message must be mutable (e.g., a non-nil pointer to a message).
inline auto Unmarshal(slice<uint8_t> b, Message m) -> error {
  auto mr = m.ProtoReflect();
  mr._eo_reset();
  return mr._eo_unmarshal(b, protowire::DefaultRecursionLimit);
}

// Clone returns a deep copy of m.
// If the top-level message is invalid, it returns an invalid message as well.
inline auto Clone(Message m) -> Message {
  if (m == nullptr) {
    return nullptr;
  }
  auto src = m.ProtoReflect();
  if (!src.IsValid()) {
    return src._eo_zero().Interface();
  }
  auto dst = src.New();
  dst._eo_merge(src);
  return dst.Interface();
}

// CloneOf for generated messages uses the same merge method as the reflective path.
template<typename T>
  requires requires(ptr<T> m) { T::_eo_proto_merge(m, m); }
auto CloneOf(const ptr<T>& source) -> ptr<T> {
  if (source == nullptr) {
    return nullptr;
  }
  auto copy = eo::New<T>();
  T::_eo_proto_merge(eo::borrow(copy), eo::borrow(source));
  return copy;
}

// Equal reports whether two messages are equal, as Go's Equal does for generated messages.
inline auto Equal(Message x, Message y) -> bool {
  if (x == nullptr || y == nullptr) {
    return x == nullptr && y == nullptr;
  }
  auto mx = x.ProtoReflect();
  auto my = y.ProtoReflect();
  if (mx.IsValid() != my.IsValid()) {
    return false;
  }
  return mx._eo_equal(my);
}

} // namespace google_golang_org_protobuf_proto
