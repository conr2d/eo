#pragma once

// google.golang.org/protobuf/runtime/protoimpl at v1.36.11, the module version of raft's go.mod: the
// names that generated messages use, and the fast-path codec of internal/impl, which every generated
// message of Go's runtime goes through, written by hand from its Go sources.
//
// A generated message type T declares its Go fields, with state, sizeCache, and unknownFields as Go
// does, and five static functions that the generated code of Go builds from the message's
// descriptor at init: _eo_proto_size, _eo_proto_append, _eo_proto_unmarshal, _eo_proto_merge, and
// _eo_proto_equal. Each visits the fields in field-number order, with the helpers below, which are
// Go's coders for each kind of field: the size, append, consume, and merge functions of
// codec_gen.go, codec_field.go, merge.go, and merge_gen.go, and the field comparisons of equal.go.
// T's ProtoReflect returns MessageStateOf(x), a protoreflect.Message that dispatches to them.
//
// Not covered: extensions, lazy fields, oneofs, maps, groups as fields, proto3 fields, and
// validation of required fields; raftpb has none. Unknown fields, including groups, are kept, as in
// Go.

#include <eo/bytes.h>
#include <eo/core.h>
#include <eo/fmt.h>
#include <eo/strconv.h>
#include <eo/utf8.h>

#include "google.golang.org/protobuf/encoding/protowire/package.h"
#include "google.golang.org/protobuf/internal/errors/package.h"
#include "google.golang.org/protobuf/reflect/protoreflect/package.h"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

namespace google_golang_org_protobuf_runtime_protoimpl {

namespace _eo_package = ::google_golang_org_protobuf_runtime_protoimpl;
namespace protowire = ::google_golang_org_protobuf_encoding_protowire;
namespace protoreflect = ::google_golang_org_protobuf_reflect_protoreflect;
namespace errors = ::google_golang_org_protobuf_internal_errors;

// MessageState is the state of a message, which Go keeps for reflection. Go's holds a
// pragma.DoNotCompare, so a message is not comparable.
struct MessageState {
  static constexpr std::string_view _eo_name = "impl.MessageState";

  auto operator==(const MessageState&) const -> bool = delete;
};

using SizeCache = int32_t;
using UnknownFields = slice<uint8_t>;

inline error errDecode = errors::New("cannot parse invalid wire-format data"s);
inline error errRecursionDepth = errors::New("exceeded maximum recursion depth"s);

// errUnknown is returned during unmarshaling to indicate a parse error that
// should result in a field being placed in the unknown fields section (for example,
// when the wire type doesn't match) as opposed to the entire unmarshal operation
// failing (for example, when a field extends past the available input).
//
// This is a sentinel error which should never be visible to the user.
inline error errUnknown = eo::errors::New("unknown"s);

// emptyBuf[:] is Go's non-nil empty byte slice.
inline auto emptyBuf() -> slice<uint8_t> {
  return eo::make_slice<uint8_t>(0);
}

// EnumStringOf is Go's Export.EnumStringOf: the name of the enum value n, or its decimal form.
template<typename E>
auto EnumStringOf(const map<int32_t, std::string>& names, E n) -> std::string {
  if (auto [name, ok] = eo::map_get_ok(names, int32_t(n)); ok) {
    return name;
  }
  return strconv::Itoa(int64_t(int32_t(n)));
}

// A scalar occupies the address word when the control word identifies inline storage.
// Aliases retain the original owner (or the borrowed address), including a value of zero.
template<typename T>
class ScalarField {
  static_assert(std::is_trivially_copyable_v<T> && sizeof(T) <= sizeof(T*) && alignof(T) <= alignof(T*));

  inline static eo::detail::owner_control inline_marker{nullptr};
  union {
    T* address_ = nullptr;
    T scalar_;
  };
  eo::detail::owner_control* control_ = nullptr;

  auto is_inline() const noexcept -> bool {
    return control_ == &inline_marker;
  }

  void release() noexcept {
    if (!is_inline()) {
      eo::detail::release_owner(control_);
    }
  }

  void copy_payload(const ScalarField& other) noexcept {
    control_ = other.control_;
    if (is_inline()) {
      std::construct_at(std::addressof(scalar_), other.scalar_);
    } else {
      address_ = other.address_;
    }
  }

  void reset_moved_from() noexcept {
    address_ = nullptr;
    control_ = nullptr;
  }

public:
  using element_type = T;

