// Copyright 2018 The Go Authors. All rights reserved.
// Use of this source code is governed by a BSD-style
// license that can be found in the LICENSE file.

#include "google.golang.org/protobuf/encoding/protowire/package.h"

namespace google_golang_org_protobuf_encoding_protowire {

auto Number::IsValid(Number n) -> bool {
  return MinValidNumber <= n && n <= MaxValidNumber;
}

// ParseError converts an error code into an error value.
// This returns nil if n is a non-negative number.
auto ParseError(int64_t n) -> error {
  if (n >= 0) {
    return nullptr;
  }
  if (auto _eo_switch = n; _eo_switch == errCodeTruncated) {
    return io::ErrUnexpectedEOF;
  } else if (_eo_switch == errCodeFieldNumber) {
    return errFieldNumber;
  } else if (_eo_switch == errCodeOverflow) {
    return errOverflow;
  } else if (_eo_switch == errCodeReserved) {
    return errReserved;
  } else if (_eo_switch == errCodeEndGroup) {
    return errEndGroup;
  } else {
    return errParse;
  }
}

// ConsumeField parses an entire field record (both tag and value) and returns
// the field number, the wire type, and the total length.
// This returns a negative length upon an error (see [ParseError]).
//
// The total length includes the tag header and the end group marker (if the
// field is a group).
auto ConsumeField(slice<uint8_t> b) -> std::tuple<Number, Type, int64_t> {
  auto [num, typ, n] = ConsumeTag(b);
  if (n < 0) {
    return {Number{0}, Type{0}, n}; // forward error code
  }
  auto m = ConsumeFieldValue(num, typ, eo::subslice(b, n));
  if (m < 0) {
    return {Number{0}, Type{0}, m}; // forward error code
  }
  return {num, typ, n + m};
}

// ConsumeFieldValue parses a field value and returns its length.
// This assumes that the field [Number] and wire [Type] have already been parsed.
// This returns a negative length upon an error (see [ParseError]).
//
// When parsing a group, the length includes the end group marker and
// the end group is verified to match the starting field number.
auto ConsumeFieldValue(Number num, Type typ, slice<uint8_t> b) -> int64_t {
  return consumeFieldValueD(num, typ, b, DefaultRecursionLimit);
}

auto consumeFieldValueD(Number num, Type typ, slice<uint8_t> b, int64_t depth) -> int64_t {
  int64_t n{};
  if (auto _eo_switch = typ; _eo_switch == VarintType) {
    n = std::get<1>(ConsumeVarint(b));
    return n;
  } else if (_eo_switch == Fixed32Type) {
    n = std::get<1>(ConsumeFixed32(b));
    return n;
  } else if (_eo_switch == Fixed64Type) {
    n = std::get<1>(ConsumeFixed64(b));
    return n;
  } else if (_eo_switch == BytesType) {
    n = std::get<1>(ConsumeBytes(b));
    return n;
  } else if (_eo_switch == StartGroupType) {
    if (depth < 0) {
      return errCodeRecursionDepth;
    }
    auto n0 = eo::len(b);
    for (;;) {
      auto [num2, typ2, n] = ConsumeTag(b);
      if (n < 0) {
        return n; // forward error code
      }
      b = eo::subslice(b, n);
      if (typ2 == EndGroupType) {
        if (num != num2) {
          return errCodeEndGroup;
        }
        return n0 - eo::len(b);
      }

      n = consumeFieldValueD(num2, typ2, b, depth - 1);
      if (n < 0) {
        return n; // forward error code
      }
      b = eo::subslice(b, n);
    }
  } else if (_eo_switch == EndGroupType) {
    return errCodeEndGroup;
  } else {
    return errCodeReserved;
  }
}

// AppendTag encodes num and typ as a varint-encoded tag and appends it to b.
auto AppendTag(slice<uint8_t> b, Number num, Type typ) -> slice<uint8_t> {
  return AppendVarint(b, EncodeTag(num, typ));
}

// ConsumeTag parses b as a varint-encoded tag, reporting its length.
// This returns a negative length upon an error (see [ParseError]).
auto ConsumeTag(slice<uint8_t> b) -> std::tuple<Number, Type, int64_t> {
  auto [v, n] = ConsumeVarint(b);
  if (n < 0) {
    return {Number{0}, Type{0}, n}; // forward error code
  }
  auto [num, typ] = DecodeTag(v);
  if (num < MinValidNumber) {
    return {Number{0}, Type{0}, errCodeFieldNumber};
  }
  return {num, typ, n};
}

auto SizeTag(Number num) -> int64_t {
  return SizeVarint(EncodeTag(num, Type{0})); // wire type has no effect on size
}

// AppendVarint appends v to b as a varint-encoded uint64.
auto AppendVarint(slice<uint8_t> b, uint64_t v) -> slice<uint8_t> {
  if (v < (uint64_t{1} << 7)) {
    b = eo::append(b, {uint8_t(v)});
  } else if (v < (uint64_t{1} << 14)) {
    b = eo::append(b, {uint8_t(((v >> 0) & 0x7f) | 0x80), uint8_t(v >> 7)});
  } else if (v < (uint64_t{1} << 21)) {
    b = eo::append(b, {uint8_t(((v >> 0) & 0x7f) | 0x80), uint8_t(((v >> 7) & 0x7f) | 0x80), uint8_t(v >> 14)});
  } else if (v < (uint64_t{1} << 28)) {
    b = eo::append(b,
      {uint8_t(((v >> 0) & 0x7f) | 0x80),
        uint8_t(((v >> 7) & 0x7f) | 0x80),
        uint8_t(((v >> 14) & 0x7f) | 0x80),
        uint8_t(v >> 21)});
  } else if (v < (uint64_t{1} << 35)) {
    b = eo::append(b,
      {uint8_t(((v >> 0) & 0x7f) | 0x80),
        uint8_t(((v >> 7) & 0x7f) | 0x80),
        uint8_t(((v >> 14) & 0x7f) | 0x80),
        uint8_t(((v >> 21) & 0x7f) | 0x80),
        uint8_t(v >> 28)});
  } else if (v < (uint64_t{1} << 42)) {
    b = eo::append(b,
      {uint8_t(((v >> 0) & 0x7f) | 0x80),
        uint8_t(((v >> 7) & 0x7f) | 0x80),
        uint8_t(((v >> 14) & 0x7f) | 0x80),
        uint8_t(((v >> 21) & 0x7f) | 0x80),
        uint8_t(((v >> 28) & 0x7f) | 0x80),
        uint8_t(v >> 35)});
  } else if (v < (uint64_t{1} << 49)) {
    b = eo::append(b,
      {uint8_t(((v >> 0) & 0x7f) | 0x80),
        uint8_t(((v >> 7) & 0x7f) | 0x80),
        uint8_t(((v >> 14) & 0x7f) | 0x80),
        uint8_t(((v >> 21) & 0x7f) | 0x80),
        uint8_t(((v >> 28) & 0x7f) | 0x80),
        uint8_t(((v >> 35) & 0x7f) | 0x80),
        uint8_t(v >> 42)});
  } else if (v < (uint64_t{1} << 56)) {
    b = eo::append(b,
      {uint8_t(((v >> 0) & 0x7f) | 0x80),
        uint8_t(((v >> 7) & 0x7f) | 0x80),
        uint8_t(((v >> 14) & 0x7f) | 0x80),
        uint8_t(((v >> 21) & 0x7f) | 0x80),
        uint8_t(((v >> 28) & 0x7f) | 0x80),
        uint8_t(((v >> 35) & 0x7f) | 0x80),
        uint8_t(((v >> 42) & 0x7f) | 0x80),
        uint8_t(v >> 49)});
  } else if (v < (uint64_t{1} << 63)) {
    b = eo::append(b,
      {uint8_t(((v >> 0) & 0x7f) | 0x80),
        uint8_t(((v >> 7) & 0x7f) | 0x80),
        uint8_t(((v >> 14) & 0x7f) | 0x80),
        uint8_t(((v >> 21) & 0x7f) | 0x80),
        uint8_t(((v >> 28) & 0x7f) | 0x80),
        uint8_t(((v >> 35) & 0x7f) | 0x80),
        uint8_t(((v >> 42) & 0x7f) | 0x80),
        uint8_t(((v >> 49) & 0x7f) | 0x80),
        uint8_t(v >> 56)});
  } else {
    b = eo::append(b,
      {uint8_t(((v >> 0) & 0x7f) | 0x80),
        uint8_t(((v >> 7) & 0x7f) | 0x80),
        uint8_t(((v >> 14) & 0x7f) | 0x80),
        uint8_t(((v >> 21) & 0x7f) | 0x80),
        uint8_t(((v >> 28) & 0x7f) | 0x80),
        uint8_t(((v >> 35) & 0x7f) | 0x80),
        uint8_t(((v >> 42) & 0x7f) | 0x80),
        uint8_t(((v >> 49) & 0x7f) | 0x80),
        uint8_t(((v >> 56) & 0x7f) | 0x80),
        1});
  }
  return b;
}

// ConsumeVarint parses b as a varint-encoded uint64, reporting its length.
// This returns a negative length upon an error (see [ParseError]).
auto ConsumeVarint(slice<uint8_t> b) -> std::tuple<uint64_t, int64_t> {
  uint64_t v{};
  uint64_t y{};
  if (eo::len(b) <= 0) {
    return {0, errCodeTruncated};
  }
  v = uint64_t(eo::at(b, 0));
  if (v < 0x80) {
    return {v, 1};
  }
  v -= 0x80;

  if (eo::len(b) <= 1) {
    return {0, errCodeTruncated};
  }
  y = uint64_t(eo::at(b, 1));
  v += y << 7;
  if (y < 0x80) {
    return {v, 2};
  }
  v -= uint64_t{0x80} << 7;

  if (eo::len(b) <= 2) {
    return {0, errCodeTruncated};
  }
  y = uint64_t(eo::at(b, 2));
  v += y << 14;
  if (y < 0x80) {
    return {v, 3};
  }
  v -= uint64_t{0x80} << 14;

  if (eo::len(b) <= 3) {
    return {0, errCodeTruncated};
  }
  y = uint64_t(eo::at(b, 3));
  v += y << 21;
  if (y < 0x80) {
    return {v, 4};
  }
  v -= uint64_t{0x80} << 21;

  if (eo::len(b) <= 4) {
    return {0, errCodeTruncated};
  }
  y = uint64_t(eo::at(b, 4));
  v += y << 28;
  if (y < 0x80) {
    return {v, 5};
  }
  v -= uint64_t{0x80} << 28;

  if (eo::len(b) <= 5) {
    return {0, errCodeTruncated};
  }
  y = uint64_t(eo::at(b, 5));
  v += y << 35;
  if (y < 0x80) {
    return {v, 6};
  }
  v -= uint64_t{0x80} << 35;

  if (eo::len(b) <= 6) {
    return {0, errCodeTruncated};
  }
  y = uint64_t(eo::at(b, 6));
  v += y << 42;
  if (y < 0x80) {
    return {v, 7};
  }
  v -= uint64_t{0x80} << 42;

  if (eo::len(b) <= 7) {
    return {0, errCodeTruncated};
  }
  y = uint64_t(eo::at(b, 7));
  v += y << 49;
  if (y < 0x80) {
    return {v, 8};
  }
  v -= uint64_t{0x80} << 49;

  if (eo::len(b) <= 8) {
    return {0, errCodeTruncated};
  }
  y = uint64_t(eo::at(b, 8));
  v += y << 56;
  if (y < 0x80) {
    return {v, 9};
  }
  v -= uint64_t{0x80} << 56;

  if (eo::len(b) <= 9) {
    return {0, errCodeTruncated};
  }
  y = uint64_t(eo::at(b, 9));
  v += y << 63;
  if (y < 2) {
    return {v, 10};
  }
  return {0, errCodeOverflow};
}

// SizeVarint returns the encoded size of a varint.
// The size is guaranteed to be within 1 and 10, inclusive.
auto SizeVarint(uint64_t v) -> int64_t {
  // This computes 1 + (bits.Len64(v)-1)/7.
  // 9/64 is a good enough approximation of 1/7
  v |= 1;

  auto log2value = uint32_t(bits::LeadingZeros64(v)) ^ 63;
  return int64_t((log2value * 9 + (64 + 9)) / 64);
}

// AppendFixed32 appends v to b as a little-endian uint32.
auto AppendFixed32(slice<uint8_t> b, uint32_t v) -> slice<uint8_t> {
  return eo::append(b, {uint8_t(v >> 0), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)});
}

