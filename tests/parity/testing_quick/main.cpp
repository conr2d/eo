#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/math/rand.h>
#include <eo/reflect.h>
#include <eo/testing/quick.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

struct Point;
struct Inner;
struct Outer;
struct evens;
struct id;

struct Point {
  static constexpr std::string_view _eo_name = "main.Point";

  int8_t X{};
  uint16_t Y{};
  bool Z{};

  auto operator==(const Point&) const -> bool = default;
};

struct Inner {
  static constexpr std::string_view _eo_name = "main.Inner";

  bool B{};
  double F{};
  float Small{};

  auto operator==(const Inner&) const -> bool = default;
};

struct Outer {
  static constexpr std::string_view _eo_name = "main.Outer";

  ::Inner In{};
  map<uint8_t, int64_t> M{};
  slice<uint32_t> L{};
  std::array<int16_t, 3> A{};
  slice<int32_t> Name{};

  auto operator==(const Outer&) const -> bool = default;
};

// evens is a Generator: a short slice of even numbers.
struct evens : eo::defined<evens, slice<int64_t>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "main.evens";

  static auto Generate(evens _eo_receiver, ptr<math::rand::Rand> r, int64_t size) -> reflect::Value;

  using _eo_methods = eo::methods<eo::method<&evens::Generate, "Generate">>;
};

// id is a Generator through its pointer type.
struct id {
  static constexpr std::string_view _eo_name = "main.id";

  int64_t N{};

  auto operator==(const id&) const -> bool = default;

  static auto Generate(ptr<id> _eo_receiver, ptr<math::rand::Rand> r, int64_t _eo_arg_1) -> reflect::Value;

  using _eo_methods = eo::methods<eo::method<&id::Generate, "Generate">>;
};

auto evens::Generate(evens _eo_receiver, ptr<math::rand::Rand> r, int64_t size) -> reflect::Value {
  auto n = math::rand::Rand::Intn(r, 5) + size % 3;
  auto s = eo::make_slice<int64_t>(n);
  for (auto [i, _eo_range_value] : eo::range(s)) {
    eo::at(s, i) = 2 * math::rand::Rand::Intn(r, 100);
  }
  return reflect::ValueOf(s);
}

auto id::Generate(ptr<id> _eo_receiver, ptr<math::rand::Rand> r, int64_t _eo_arg_1) -> reflect::Value {
  return reflect::ValueOf(New<id>(id{.N = math::rand::Rand::Intn(r, 10)}));
}

auto seeded(int64_t seed) -> ptr<testing::quick::Config> {
  return New<testing::quick::Config>(
    testing::quick::Config{.MaxCount = 20, .Rand = math::rand::New(math::rand::NewSource(seed))});
}

