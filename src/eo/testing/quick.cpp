// Copyright (c) 2026 Jeeyong Um
// SPDX-License-Identifier: MIT
//
// Go's testing/quick, ported from Go 1.26's quick.go. Copyright 2009 The Go Authors; the Go source
// is under a BSD-style license.

#include <eo/testing/quick.h>

#include <eo/strings.h>
#include <eo/time.h>

#include <limits>

namespace eo::testing::quick {

namespace {

  // randFloat32 generates a random float taking the full range of a float32.
  auto randFloat32(ptr<math::rand::Rand> rand) -> float {
    auto f = math::rand::Rand::Float64(rand) * static_cast<double>(std::numeric_limits<float>::max());
    if ((math::rand::Rand::Int(rand) & 1) == 1) {
      f = -f;
    }
    return static_cast<float>(f);
  }

  // randFloat64 generates a random float taking the full range of a float64.
  auto randFloat64(ptr<math::rand::Rand> rand) -> double {
    auto f = math::rand::Rand::Float64(rand) * std::numeric_limits<double>::max();
    if ((math::rand::Rand::Int(rand) & 1) == 1) {
      f = -f;
    }
    return f;
  }

  // randInt64 returns a random int64.
  auto randInt64(ptr<math::rand::Rand> rand) -> int64_t {
    return static_cast<int64_t>(math::rand::Rand::Uint64(rand));
  }

  // complexSize is the maximum length of arbitrary values that contain other
  // values.
  constexpr int64_t complexSize = 50;

  // sizedValue returns an arbitrary value of the given type. The size
  // hint is used for shrinking as a function of indirection level so
  // that recursive data structures will terminate.
  auto sizedValue(reflect::Type t, ptr<math::rand::Rand> rand, int64_t size) -> std::tuple<reflect::Value, bool> {
    // An Eo interface cannot hold a channel or a function, which Eo's defined types never are, so
    // such a type is not a Generator.
    if (t.Kind() != reflect::Chan && t.Kind() != reflect::Func) {
      if (auto [m, ok] = reflect::TypeAssert<Generator>(reflect::Zero(t)); ok) {
        return {m.Generate(rand, size), true};
      }
    }

    auto v = reflect::Value::Elem(reflect::New(t));
    auto concrete = t;
    auto kind = concrete.Kind();
    if (kind == reflect::Bool) {
      reflect::Value::SetBool(v, (math::rand::Rand::Int(rand) & 1) == 0);
    } else if (kind == reflect::Float32) {
      reflect::Value::SetFloat(v, static_cast<double>(randFloat32(rand)));
    } else if (kind == reflect::Float64) {
      reflect::Value::SetFloat(v, randFloat64(rand));
    } else if (kind == reflect::Int16 || kind == reflect::Int32 || kind == reflect::Int64 || kind == reflect::Int8 ||
      kind == reflect::Int) {
      reflect::Value::SetInt(v, randInt64(rand));
    } else if (kind == reflect::Uint16 || kind == reflect::Uint32 || kind == reflect::Uint64 ||
      kind == reflect::Uint8 || kind == reflect::Uint || kind == reflect::Uintptr) {
      reflect::Value::SetUint(v, static_cast<uint64_t>(randInt64(rand)));
    } else if (kind == reflect::Map) {
      auto numElems = math::rand::Rand::Intn(rand, size);
      reflect::Value::Set(v, reflect::MakeMap(concrete));
      for (int64_t i = 0; i < numElems; i++) {
        auto [key, ok1] = sizedValue(concrete.Key(), rand, size);
        auto [value, ok2] = sizedValue(concrete.Elem(), rand, size);
        if (!ok1 || !ok2) {
          return {reflect::Value{}, false};
        }
        reflect::Value::SetMapIndex(v, key, value);
      }
    } else if (kind == reflect::Pointer) {
      if (math::rand::Rand::Intn(rand, size) == 0) {
        reflect::Value::SetZero(v); // Generate nil pointer.
      } else {
        auto [elem, ok] = sizedValue(concrete.Elem(), rand, size);
        if (!ok) {
          return {reflect::Value{}, false};
        }
        reflect::Value::Set(v, reflect::New(concrete.Elem()));
        reflect::Value::Set(reflect::Value::Elem(v), elem);
      }
    } else if (kind == reflect::Slice) {
      auto numElems = math::rand::Rand::Intn(rand, size);
      auto sizeLeft = size - numElems;
      reflect::Value::Set(v, reflect::MakeSlice(concrete, numElems, numElems));
      for (int64_t i = 0; i < numElems; i++) {
        auto [elem, ok] = sizedValue(concrete.Elem(), rand, sizeLeft);
        if (!ok) {
          return {reflect::Value{}, false};
        }
        reflect::Value::Set(reflect::Value::Index(v, i), elem);
      }
    } else if (kind == reflect::Array) {
      for (int64_t i = 0; i < reflect::Value::Len(v); i++) {
        auto [elem, ok] = sizedValue(concrete.Elem(), rand, size);
        if (!ok) {
          return {reflect::Value{}, false};
        }
        reflect::Value::Set(reflect::Value::Index(v, i), elem);
      }
    } else if (kind == reflect::String) {
      auto numChars = math::rand::Rand::Intn(rand, complexSize);
      auto codePoints = eo::make_slice<int32_t>(numChars);
      for (int64_t i = 0; i < numChars; i++) {
        eo::at(codePoints, i) = static_cast<int32_t>(math::rand::Rand::Intn(rand, 0x10ffff));
      }
      reflect::Value::SetString(v, eo::string_from_runes(codePoints));
    } else if (kind == reflect::Struct) {
      auto n = reflect::Value::NumField(v);
      // Divide sizeLeft evenly among the struct fields.
      auto sizeLeft = size;
      if (n > sizeLeft) {
        sizeLeft = 1;
      } else if (n > 0) {
        sizeLeft /= n;
      }
      for (int64_t i = 0; i < n; i++) {
        auto [elem, ok] = sizedValue(concrete.Field(i).Type, rand, sizeLeft);
        if (!ok) {
          return {reflect::Value{}, false};
        }
        reflect::Value::Set(reflect::Value::Field(v, i), elem);
      }
    } else {
      return {reflect::Value{}, false};
    }

    return {v, true};
  }