// ConsumeFixed32 parses b as a little-endian uint32, reporting its length.
// This returns a negative length upon an error (see [ParseError]).
auto ConsumeFixed32(slice<uint8_t> b) -> std::tuple<uint32_t, int64_t> {
  if (eo::len(b) < 4) {
    return {0, errCodeTruncated};
  }
  auto v = uint32_t(eo::at(b, 0)) << 0 | uint32_t(eo::at(b, 1)) << 8 | uint32_t(eo::at(b, 2)) << 16 |
    uint32_t(eo::at(b, 3)) << 24;
  return {v, 4};
}

// SizeFixed32 returns the encoded size of a fixed32; which is always 4.
auto SizeFixed32() -> int64_t {
  return 4;
}

// AppendFixed64 appends v to b as a little-endian uint64.
auto AppendFixed64(slice<uint8_t> b, uint64_t v) -> slice<uint8_t> {
  return eo::append(b,
    {uint8_t(v >> 0),
      uint8_t(v >> 8),
      uint8_t(v >> 16),
      uint8_t(v >> 24),
      uint8_t(v >> 32),
      uint8_t(v >> 40),
      uint8_t(v >> 48),
      uint8_t(v >> 56)});
}

// ConsumeFixed64 parses b as a little-endian uint64, reporting its length.
// This returns a negative length upon an error (see [ParseError]).
auto ConsumeFixed64(slice<uint8_t> b) -> std::tuple<uint64_t, int64_t> {
  if (eo::len(b) < 8) {
    return {0, errCodeTruncated};
  }
  auto v = uint64_t(eo::at(b, 0)) << 0 | uint64_t(eo::at(b, 1)) << 8 | uint64_t(eo::at(b, 2)) << 16 |
    uint64_t(eo::at(b, 3)) << 24 | uint64_t(eo::at(b, 4)) << 32 | uint64_t(eo::at(b, 5)) << 40 |
    uint64_t(eo::at(b, 6)) << 48 | uint64_t(eo::at(b, 7)) << 56;
  return {v, 8};
}