  ScalarField() noexcept = default;
  ScalarField(std::nullptr_t) noexcept {}
  ScalarField(T value) noexcept : scalar_(value), control_(&inline_marker) {}

  ScalarField(ptr<T> value) noexcept {
    // Keep the original pointer's data and control together, including any alias offset.
    auto [address, control] = eo::detail::ptr_access::detach(std::move(value));
    address_ = address;
    control_ = control;
  }

  ScalarField(const ScalarField& other) noexcept {
    copy_payload(other);
    if (!is_inline()) {
      eo::detail::retain_owner(control_);
    }
  }

  ScalarField(ScalarField&& other) noexcept {
    copy_payload(other);
    other.reset_moved_from();
  }

  ~ScalarField() {
    release();
  }

  auto operator=(const ScalarField& other) noexcept -> ScalarField& {
    auto copy = ScalarField(other);
    return *this = std::move(copy);
  }

  auto operator=(ScalarField&& other) noexcept -> ScalarField& {
    if (this != &other) {
      // The source itself can live in the object owned by this field.
      auto* old_control = is_inline() ? nullptr : control_;
      copy_payload(other);
      other.reset_moved_from();
      eo::detail::release_owner(old_control);
    }
    return *this;
  }

  auto operator==(std::nullptr_t) const noexcept -> bool {
    return !is_inline() && address_ == nullptr;
  }

  // Eo DeepEqual uses value equality for this opaque wrapper. A present zero differs from nil.
  auto operator==(const ScalarField& other) const -> bool {
    return *this == nullptr ? other == nullptr : other != nullptr && **this == *other;
  }

  auto operator*() -> T& {
    if (is_inline()) {
      return scalar_;
    }
    if (address_ == nullptr) [[unlikely]] {
      eo::detail::panic_nil_dereference();
    }
    return *address_;
  }

  auto operator*() const -> const T& {
    if (is_inline()) {
      return scalar_;
    }
    if (address_ == nullptr) [[unlikely]] {
      eo::detail::panic_nil_dereference();
    }
    return *address_;
  }

