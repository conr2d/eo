#pragma once

// google.golang.org/protobuf/internal/errors at v1.36.11, the module version of raft's go.mod,
// translated from errors.go: the names that protowire and the proto shim use.
//
// Go's prefix is "proto: " with either regular spaces or non-breaking spaces (U+00A0), chosen by
// internal/detrand from a hash of the running binary, so that programs do not depend on the text.
// The translation always uses regular spaces. A program that compares error text is outside the
// mapping, as it is for Go itself between two binaries.

#include <eo/errors.h>
#include <eo/fmt.h>

#include <string>
#include <string_view>

using namespace eo;

namespace google_golang_org_protobuf_internal_errors {

namespace _eo_package = ::google_golang_org_protobuf_internal_errors;

// Error is a sentinel matching all errors produced by this package.
inline error Error = errors::New("protobuf error"s);

struct prefixError {
  static constexpr std::string_view _eo_name = "errors.prefixError";

  std::string s{};

  auto operator==(const prefixError&) const -> bool = default;

  static auto Error(ptr<prefixError> e) -> std::string;
  static auto Unwrap(ptr<prefixError> e) -> error;

  using _eo_methods = eo::methods<eo::method<&prefixError::Error, "Error">, eo::method<&prefixError::Unwrap, "Unwrap">>;
};

inline const std::string prefix = "proto: "s;

// New formats a string according to the format specifier and arguments and
// returns an error that has a "proto" prefix.
inline auto New(std::string f) -> error {
  return error(eo::New<prefixError>(prefixError{f}));
}

inline auto prefixError::Error(ptr<prefixError> e) -> std::string {
  return prefix + e->s;
}

inline auto prefixError::Unwrap(ptr<prefixError> e) -> error {
  return _eo_package::Error;
}

} // namespace google_golang_org_protobuf_internal_errors