// SizeFixed64 returns the encoded size of a fixed64; which is always 8.
auto SizeFixed64() -> int64_t {
  return 8;
}

// AppendBytes appends v to b as a length-prefixed bytes value.
auto AppendBytes(slice<uint8_t> b, slice<uint8_t> v) -> slice<uint8_t> {
  return eo::append_slice(AppendVarint(b, uint64_t(eo::len(v))), v);
}

// ConsumeBytes parses b as a length-prefixed bytes value, reporting its length.
// This returns a negative length upon an error (see [ParseError]).
auto ConsumeBytes(slice<uint8_t> b) -> std::tuple<slice<uint8_t>, int64_t> {
  auto [m, n] = ConsumeVarint(b);
  if (n < 0) {
    return {nullptr, n}; // forward error code
  }
  if (m > uint64_t(eo::len(eo::subslice(b, n)))) {
    return {nullptr, errCodeTruncated};
  }
  return {eo::subslice(eo::subslice(b, n), 0, m), n + int64_t(m)};
}

// SizeBytes returns the encoded size of a length-prefixed bytes value,
// given only the length.
auto SizeBytes(int64_t n) -> int64_t {
  return SizeVarint(uint64_t(n)) + n;
}

// AppendString appends v to b as a length-prefixed bytes value.
auto AppendString(slice<uint8_t> b, std::string v) -> slice<uint8_t> {
  return eo::append_slice(AppendVarint(b, uint64_t(eo::len(v))), v);
}