  auto clone() const -> ScalarField {
    if (is_inline()) {
      return scalar_;
    }
    return eo::New<T>(**this);
  }
};

template<typename T>
auto cloneScalar(const ptr<T>& source) -> ptr<T> {
  return eo::New<T>(*source);
}

template<typename T>
auto cloneScalar(const ScalarField<T>& source) -> ScalarField<T> {
  return source.clone();
}

// Field coders. tagsize is the size of the field's tag, and wiretag the tag itself, as in Go's
// coderFieldInfo.

// Uint64Ptr: an optional uint64, present when the pointer is not nil.
template<typename P>
auto sizeUint64Ptr(const P& p, int64_t tagsize) -> int64_t {
  auto v = *p;
  return tagsize + protowire::SizeVarint(v);
}

template<typename P>
auto appendUint64Ptr(slice<uint8_t> b, const P& p, uint64_t wiretag) -> slice<uint8_t> {
  auto v = *p;
  b = protowire::AppendVarint(b, wiretag);
  b = protowire::AppendVarint(b, v);
  return b;
}

template<typename P>
auto consumeUint64Ptr(slice<uint8_t> b, P& p, protowire::Type wtyp) -> std::tuple<int64_t, error> {
  if (wtyp != protowire::VarintType) {
    return {0, errUnknown};
  }
  auto [v, n] = protowire::ConsumeVarint(b);
  if (n < 0) {
    return {0, errDecode};
  }
  if (p == nullptr) {
    p = eo::New<uint64_t>();
  }
  *p = v;
  return {n, nullptr};
}

template<typename P>
void mergeUint64Ptr(P& dst, const P& src) {
  if (src != nullptr) {
    dst = cloneScalar(src);
  }
}

// BoolPtr: an optional bool.
template<typename P>
auto sizeBoolPtr(const P& p, int64_t tagsize) -> int64_t {
  auto v = *p;
  return tagsize + protowire::SizeVarint(protowire::EncodeBool(v));
}

template<typename P>
auto appendBoolPtr(slice<uint8_t> b, const P& p, uint64_t wiretag) -> slice<uint8_t> {
  auto v = *p;
  b = protowire::AppendVarint(b, wiretag);
  b = protowire::AppendVarint(b, protowire::EncodeBool(v));
  return b;
}

template<typename P>
auto consumeBoolPtr(slice<uint8_t> b, P& p, protowire::Type wtyp) -> std::tuple<int64_t, error> {
  if (wtyp != protowire::VarintType) {
    return {0, errUnknown};
  }
  auto [v, n] = protowire::ConsumeVarint(b);
  if (n < 0) {
    return {0, errDecode};
  }
  if (p == nullptr) {
    p = eo::New<bool>();
  }
  *p = protowire::DecodeBool(v);
  return {n, nullptr};
}

template<typename P>
void mergeBoolPtr(P& dst, const P& src) {
  if (src != nullptr) {
    dst = cloneScalar(src);
  }
}

// EnumPtr: an optional enum of the int32 type E. Go sizes and appends the value sign-extended to 64
// bits, and stores a decoded value truncated to 32 bits, as reflect's SetInt does.
template<typename P>
auto sizeEnumPtr(const P& p, int64_t tagsize) -> int64_t {
  return tagsize + protowire::SizeVarint(uint64_t(int64_t(int32_t(*p))));
}

template<typename P>
auto appendEnumPtr(slice<uint8_t> b, const P& p, uint64_t wiretag) -> slice<uint8_t> {
  b = protowire::AppendVarint(b, wiretag);
  b = protowire::AppendVarint(b, uint64_t(int64_t(int32_t(*p))));
  return b;
}

template<typename P>
auto consumeEnumPtr(slice<uint8_t> b, P& p, protowire::Type wtyp) -> std::tuple<int64_t, error> {
  if (wtyp != protowire::VarintType) {
    return {0, errUnknown};
  }
  auto [v, n] = protowire::ConsumeVarint(b);
  if (n < 0) {
    return {0, errDecode};
  }
  if (p == nullptr) {
    p = eo::New<typename P::element_type>();
  }
  *p = typename P::element_type(int32_t(v));
  return {n, nullptr};
}

template<typename P>
void mergeEnumPtr(P& dst, const P& src) {
  if (src != nullptr) {
    dst = cloneScalar(src);
  }
}

// Bytes: an optional bytes field of proto2, present when the slice is not nil, so an empty slice
// that is not nil is written.
inline auto sizeBytes(const slice<uint8_t>& v, int64_t tagsize) -> int64_t {
  return tagsize + protowire::SizeBytes(eo::len(v));
}

inline auto appendBytes(slice<uint8_t> b, slice<uint8_t> v, uint64_t wiretag) -> slice<uint8_t> {
  b = protowire::AppendVarint(b, wiretag);
  b = protowire::AppendBytes(b, v);
  return b;
}

inline auto consumeBytes(slice<uint8_t> b, slice<uint8_t>& p, protowire::Type wtyp) -> std::tuple<int64_t, error> {
  if (wtyp != protowire::BytesType) {
    return {0, errUnknown};
  }
  auto [v, n] = protowire::ConsumeBytes(b);
  if (n < 0) {
    return {0, errDecode};
  }
  p = eo::append_slice(emptyBuf(), v);
  return {n, nullptr};
}

inline void mergeBytes(slice<uint8_t>& dst, slice<uint8_t> src) {
  dst = eo::append_slice(emptyBuf(), src);
}

// Uint64Slice: a repeated uint64 that is not packed. Decoding also takes the packed form.
inline auto sizeUint64Slice(const slice<uint64_t>& s, int64_t tagsize) -> int64_t {
  int64_t size = 0;
  for (auto v : s) {
    size += tagsize + protowire::SizeVarint(v);
  }
  return size;
}

inline auto appendUint64Slice(slice<uint8_t> b, const slice<uint64_t>& s, uint64_t wiretag) -> slice<uint8_t> {
  for (auto v : s) {
    b = protowire::AppendVarint(b, wiretag);
    b = protowire::AppendVarint(b, v);
  }
  return b;
}

inline auto consumeUint64Slice(
  slice<uint8_t> b, slice<uint64_t>& sp, protowire::Type wtyp) -> std::tuple<int64_t, error> {
  if (wtyp == protowire::BytesType) {
    auto [bb, n] = protowire::ConsumeBytes(b);
    if (n < 0) {
      return {0, errDecode};
    }
    int64_t count = 0;
    for (auto v : bb) {
      if (v < 0x80) {
        count++;
      }
    }
    if (count > 0) {
      // Go's growUint64Slice.
      auto s = eo::make_slice<uint64_t>(0, count + eo::len(sp));
      s = eo::subslice(s, 0, eo::len(sp));
      eo::copy(s, sp);
      sp = s;
    }
    auto s = sp;
    while (eo::len(bb) > 0) {
      auto [v, m] = protowire::ConsumeVarint(bb);
      if (m < 0) {
        return {0, errDecode};
      }
      s = eo::append(s, {v});
      bb = eo::subslice(bb, m);
    }
    sp = s;
    return {n, nullptr};
  }
  if (wtyp != protowire::VarintType) {
    return {0, errUnknown};
  }
  auto [v, n] = protowire::ConsumeVarint(b);
  if (n < 0) {
    return {0, errDecode};
  }
  sp = eo::append(sp, {v});
  return {n, nullptr};
}

inline void mergeUint64Slice(slice<uint64_t>& dst, const slice<uint64_t>& src) {
  dst = eo::append_slice(dst, src);
}

// Message fields. T is a generated message.
template<typename T>
auto sizeMessageInfo(ptr<T> p, int64_t tagsize) -> int64_t {
  return protowire::SizeBytes(T::_eo_proto_size(p)) + tagsize;
}

template<typename T>
auto appendMessageInfo(slice<uint8_t> b, ptr<T> p, uint64_t wiretag) -> slice<uint8_t> {
  b = protowire::AppendVarint(b, wiretag);
  b = protowire::AppendVarint(b, uint64_t(T::_eo_proto_size(p)));
  return T::_eo_proto_append(b, p);
}

template<typename T>
auto consumeMessageInfo(
  slice<uint8_t> b, ptr<T>& p, protowire::Type wtyp, int64_t depth) -> std::tuple<int64_t, error> {
  if (wtyp != protowire::BytesType) {
    return {0, errUnknown};
  }
  auto [v, n] = protowire::ConsumeBytes(b);
  if (n < 0) {
    return {0, errDecode};
  }
  if (p == nullptr) {
    p = eo::New<T>();
  }
  if (auto err = T::_eo_proto_unmarshal(v, p, depth); err != nullptr) {
    return {0, err};
  }
  return {n, nullptr};
}

template<typename T>
void mergeMessageInfo(ptr<T>& dst, ptr<T> src) {
  if (dst == nullptr) {
    dst = eo::New<T>();
  }
  T::_eo_proto_merge(dst, src);
}

template<typename T>
auto sizeMessageSliceInfo(const slice<ptr<T>>& s, int64_t tagsize) -> int64_t {
  int64_t n = 0;
  for (const auto& v : s) {
    n += protowire::SizeBytes(T::_eo_proto_size(v)) + tagsize;
  }
  return n;
}

template<typename T>
auto appendMessageSliceInfo(slice<uint8_t> b, const slice<ptr<T>>& s, uint64_t wiretag) -> slice<uint8_t> {
  for (const auto& v : s) {
    b = protowire::AppendVarint(b, wiretag);
    auto siz = T::_eo_proto_size(v);
    b = protowire::AppendVarint(b, uint64_t(siz));
    b = T::_eo_proto_append(b, v);
  }
  return b;
}

template<typename T>
auto consumeMessageSliceInfo(
  slice<uint8_t> b, slice<ptr<T>>& p, protowire::Type wtyp, int64_t depth) -> std::tuple<int64_t, error> {
  if (wtyp != protowire::BytesType) {
    return {0, errUnknown};
  }
  auto [v, n] = protowire::ConsumeBytes(b);
  if (n < 0) {
    return {0, errDecode};
  }
  auto m = eo::New<T>();
  if (auto err = T::_eo_proto_unmarshal(v, m, depth); err != nullptr) {
    return {0, err};
  }
  p = eo::append(p, {m});
  return {n, nullptr};
}

template<typename T>
void mergeMessageSlice(slice<ptr<T>>& dst, const slice<ptr<T>>& src) {
  for (const auto& sp : src) {
    auto dp = eo::New<T>();
    T::_eo_proto_merge(dp, sp);
    dst = eo::append(dst, {dp});
  }
}

// unmarshalPointer is Go's MessageInfo.unmarshalPointerEager for a message without extensions or
// required fields, with groupTag 0. field consumes the field num of wire type wtyp at the start of
// b, and returns errUnknown for a field that the message does not have, or of another wire type.
template<typename T, typename F>
auto unmarshalPointer(slice<uint8_t> b, ptr<T> p, int64_t depth, F field) -> error {
  if (depth--; depth < 0) {
    return errRecursionDepth;
  }
  while (eo::len(b) > 0) {
    // Parse the tag (field number and wire type).
    auto [tag, tn] = protowire::ConsumeVarint(b);
    if (tn < 0) {
      return errDecode;
    }
    b = eo::subslice(b, tn);
    protowire::Number num{};
    if (auto n = tag >> 3;
        n < uint64_t(int32_t(protowire::MinValidNumber)) || n > uint64_t(int32_t(protowire::MaxValidNumber))) {
      return errDecode;
    } else {
      num = protowire::Number(int32_t(n));
    }
    auto wtyp = protowire::Type(int8_t(tag & 7));

    if (wtyp == protowire::EndGroupType) {
      // num is never the groupTag 0.
      return errDecode;
    }

    auto [n, err] = field(num, wtyp, b, depth);
    if (err != nullptr) {
      if (err != errUnknown) {
        return err;
      }
      n = protowire::ConsumeFieldValue(num, wtyp, b);
      if (n < 0) {
        return errDecode;
      }
      p->unknownFields = protowire::AppendTag(p->unknownFields, num, wtyp);
      p->unknownFields = eo::append_slice(p->unknownFields, eo::subslice(b, 0, n));
    }
    b = eo::subslice(b, n);
  }
  return nullptr;
}

// mergeUnknown is the end of Go's mergePointer.
inline void mergeUnknown(slice<uint8_t>& du, const slice<uint8_t>& su) {
  if (su != nullptr && eo::len(su) > 0) {
    du = eo::append_slice(du, su);
  }
}

// Field comparisons of Go's equalMessage: a field is compared when both messages have it, and the
// messages differ when only one has it.
template<typename P>
auto equalPtr(const P& x, const P& y) -> bool {
  if ((x != nullptr) != (y != nullptr)) {
    return false;
  }
  return x == nullptr || *x == *y;
}

inline auto equalBytes(const slice<uint8_t>& x, const slice<uint8_t>& y) -> bool {
  if ((x != nullptr) != (y != nullptr)) {
    return false;
  }
  return x == nullptr || bytes::Equal(x, y);
}

inline auto equalUint64Slice(const slice<uint64_t>& x, const slice<uint64_t>& y) -> bool {
  if (eo::len(x) != eo::len(y)) {
    return false;
  }
  for (int64_t i = 0; i < eo::len(x); i++) {
    if (eo::at(x, i) != eo::at(y, i)) {
      return false;
    }
  }
  return true;
}

template<typename T>
auto equalMessageField(const ptr<T>& x, const ptr<T>& y) -> bool {
  if ((x != nullptr) != (y != nullptr)) {
    return false;
  }
  return x == nullptr || T::_eo_proto_equal(x, y);
}

// equalMessageList compares the elements as messages, so a nil element equals an empty one.
template<typename T>
auto equalMessageList(const slice<ptr<T>>& x, const slice<ptr<T>>& y) -> bool {
  if (eo::len(x) != eo::len(y)) {
    return false;
  }
  for (int64_t i = 0; i < eo::len(x); i++) {
    if (!T::_eo_proto_equal(eo::at(x, i), eo::at(y, i))) {
      return false;
    }
  }
  return true;
}

// equalUnknown compares unknown fields as Go does: equal bytes, or the same fields for each field
// number in the same order.
inline auto equalUnknown(slice<uint8_t> x, slice<uint8_t> y) -> bool {
  if (eo::len(x) != eo::len(y)) {
    return false;
  }
  if (bytes::Equal(x, y)) {
    return true;
  }

  auto mx = std::map<int32_t, slice<uint8_t>>{};
  auto my = std::map<int32_t, slice<uint8_t>>{};
  while (eo::len(x) > 0) {
    auto [fnum, _, n] = protowire::ConsumeField(x);
    mx[int32_t(fnum)] = eo::append_slice(mx[int32_t(fnum)], eo::subslice(x, 0, n));
    x = eo::subslice(x, n);
  }
  while (eo::len(y) > 0) {
    auto [fnum, _, n] = protowire::ConsumeField(y);
    my[int32_t(fnum)] = eo::append_slice(my[int32_t(fnum)], eo::subslice(y, 0, n));
    y = eo::subslice(y, n);
  }
  if (mx.size() != my.size()) {
    return false;
  }
  for (const auto& [k, v1] : mx) {
    auto it = my.find(k);
    if (it == my.end() || !bytes::Equal(v1, it->second)) {
      return false;
    }
  }
  return true;
}

// messageState is the protoreflect.Message of a generated message T: Go's *messageState with its
// MessageInfo, and the methods of protoiface.Methods that the fast path provides.
template<typename T>
struct messageState {
  static constexpr std::string_view _eo_name = "impl.messageState";

