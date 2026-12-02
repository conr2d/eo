#pragma once

// google.golang.org/protobuf/encoding/protowire at v1.36.11, the module version of raft's go.mod,
// translated literally from wire.go.

#include <eo/io.h>
#include <eo/math.h>
#include <eo/math/bits.h>

#include "google.golang.org/protobuf/internal/errors/package.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

namespace google_golang_org_protobuf_encoding_protowire {

namespace _eo_package = ::google_golang_org_protobuf_encoding_protowire;
namespace errors = ::google_golang_org_protobuf_internal_errors;

// Number represents the field number.
struct Number : eo::defined<Number, int32_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "protowire.Number";

  // IsValid reports whether the field number is semantically valid.
  static auto IsValid(Number n) -> bool;

  using _eo_methods = eo::methods<eo::method<&Number::IsValid, "IsValid">>;
};

inline constexpr Number MinValidNumber = Number{1};
inline constexpr Number FirstReservedNumber = Number{19000};
inline constexpr Number LastReservedNumber = Number{19999};
inline constexpr Number MaxValidNumber = Number{(1 << 29) - 1};
inline constexpr int64_t DefaultRecursionLimit = 10000;

// Type represents the wire type.
struct Type : eo::defined<Type, int8_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "protowire.Type";
};

inline constexpr Type VarintType = Type{0};
inline constexpr Type Fixed32Type = Type{5};
inline constexpr Type Fixed64Type = Type{1};
inline constexpr Type BytesType = Type{2};
inline constexpr Type StartGroupType = Type{3};
inline constexpr Type EndGroupType = Type{4};

inline constexpr int64_t errCodeTruncated = -1;
inline constexpr int64_t errCodeFieldNumber = -2;
inline constexpr int64_t errCodeOverflow = -3;
inline constexpr int64_t errCodeReserved = -4;
inline constexpr int64_t errCodeEndGroup = -5;
inline constexpr int64_t errCodeRecursionDepth = -6;

inline error errFieldNumber = errors::New("invalid field number"s);
inline error errOverflow = errors::New("variable length integer overflow"s);
inline error errReserved = errors::New("cannot parse reserved wire type"s);
inline error errEndGroup = errors::New("mismatching end group marker"s);
inline error errParse = errors::New("parse error"s);

auto ParseError(int64_t n) -> error;
auto ConsumeField(slice<uint8_t> b) -> std::tuple<Number, Type, int64_t>;
auto ConsumeFieldValue(Number num, Type typ, slice<uint8_t> b) -> int64_t;
auto consumeFieldValueD(Number num, Type typ, slice<uint8_t> b, int64_t depth) -> int64_t;
auto AppendTag(slice<uint8_t> b, Number num, Type typ) -> slice<uint8_t>;
auto ConsumeTag(slice<uint8_t> b) -> std::tuple<Number, Type, int64_t>;
auto SizeTag(Number num) -> int64_t;
auto AppendVarint(slice<uint8_t> b, uint64_t v) -> slice<uint8_t>;
auto ConsumeVarint(slice<uint8_t> b) -> std::tuple<uint64_t, int64_t>;
auto SizeVarint(uint64_t v) -> int64_t;
auto AppendFixed32(slice<uint8_t> b, uint32_t v) -> slice<uint8_t>;
auto ConsumeFixed32(slice<uint8_t> b) -> std::tuple<uint32_t, int64_t>;
auto SizeFixed32() -> int64_t;
auto AppendFixed64(slice<uint8_t> b, uint64_t v) -> slice<uint8_t>;
auto ConsumeFixed64(slice<uint8_t> b) -> std::tuple<uint64_t, int64_t>;
auto SizeFixed64() -> int64_t;
auto AppendBytes(slice<uint8_t> b, slice<uint8_t> v) -> slice<uint8_t>;
auto ConsumeBytes(slice<uint8_t> b) -> std::tuple<slice<uint8_t>, int64_t>;
auto SizeBytes(int64_t n) -> int64_t;
auto AppendString(slice<uint8_t> b, std::string v) -> slice<uint8_t>;
auto ConsumeString(slice<uint8_t> b) -> std::tuple<std::string, int64_t>;
auto AppendGroup(slice<uint8_t> b, Number num, slice<uint8_t> v) -> slice<uint8_t>;
auto ConsumeGroup(Number num, slice<uint8_t> b) -> std::tuple<slice<uint8_t>, int64_t>;
auto SizeGroup(Number num, int64_t n) -> int64_t;
auto DecodeTag(uint64_t x) -> std::tuple<Number, Type>;
auto EncodeTag(Number num, Type typ) -> uint64_t;
auto DecodeZigZag(uint64_t x) -> int64_t;
auto EncodeZigZag(int64_t x) -> uint64_t;
auto DecodeBool(uint64_t x) -> bool;
auto EncodeBool(bool x) -> uint64_t;

} // namespace google_golang_org_protobuf_encoding_protowire