// ConsumeString parses b as a length-prefixed bytes value, reporting its length.
// This returns a negative length upon an error (see [ParseError]).
auto ConsumeString(slice<uint8_t> b) -> std::tuple<std::string, int64_t> {
  auto [bb, n] = ConsumeBytes(b);
  return {eo::string_from_bytes(bb), n};
}

// AppendGroup appends v to b as group value, with a trailing end group marker.
// The value v must not contain the end marker.
auto AppendGroup(slice<uint8_t> b, Number num, slice<uint8_t> v) -> slice<uint8_t> {
  return AppendVarint(eo::append_slice(b, v), EncodeTag(num, EndGroupType));
}

// ConsumeGroup parses b as a group value until the trailing end group marker,
// and verifies that the end marker matches the provided num. The value v
// does not contain the end marker, while the length does contain the end marker.
// This returns a negative length upon an error (see [ParseError]).
auto ConsumeGroup(Number num, slice<uint8_t> b) -> std::tuple<slice<uint8_t>, int64_t> {
  slice<uint8_t> v{};
  int64_t n{};
  n = ConsumeFieldValue(num, StartGroupType, b);
  if (n < 0) {
    return {nullptr, n}; // forward error code
  }
  b = eo::subslice(b, 0, n);

  // Truncate off end group marker, but need to handle denormalized varints.
  // Assuming end marker is never 0 (which is always the case since
  // EndGroupType is non-zero), we can truncate all trailing bytes where the
  // lower 7 bits are all zero (implying that the varint is denormalized).
  while (eo::len(b) > 0 && (eo::at(b, eo::len(b) - 1) & 0x7f) == 0) {
    b = eo::subslice(b, 0, eo::len(b) - 1);
  }
  b = eo::subslice(b, 0, eo::len(b) - SizeTag(num));
  return {b, n};
}