  ptr<T> p{};

  auto operator==(const messageState&) const -> bool = default;

  static auto Interface(messageState m) -> protoreflect::ProtoMessage {
    return m.p;
  }

  static auto IsValid(messageState m) -> bool {
    return m.p != nullptr;
  }

  static auto New(messageState) -> protoreflect::Message {
    return messageState{eo::New<T>()};
  }

  static auto _eo_zero(messageState) -> protoreflect::Message {
    return messageState{nullptr};
  }

  // Go's sizePointer and marshalAppendPointer: nothing for a nil message.
  static auto _eo_size(messageState m) -> int64_t {
    return T::_eo_proto_size(m.p);
  }

  static auto _eo_marshal(messageState m, slice<uint8_t> b) -> slice<uint8_t> {
    return T::_eo_proto_append(b, m.p);
  }

  static auto _eo_unmarshal(messageState m, slice<uint8_t> b, int64_t depth) -> error {
    return T::_eo_proto_unmarshal(b, m.p, depth);
  }

  // Go's mergePointer.
  static void _eo_merge(messageState m, protoreflect::Message src) {
    auto s = eo::type_assert<messageState>(src);
    if (m.p == nullptr) {
      panic("invalid value: merging into nil message"s);
    }
    T::_eo_proto_merge(m.p, s.p);
  }

