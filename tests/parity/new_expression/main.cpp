// new(x) of an expression, which Go 1.26 allows: the type of x, the default type of an untyped
// constant, one evaluation, and a copy that does not alias x. The build constraint gives this file
// the language version of Go 1.26, while the module stays at Go 1.22.
#include <eo/fmt.h>

#include <cstdint>
#include <string>
#include <string_view>

using namespace eo;

struct Point;
struct Celsius;

struct Point {
  static constexpr std::string_view _eo_name = "main.Point";

  int64_t X{}, Y{};

  auto operator==(const Point&) const -> bool = default;
};

struct Celsius : eo::defined<Celsius, double> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "main.Celsius";
};

int64_t calls{};

ptr<int64_t> keep{};

auto next() -> int64_t {
  calls++;
  return calls * 10;
}

func<> eo_main() {
  auto a = New<int64_t>(int64_t{1});
  auto b = New<double>(double{1.5});
  auto c = New<int32_t>(int32_t{97});
  auto d = New<std::string>("text"s);
  auto e = New<bool>(true);
  auto f = New<uint8_t>(uint8_t{7});
  auto g = New<Celsius>(Celsius{36.6});
  fmt::Println(*a, *b, *c, *d, *e, *f, *g);
  fmt::Printf("%T %T %T %T %T %T %T\n"s, a, b, c, d, e, f, g);

  // A copy: the new variable does not alias v.
  auto v = int64_t{3};
  auto p = New<int64_t>(v);
  v = 4;
  *p += 10;
  fmt::Println(v, *p);

  // A struct value, and a pointer to a copy of it.
  auto pt = Point{1, 2};
  auto q = New<Point>(pt);
  q->X = 9;
  fmt::Println(pt, *q);

  // One evaluation per new, in order.
  auto r1 = New<int64_t>(next());
  auto r2 = New<int64_t>(next());
  fmt::Println(*r1, *r2, calls);

  // Each new is a distinct variable.
  auto s1 = New<int64_t>(int64_t{5});
  auto s2 = New<int64_t>(int64_t{5});
  fmt::Println(s1 == s2, *s1 == *s2);

  // An expression of a slice type: the new variable shares the elements.
  auto xs = slice<int64_t>::of({1, 2});
  auto px = New<slice<int64_t>>(xs);
  eo::at(*px, 0) = 7;
  fmt::Println(xs, *px);

  // An untyped value that is not constant takes its default type.
  auto i = int64_t{3};
  auto t = New<bool>(i > 0);
  fmt::Printf("%T %v\n"s, t, *t);

  // A boxed operand: w's address escapes, and new(w) copies its value.
  auto w = New<int64_t>(int64_t{1});
  keep = w;
  auto cw = New<int64_t>(*w);
  *keep = 2;
  fmt::Println(*w, *cw);
  co_return;
}

func<> eo_init() {
  co_return;
}