// SizeGroup returns the encoded size of a group, given only the length.
auto SizeGroup(Number num, int64_t n) -> int64_t {
  return n + SizeTag(num);
}

// DecodeTag decodes the field [Number] and wire [Type] from its unified form.
// The [Number] is -1 if the decoded field number overflows int32.
// Other than overflow, this does not check for field number validity.
auto DecodeTag(uint64_t x) -> std::tuple<Number, Type> {
  // NOTE: MessageSet allows for larger field numbers than normal.
  if (x >> 3 > uint64_t(math::MaxInt32)) {
    return {Number{-1}, Type{0}};
  }
  return {Number(int32_t(x >> 3)), Type(int8_t(x & 7))};
}

// EncodeTag encodes the field [Number] and wire [Type] into its unified form.
auto EncodeTag(Number num, Type typ) -> uint64_t {
  return uint64_t(int32_t(num)) << 3 | uint64_t(int8_t(typ & Type{7}));
}

// DecodeZigZag decodes a zig-zag-encoded uint64 as an int64.
auto DecodeZigZag(uint64_t x) -> int64_t {
  return int64_t(x >> 1) ^ int64_t(x) << 63 >> 63;
}

// EncodeZigZag encodes an int64 as a zig-zag-encoded uint64.
auto EncodeZigZag(int64_t x) -> uint64_t {
  return uint64_t(x << 1) ^ uint64_t(x >> 63);
}

// DecodeBool decodes a uint64 as a bool.
auto DecodeBool(uint64_t x) -> bool {
  return x != 0;
}

// EncodeBool encodes a bool as a uint64.
auto EncodeBool(bool x) -> uint64_t {
  if (x) {
    return 1;
  }
  return 0;
}

} // namespace google_golang_org_protobuf_encoding_protowire