  // Go's equalMessage, for messages of the same type.
  static auto _eo_equal(messageState m, protoreflect::Message y) -> bool {
    if (!eo::holds<messageState>(y)) {
      return false;
    }
    return T::_eo_proto_equal(m.p, eo::type_assert<messageState>(y).p);
  }

  // The generated Reset: *x = T{}.
  static void _eo_reset(messageState m) {
    *m.p = T{};
  }

  using _eo_methods = eo::methods<eo::method<&messageState::Interface, "Interface">,
    eo::method<&messageState::IsValid, "IsValid">,
    eo::method<&messageState::New, "New">,
    eo::method<&messageState::_eo_zero, "_eo_zero">,
    eo::method<&messageState::_eo_size, "_eo_size">,
    eo::method<&messageState::_eo_marshal, "_eo_marshal">,
    eo::method<&messageState::_eo_unmarshal, "_eo_unmarshal">,
    eo::method<&messageState::_eo_merge, "_eo_merge">,
    eo::method<&messageState::_eo_equal, "_eo_equal">,
    eo::method<&messageState::_eo_reset, "_eo_reset">>;
};

// Text format: the single-line encoder of Go's internal/encoding/text, with which the generated
// String method writes a message as prototext.MarshalOptions{Multiline: false}.Format does, through
// Export.MessageStringOf. Go adds a second space between fields when a hash of the program binary,
// detrand, is odd, so that no one depends on the output; the translation writes one space, as Go
// does when the hash is even. Not covered: floats, signed integers other than enum numbers, maps,
// Any, and the OutputASCII option; raftpb has none.
struct TextEncoder {
  static constexpr std::string_view _eo_name = "text.Encoder";

