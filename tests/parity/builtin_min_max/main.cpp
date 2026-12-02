// The builtins min and max: integers of every size and sign, floats with NaN, signed zeros, and
// infinities, strings compared byte by byte, defined types, one argument and many, and the order
// in which the arguments are evaluated.
#include <eo/fmt.h>
#include <eo/math.h>

#include <cstdint>
#include <string>
#include <string_view>

using namespace eo;

struct Index;
struct Celsius;
struct Name;

struct Index : eo::defined<Index, uint64_t> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "main.Index";
};

struct Celsius : eo::defined<Celsius, double> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "main.Celsius";
};

struct Name : eo::defined<Name, std::string> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "main.Name";
};

slice<std::string> trace{};

auto note(std::string s, int64_t v) -> int64_t {
  trace = eo::append(trace, {s});
  return v;
}

auto sign(double f) -> std::string {
  if (math::Signbit(f)) {
    return "-"s;
  }
  return "+"s;
}

func<> eo_main() {
  int8_t i8a = int8_t{-128}, i8b = int8_t{127};
  uint8_t u8a = uint8_t{0}, u8b = uint8_t{255};
  int64_t i64a = math::MinInt64, i64b = math::MaxInt64;
  uint64_t u64a = uint64_t{1}, u64b = math::MaxUint64;
  int64_t ia = int64_t{3}, ib = int64_t{-7}, ic = int64_t{5};
  fmt::Println(eo::min(i8a, i8b), eo::max(i8a, i8b));
  fmt::Println(eo::min(u8a, u8b), eo::max(u8a, u8b));
  fmt::Println(eo::min(i64a, i64b), eo::max(i64a, i64b));
  fmt::Println(eo::min(u64a, u64b), eo::max(u64a, u64b));
  fmt::Println(eo::min(ia, ib, ic), eo::max(ia, ib, ic), eo::min(ia), eo::max(ic));
  fmt::Println(eo::min(ia, int64_t{4}),
    eo::max(ia, int64_t{4}),
    eo::min(u64a + 1, uint64_t{2}),
    eo::max(u64b - 1, uint64_t{1}));

  Index idx1 = Index{9}, idx2 = Index{4};
  auto m = eo::min(idx1, idx2);
  fmt::Printf("%T %v %v\n"s, m, m, eo::max(idx1, idx2));

  auto nan = math::NaN();
  auto inf = math::Inf(1);
  auto ninf = math::Inf(-1);
  auto pz = double{0.0};
  auto nz = math::Copysign(0, -1);
  fmt::Println(eo::min(double{1.5}, nan), eo::max(nan, double{1.5}), eo::min(nan, inf), eo::max(ninf, nan));
  fmt::Println(eo::min(inf, ninf, double{0.25}),
    eo::max(inf, ninf, double{0.25}),
    eo::min(ninf, double{-1e308}),
    eo::max(inf, double{1e308}));
  fmt::Println(sign(eo::min(pz, nz)), sign(eo::min(nz, pz)), sign(eo::max(pz, nz)), sign(eo::max(nz, pz)));
  fmt::Println(sign(eo::min(pz, pz)), sign(eo::min(nz, nz)), sign(eo::max(pz, pz)), sign(eo::max(nz, nz)));
  fmt::Println(sign(eo::min(pz, nz, pz)),
    sign(eo::max(nz, pz, nz)),
    sign(eo::min(double{1.0}, nz)),
    sign(eo::max(double{-1.0}, nz)));

  float fa = float{1.25f}, fb = float(math::NaN());
  float fz = float{0}, fnz = float(math::Copysign(0, -1));
  fmt::Println(eo::min(fa, float{2}), eo::max(fa, float{2}), eo::min(fa, fb), eo::max(fb, fa));
  fmt::Println(sign(double(eo::min(fz, fnz))), sign(double(eo::max(fnz, fz))));

  Celsius c1 = Celsius{-40}, c2 = Celsius{100};
  auto c = eo::max(c1, c2, Celsius(nan));
  fmt::Printf("%T %v %v\n"s, c, c, eo::min(c1, c2));
  c = eo::min(Celsius(nz), Celsius(pz));
  fmt::Println(sign(double(c)));

  fmt::Printf("%q %q\n"s, eo::min("apple"s, "apricot"s, "app"s), eo::max("apple"s, "apricot"s, "app"s));
  fmt::Printf("%q %q\n"s, eo::min(""s, "a"s), eo::max(""s, "a"s));
  fmt::Printf("%q %q\n"s, eo::min("\xff"s, "\x7f"s, "z"s), eo::max("\x80"s, "\x7f\xff"s));
  Name n1 = Name{"bob"s}, n2 = Name{"alice"s};
  auto nm = eo::min(n1, n2);
  fmt::Printf("%T %v %v\n"s, nm, nm, eo::max(n1, n2, Name{"carol"s}));

  auto _eo_call_0 = note("a"s, 3);
  auto _eo_call_1 = note("b"s, 1);
  auto _eo_call_2 = note("c"s, 2);
  auto r = eo::min(_eo_call_0, _eo_call_1, _eo_call_2);
  auto _eo_call_3 = note("d"s, 1);
  auto _eo_call_4 = note("e"s, 5);
  auto s = eo::max(_eo_call_3, int64_t{0}, _eo_call_4);
  fmt::Println(r, s, trace);
  co_return;
}