  auto toString(slice<any> interfaces) -> std::string {
    auto s = eo::make_slice<std::string>(eo::len(interfaces));
    for (int64_t i = 0; i < eo::len(interfaces); i++) {
      eo::at(s, i) = fmt::Sprintf("%#v", eo::at(interfaces, i));
    }
    return strings::Join(s, ", ");
  }

} // namespace

auto Value(reflect::Type t, ptr<math::rand::Rand> rand) -> std::tuple<reflect::Value, bool> {
  return sizedValue(t, rand, complexSize);
}

// getRand returns the *rand.Rand to use for a given Config.
auto Config::getRand(ptr<Config> c) -> ptr<math::rand::Rand> {
  if (c->Rand == nullptr) {
    return math::rand::New(math::rand::NewSource(time::Time::UnixNano(time::Now())));
  }
  return c->Rand;
}

// getMaxCount returns the maximum number of iterations to run for a given
// Config.
auto Config::getMaxCount(ptr<Config> c) -> int64_t {
  auto maxCount = c->MaxCount;
  if (maxCount == 0) {
    if (c->MaxCountScale != 0) {
      maxCount = static_cast<int64_t>(c->MaxCountScale * static_cast<double>(detail::defaultMaxCount));
    } else {
      maxCount = detail::defaultMaxCount;
    }
  }
  return maxCount;
}

auto CheckError::Error(ptr<CheckError> s) -> std::string {
  return fmt::Sprintf("#%d: failed on input %s", s->Count, toString(s->In));
}

auto CheckEqualError::Error(ptr<CheckEqualError> s) -> std::string {
  return fmt::Sprintf("#%d: failed on input %s. Output 1: %s. Output 2: %s",
    s->CheckError.Count,
    toString(s->CheckError.In),
    toString(s->Out1),
    toString(s->Out2));
}

namespace detail {

  // arbitraryValues writes Values to args such that args contains Values
  // suitable for calling f.
  auto arbitraryValues(
    slice<reflect::Value> args, slice<reflect::Type> in, ptr<Config> config, ptr<math::rand::Rand> rand) -> error {
    if (config->Values != nullptr) {
      config->Values(args, rand);
      return nullptr;
    }

    for (int64_t j = 0; j < eo::len(args); j++) {
      auto ok = false;
      std::tie(eo::at(args, j), ok) = Value(eo::at(in, j), rand);
      if (!ok) {
        return SetupError{fmt::Sprintf("cannot create arbitrary value of type %s for argument %d", eo::at(in, j), j)};
      }
    }

    return nullptr;
  }

  auto toInterfaces(slice<reflect::Value> values) -> slice<any> {
    auto ret = eo::make_slice<any>(eo::len(values));
    for (int64_t i = 0; i < eo::len(values); i++) {
      eo::at(ret, i) = reflect::Value::Interface(eo::at(values, i));
    }
    return ret;
  }

} // namespace detail

} // namespace eo::testing::quick