  // encType, as in Go.
  static constexpr uint8_t name = 1 << 0;
  static constexpr uint8_t scalar = 1 << 1;
  static constexpr uint8_t messageOpen = 1 << 2;
  static constexpr uint8_t messageClose = 1 << 3;

  std::string out{};
  uint8_t lastType = 0;

  // prepareNext adds a space before a field that follows a value.
  void prepareNext(uint8_t next) {
    if ((lastType & (scalar | messageClose)) != 0 && next == name) {
      out += ' ';
    }
    lastType = next;
  }

  void StartMessage() {
    prepareNext(messageOpen);
    out += '{';
  }

  void EndMessage() {
    prepareNext(messageClose);
    out += '}';
  }

  void WriteName(std::string_view s) {
    prepareNext(name);
    out += s;
    out += ':';
  }

  void WriteBool(bool b) {
    WriteLiteral(b ? "true" : "false");
  }

  void WriteString(std::string_view s) {
    prepareNext(scalar);
    appendString(out, s);
  }

  void WriteInt(int64_t n) {
    prepareNext(scalar);
    out += strconv::FormatInt(n, 10);
  }

  void WriteUint(uint64_t n) {
    prepareNext(scalar);
    out += strconv::FormatUint(n, 10);
  }

  void WriteLiteral(std::string_view s) {
    prepareNext(scalar);
    out += s;
  }

