#pragma once

// google.golang.org/protobuf/reflect/protoreflect at v1.36.11, the module version of raft's go.mod:
// the two interfaces through which the proto shim reaches a message. Go's Message has the
// reflection methods of a message's descriptor and fields. The shim has none of them: its Message
// is the message state that protoimpl gives each generated message, and it carries the operations
// that Go's Message reaches through ProtoMethods (size, marshal, unmarshal, merge, and equal), as
// methods with reserved names.
//
// Not covered: descriptors, field access by reflection, and every other name of the package.

#include <eo/core.h>
#include <eo/interface.h>

#include <cstdint>
#include <string_view>

using namespace eo;

namespace google_golang_org_protobuf_reflect_protoreflect {

namespace _eo_package = ::google_golang_org_protobuf_reflect_protoreflect;

struct Message;

// ProtoMessage is the top-level interface that all proto messages implement.
struct ProtoMessage : interface<ProtoMessage> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "protoreflect.ProtoMessage";

  auto ProtoReflect() const -> Message;

  using _eo_methods = eo::methods<eo::method<&ProtoMessage::ProtoReflect, "ProtoReflect">>;
};

// Message is a reflective interface for a concrete message value. The methods with reserved names
// are those of Go's protoiface.Methods, with the receiver as the message.
struct Message : interface<Message> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "protoreflect.Message";

  // Interface unwraps the message reflection interface and returns the underlying ProtoMessage.
  auto Interface() const -> ProtoMessage;
  // IsValid reports whether the message is valid: a nil pointer is not.
  auto IsValid() const -> bool;
  // New returns a newly allocated and mutable empty message.
  auto New() const -> Message;
  // _eo_zero is Go's Type().Zero(): the invalid message of the same type.
  auto _eo_zero() const -> Message;
  auto _eo_size() const -> int64_t;
  auto _eo_marshal(slice<uint8_t> b) const -> slice<uint8_t>;
  auto _eo_unmarshal(slice<uint8_t> b, int64_t depth) const -> error;
  auto _eo_merge(Message src) const -> void;
  auto _eo_equal(Message y) const -> bool;
  auto _eo_reset() const -> void;

  using _eo_methods = eo::methods<eo::method<&Message::Interface, "Interface">,
    eo::method<&Message::IsValid, "IsValid">,
    eo::method<&Message::New, "New">,
    eo::method<&Message::_eo_zero, "_eo_zero">,
    eo::method<&Message::_eo_size, "_eo_size">,
    eo::method<&Message::_eo_marshal, "_eo_marshal">,
    eo::method<&Message::_eo_unmarshal, "_eo_unmarshal">,
    eo::method<&Message::_eo_merge, "_eo_merge">,
    eo::method<&Message::_eo_equal, "_eo_equal">,
    eo::method<&Message::_eo_reset, "_eo_reset">>;
};

inline auto ProtoMessage::ProtoReflect() const -> Message {
  return _eo_call<&ProtoMessage::ProtoReflect>();
}

inline auto Message::Interface() const -> ProtoMessage {
  return _eo_call<&Message::Interface>();
}

inline auto Message::IsValid() const -> bool {
  return _eo_call<&Message::IsValid>();
}

inline auto Message::New() const -> Message {
  return _eo_call<&Message::New>();
}

inline auto Message::_eo_zero() const -> Message {
  return _eo_call<&Message::_eo_zero>();
}

inline auto Message::_eo_size() const -> int64_t {
  return _eo_call<&Message::_eo_size>();
}

inline auto Message::_eo_marshal(slice<uint8_t> b) const -> slice<uint8_t> {
  return _eo_call<&Message::_eo_marshal>(b);
}

inline auto Message::_eo_unmarshal(slice<uint8_t> b, int64_t depth) const -> error {
  return _eo_call<&Message::_eo_unmarshal>(b, depth);
}

inline auto Message::_eo_merge(Message src) const -> void {
  return _eo_call<&Message::_eo_merge>(src);
}

inline auto Message::_eo_equal(Message y) const -> bool {
  return _eo_call<&Message::_eo_equal>(y);
}

inline auto Message::_eo_reset() const -> void {
  return _eo_call<&Message::_eo_reset>();
}

} // namespace google_golang_org_protobuf_reflect_protoreflect
