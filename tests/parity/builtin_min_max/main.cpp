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

constexpr int64_t KB = 1024;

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
  int8_t i8a = -128;
  int8_t i8b = 127;
  uint8_t u8a = 0;
  uint8_t u8b = 255;
  int64_t i64a = math::MinInt64;
  int64_t i64b = math::MaxInt64;
  uint64_t u64a = 1;
  uint64_t u64b = math::MaxUint64;
  int64_t ia = 3;
  int64_t ib = -7;
  int64_t ic = 5;
  fmt::Println(eo::min(i8a, i8b), eo::max(i8a, i8b));
  fmt::Println(eo::min(u8a, u8b), eo::max(u8a, u8b));
  fmt::Println(eo::min(i64a, i64b), eo::max(i64a, i64b));
  fmt::Println(eo::min(u64a, u64b), eo::max(u64a, u64b));
  fmt::Println(eo::min(ia, ib, ic), eo::max(ia, ib, ic), eo::min(ia), eo::max(ic));
  fmt::Println(eo::min(ia, int64_t{4}),
    eo::max(ia, int64_t{4}),
    eo::min(u64a + 1, uint64_t{2u}),
    eo::max(u64b - 1, uint64_t{1u}));
  int16_t i16 = -300;
  uint32_t u32 = 70000;
  int32_t r32 = 120;
  fmt::Println(eo::min(i16, int16_t{-301}),
    eo::max(u32, uint32_t{69999u}),
    eo::min(r32, int32_t{97}),
    eo::min(ia, KB),
    eo::max(ia, KB) + eo::min(ib, ic) * 2);

  Index idx1 = Index{9u};
  Index idx2 = Index{4u};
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
    eo::min(ninf, double{-1e+308}),
    eo::max(inf, double{1e+308}));
  fmt::Println(sign(eo::min(pz, nz)), sign(eo::min(nz, pz)), sign(eo::max(pz, nz)), sign(eo::max(nz, pz)));
  fmt::Println(sign(eo::min(pz, pz)), sign(eo::min(nz, nz)), sign(eo::max(pz, pz)), sign(eo::max(nz, nz)));
  fmt::Println(sign(eo::min(pz, nz, pz)),
    sign(eo::max(nz, pz, nz)),
    sign(eo::min(double{1.0}, nz)),
    sign(eo::max(double{-1.0}, nz)));
  fmt::Println(eo::min(nan, nz), eo::max(nz, nan), eo::min(pz, nan), eo::max(nan, pz));

  float fa = 1.25f;
  float fb = float(math::NaN());
  float fz = float{0.0f};
  float fnz = float(math::Copysign(0, -1));
  fmt::Println(eo::min(fa, float{2.0f}), eo::max(fa, float{2.0f}), eo::min(fa, fb), eo::max(fb, fa));
  fmt::Println(sign(double(eo::min(fz, fnz))), sign(double(eo::max(fnz, fz))));

  Celsius c1 = Celsius{-40.0};
  Celsius c2 = Celsius{100.0};
  auto c = eo::max(c1, c2, Celsius(nan));
  fmt::Printf("%T %v %v\n"s, c, c, eo::min(c1, c2));
  c = eo::min(Celsius(nz), Celsius(pz));
  fmt::Println(sign(double(c)));

  auto apple = "apple"s;
  auto apricot = "apricot"s;
  auto app = "app"s;
  auto empty = ""s;
  auto a = "a"s;
  auto ff = "\x{ff}"s;
  auto del = "\x{7f}"s;
  auto z = "z"s;
  auto b80 = "\x{80}"s;
  auto delff = "\x{7f}\x{ff}"s;
  fmt::Printf("%q %q\n"s, eo::min(apple, apricot, app), eo::max(apple, apricot, app));
  fmt::Printf("%q %q\n"s, eo::min(empty, a), eo::max(empty, a));
  fmt::Printf("%q %q\n"s, eo::min(ff, del, z), eo::max(b80, delff));
  fmt::Printf("%q %q\n"s, "app"s, "a"s);
  Name n1 = Name{"bob"s};
  Name n2 = Name{"alice"s};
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