func<> eo_main() {
  auto r = math::rand::New(math::rand::NewSource(7));
  for (auto [_eo_range_key, t] : eo::range(slice<reflect::Type>::of({
         reflect::TypeFor<bool>(),
         reflect::TypeFor<int64_t>(),
         reflect::TypeFor<uint8_t>(),
         reflect::TypeFor<float>(),
         reflect::TypeFor<std::string>(),
         reflect::TypeFor<slice<int16_t>>(),
         reflect::TypeFor<map<int8_t, bool>>(),
         reflect::TypeFor<ptr<uint64_t>>(),
         reflect::TypeFor<std::array<int64_t, 4>>(),
         reflect::TypeFor<map<int8_t, slice<uint8_t>>>(),
         reflect::TypeFor<slice<slice<int8_t>>>(),
         reflect::TypeFor<std::array<slice<bool>, 2>>(),
         reflect::TypeFor<Point>(),
         reflect::TypeFor<Outer>(),
         reflect::TypeFor<evens>(),
         reflect::TypeFor<ptr<id>>(),
         reflect::TypeFor<chan<int64_t>>(),
       }))) {
    auto [v, ok] = testing::quick::Value(t, r);
    if (!ok) {
      fmt::Println(t, "no value"s);
      continue;
    }
    if (reflect::Value::Kind(v) == reflect::String) {
      auto _eo_call_0 = reflect::Value::String(v);
      fmt::Println(t, eo::runes_from_string(_eo_call_0));
      continue;
    }
    if (reflect::Value::Kind(v) == reflect::Pointer && !reflect::Value::IsNil(v) &&
      reflect::Value::Kind(reflect::Value::Elem(v)) != reflect::Struct) {
      auto _eo_call_1 = reflect::Value::Interface(reflect::Value::Elem(v));
      fmt::Printf("%v &%#v\n"s, t, _eo_call_1);
      continue;
    }
    fmt::Printf("%v %#v\n"s, t, reflect::Value::Interface(v));
  }

  fmt::Println(testing::quick::Check(
    [=](evens e) mutable -> bool {
      for (auto [_eo_range_key, x] : eo::range(e)) {
        if (x % 2 != 0) {
          return false;
        }
      }
      return true;
    },
    seeded(1)));

  auto err =
    testing::quick::Check([=](uint8_t x, ptr<id> p) mutable -> bool { return int64_t(x) % 7 != 3 || p == nullptr; },
      seeded(2));
  fmt::Println(err);
  auto cErr = New<ptr<testing::quick::CheckError>>();
  if (errors::As(err, cErr)) {
    fmt::Println((*cErr)->Count, eo::len((*cErr)->In));
  }

  fmt::Println(
    testing::quick::CheckEqual([=](int16_t a, int16_t b) mutable -> int32_t { return int32_t(a) + int32_t(b); },
      [=](int16_t a, int16_t b) mutable -> int32_t { return int32_t(b) + int32_t(a); },
      seeded(3)));

  err = testing::quick::CheckEqual([=](evens e) mutable -> std::tuple<int64_t, error> { return {eo::len(e), nullptr}; },
    [=](evens e) mutable -> std::tuple<int64_t, error> { return {eo::len(e) % 3, nullptr}; },
    seeded(4));
  fmt::Println(err);
  if (auto [eqErr, ok] = eo::type_assert_ok<ptr<testing::quick::CheckEqualError>>(err); ok) {
    fmt::Println(eqErr->CheckError.Count, eo::at(eqErr->CheckError.In, 0), eqErr->Out1, eqErr->Out2);
    fmt::Println(eo::type_assert<slice<int64_t>>(eo::at(eqErr->CheckError.In, 0)));
  }

  auto calls = New<int64_t>(int64_t{0});
  auto cfg = New<testing::quick::Config>(testing::quick::Config{
    .MaxCountScale = 0.5,
    .Values =
      [=](slice<reflect::Value> args, ptr<math::rand::Rand> r) mutable {
        (*calls)++;
        eo::at(args, 0) = reflect::ValueOf(*calls);
      },
  });
  auto _eo_call_2 = testing::quick::Check([=](int64_t n) mutable -> bool { return n > 0; }, cfg);
  fmt::Println(_eo_call_2, *calls);

  *calls = 0;
  auto _eo_call_3 = testing::quick::Check(
    [=](bool b) mutable -> bool {
      (*calls)++;
      return true;
    },
    nullptr);
  fmt::Println(_eo_call_3, *calls);

  fmt::Println(testing::quick::Check([=](int64_t _eo_arg_0) mutable -> int64_t { return 0; }, nullptr));
  fmt::Println(
    testing::quick::Check([=](int64_t _eo_arg_0) mutable -> std::tuple<bool, error> { return {true, nullptr}; },
      nullptr));
  fmt::Println(testing::quick::CheckEqual([=](int64_t _eo_arg_0) mutable -> int64_t { return 0; },
    [=](int8_t _eo_arg_0) mutable -> int64_t { return 0; },
    nullptr));
  fmt::Println(testing::quick::Check([=](chan<int64_t> c) mutable -> bool { return true; }, nullptr));
  auto setup = New<testing::quick::SetupError>();
  auto _eo_call_4 = errors::As(testing::quick::Check([=]() mutable {}, nullptr), setup);
  fmt::Println(_eo_call_4, *setup);
  co_return;
}