  // appendString quotes s as Go's appendString does with outputASCII false: invalid UTF-8 bytes,
  // control characters, quotes, and backslashes are escaped, and so are the C1 controls U+0080 to
  // U+009F.
  static void appendString(std::string& out, std::string_view in) {
    // hex is strconv.AppendUint(out, r, 16) after the zero padding of Go: to two digits for \x, four
    // for \u, and eight for \U.
    auto hex = [&](char32_t r, std::size_t width) {
      auto digits = strconv::FormatUint(r, 16);
      if (digits.size() < width) {
        out.append(width - digits.size(), '0');
      }
      out += digits;
    };
    out += '"';
    for (std::size_t i = 0; i < in.size();) {
      auto [r, n] = eo::detail::decode_rune(in, i);
      if (r == 0xfffd && n == 1) {
        // Go does not report invalid UTF-8, because strings in the text format represent both
        // the proto string and bytes types.
        r = static_cast<unsigned char>(in[i]);
      } else if (r >= 0x80 && r <= 0x9f) {
        out += "\\u";
        hex(r, 4);
        i += n;
        continue;
      }
      if (r < ' ' || r == '"' || r == '\\' || r == 0x7f || (r >= 0x80 && n == 1)) {
        out += '\\';
        switch (r) {
        case '"':
        case '\\':
          out += static_cast<char>(r);
          break;
        case '\n':
          out += 'n';
          break;
        case '\r':
          out += 'r';
          break;
        case '\t':
          out += 't';
          break;
        default:
          out += 'x';
          hex(r, 2);
        }
      } else {
        out.append(in.substr(i, n));
      }
      i += n;
    }
    out += '"';
  }
};

// marshalUnknown is Go's encoder.marshalUnknown: each unknown field as its number and value, and a
// group as a message.
inline void marshalUnknown(TextEncoder& e, slice<uint8_t> b) {
  while (eo::len(b) > 0) {
    auto [num, wtype, n] = protowire::ConsumeTag(b);
    b = eo::subslice(b, n);
    e.WriteName(strconv::FormatInt(int64_t(num), 10));
    if (wtype == protowire::VarintType) {
      auto [v, m] = protowire::ConsumeVarint(b);
      e.WriteUint(v);
      n = m;
    } else if (wtype == protowire::Fixed32Type) {
      auto [v, m] = protowire::ConsumeFixed32(b);
      e.WriteLiteral("0x" + strconv::FormatUint(uint64_t(v), 16));
      n = m;
    } else if (wtype == protowire::Fixed64Type) {
      auto [v, m] = protowire::ConsumeFixed64(b);
      e.WriteLiteral("0x" + strconv::FormatUint(v, 16));
      n = m;
    } else if (wtype == protowire::BytesType) {
      auto [v, m] = protowire::ConsumeBytes(b);
      e.WriteString(eo::string_from_bytes(v));
      n = m;
    } else if (wtype == protowire::StartGroupType) {
      e.StartMessage();
      auto [v, m] = protowire::ConsumeGroup(num, b);
      marshalUnknown(e, v);
      e.EndMessage();
      n = m;
    } else {
      panic(fmt::Sprintf("prototext: error parsing unknown field wire type: %v"s, wtype));
    }
    b = eo::subslice(b, n);
  }
}

// MessageStringOf is Go's Export.MessageStringOf, which the generated String method calls:
// prototext.MarshalOptions{Multiline: false}.Format, which writes "<nil>" for a nil message.
template<typename T>
auto MessageStringOf(ptr<T> x) -> std::string {
  if (x == nullptr) {
    return "<nil>"s;
  }
  auto e = TextEncoder{};
  T::_eo_proto_text(e, x);
  return e.out;
}

template<typename T>
auto MessageStateOf(ptr<T> x) -> protoreflect::Message {
  return messageState<T>{x};
}

} // namespace google_golang_org_protobuf_runtime_protoimpl
