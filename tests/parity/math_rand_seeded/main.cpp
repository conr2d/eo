#include <eo/fmt.h>
#include <eo/math/rand.h>

#include <cstdint>
#include <string_view>
#include <tuple>

using namespace eo;

struct counter;

// counter is a Source without Uint64, so Rand builds a Uint64 from two Int63 calls.
struct counter {
  static constexpr std::string_view _eo_name = "main.counter";

  int64_t n{};

  auto operator==(const counter&) const -> bool = default;

  static auto Int63(ptr<counter> c) -> int64_t;
  static void Seed(ptr<counter> c, int64_t seed);

  using _eo_methods = eo::methods<eo::method<&counter::Int63, "Int63">, eo::method<&counter::Seed, "Seed">>;
};

auto counter::Int63(ptr<counter> c) -> int64_t {
  c->n += 0x123456789;
  return c->n & 9223372036854775807;
}

void counter::Seed(ptr<counter> c, int64_t seed) {
  c->n = seed;
}

func<> eo_main() {
  for (auto [_eo_range_key, seed] :
    eo::range(slice<int64_t>::of({1, 0, -7, 42, 1099511627776, -4611686018427387904}))) {
    auto r = math::rand::New(math::rand::NewSource(seed));
    auto _eo_call_0 = math::rand::Rand::Int63(r);
    auto _eo_call_1 = math::rand::Rand::Uint32(r);
    auto _eo_call_2 = math::rand::Rand::Uint64(r);
    auto _eo_call_3 = math::rand::Rand::Int31(r);
    auto _eo_call_4 = math::rand::Rand::Int(r);
    fmt::Println(seed, _eo_call_0, _eo_call_1, _eo_call_2, _eo_call_3, _eo_call_4);
    auto _eo_call_5 = math::rand::Rand::Int63n(r, 1048576);
    auto _eo_call_6 = math::rand::Rand::Int63n(r, 1000000007);
    auto _eo_call_7 = math::rand::Rand::Int31n(r, 64);
    auto _eo_call_8 = math::rand::Rand::Int31n(r, 1000);
    auto _eo_call_9 = math::rand::Rand::Intn(r, 10);
    auto _eo_call_10 = math::rand::Rand::Intn(r, 1099511627776);
    fmt::Println(_eo_call_5, _eo_call_6, _eo_call_7, _eo_call_8, _eo_call_9, _eo_call_10);
    auto _eo_call_11 = math::rand::Rand::Float64(r);
    auto _eo_call_12 = math::rand::Rand::Float32(r);
    auto _eo_call_13 = math::rand::Rand::Perm(r, 10);
    fmt::Println(_eo_call_11, _eo_call_12, _eo_call_13);
    auto b = eo::make_slice<uint8_t>(5);
    auto [n, err] = math::rand::Rand::Read(r, b);
    fmt::Println(n, err, b);
    std::tie(n, err) = math::rand::Rand::Read(r, eo::subslice(b, 0, 3));
    fmt::Println(n, err, b);
  }

  auto r = math::rand::New(math::rand::NewSource(3));
  auto first = math::rand::Rand::Int63(r);
  math::rand::Rand::Seed(r, 3);
  fmt::Println(first == math::rand::Rand::Int63(r));

  // Seed drops the bytes that Read kept from its last Int63.
  auto b = eo::make_slice<uint8_t>(2);
  math::rand::Rand::Read(r, b);
  math::rand::Rand::Seed(r, 4);
  math::rand::Rand::Read(r, b);
  fmt::Println(b);

  // Bounds that reject about half of the values, and the bound where Intn moves to Int63n.
  for (auto i = int64_t{0}; i < 20; i++) {
    auto _eo_call_14 = math::rand::Rand::Int31n(r, 1073741825);
    auto _eo_call_15 = math::rand::Rand::Int63n(r, 4611686018427387905);
    auto _eo_call_16 = math::rand::Rand::Intn(r, 2147483647);
    auto _eo_call_17 = math::rand::Rand::Intn(r, 2147483648);
    fmt::Println(_eo_call_14, _eo_call_15, _eo_call_16, _eo_call_17);
  }

  auto s = math::rand::NewSource(9);
  auto ok = eo::type_assert_ok<math::rand::Source64>(s).second;
  fmt::Println(ok, s.Int63());

  auto c = math::rand::New(New<counter>(counter{}));
  auto _eo_call_18 = math::rand::Rand::Int63(c);
  auto _eo_call_19 = math::rand::Rand::Uint64(c);
  auto _eo_call_20 = math::rand::Rand::Intn(c, 100);
  fmt::Println(_eo_call_18, _eo_call_19, _eo_call_20);
  math::rand::Rand::Seed(c, 5);
  fmt::Println(math::rand::Rand::Int63(c));

  auto sum = int64_t{0};
  r = math::rand::New(math::rand::NewSource(11));
  for (auto i = int64_t{0}; i < 100000; i++) {
    sum += math::rand::Rand::Intn(r, 1000);
  }
  fmt::Println(sum);

  for (auto [_eo_range_key, f] : eo::range(slice<fn<void()>>::of({
         [=, &r]() mutable { math::rand::Rand::Intn(r, 0); },
         [=, &r]() mutable { math::rand::Rand::Int63n(r, -1); },
         [=, &r]() mutable { math::rand::Rand::Int31n(r, 0); },
       }))) {
    [&]() {
      eo_defer_scope;
      try {
        eo_defer([&] { fmt::Println("recovered:"s, recover()); });
        f();
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
    }();
  }
  co_return;
}
