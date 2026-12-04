#include <eo/fmt.h>

#include <cstdint>
#include <string>
#include <string_view>

using namespace eo;

struct Point;

struct Point {
  static constexpr std::string_view _eo_name = "main.Point";

  int64_t X{};
  int64_t Y{};

  auto operator==(const Point&) const -> bool = default;
};

auto apply(fn<int64_t(int64_t)> f, int64_t x) -> int64_t {
  return f(x);
}

func<> eo_main() {
  struct Celsius : eo::defined<Celsius, double> {
    using defined::defined;
    static constexpr auto _eo_name() -> std::string_view {
      return "main.Celsius";
    }
  };
  struct Name : eo::defined<Name, std::string> {
    using defined::defined;
    static constexpr auto _eo_name() -> std::string_view {
      return "main.Name";
    }
  };
  struct IDs : eo::defined<IDs, slice<uint64_t>> {
    using defined::defined;
    static constexpr auto _eo_name() -> std::string_view {
      return "main.IDs";
    }
  };
  struct Index : eo::defined<Index, map<std::string, int64_t>> {
    using defined::defined;
    static constexpr auto _eo_name() -> std::string_view {
      return "main.Index";
    }
  };
  struct step : eo::defined<step, fn<int64_t(int64_t)>> {
    using defined::defined;
    static constexpr auto _eo_name() -> std::string_view {
      return "main.step";
    }
  };
  struct Spot : eo::defined<Spot, Point> {
    using defined::defined;
    static constexpr auto _eo_name() -> std::string_view {
      return "main.Spot";
    }
  };

  auto c = Celsius(21.5);
  c += Celsius{1.5};
  fmt::Println(c, c > Celsius{20.0}, double(c) * 2);
  fmt::Printf("%T %v %.1f\n"s, c, c, c);

  auto n = Name("raft"s);
  fmt::Println(n + Name{"-"s} + Name("eo"s), eo::len(n), n < Name{"z"s}, std::string(n));

  auto ids = IDs{slice<uint64_t>::of({3, 1, 2})};
  ids = IDs(eo::append(ids, {4}));
  fmt::Println(ids, eo::len(ids), IDs(eo::subslice(ids, 1, 3)), slice<uint64_t>(ids));
  fmt::Printf("%T %T\n"s, ids, IDs(eo::subslice(ids, 1, 3)));

  auto idx = Index{map<std::string, int64_t>::of({{"a"s, 1}})};
  eo::map_entry(idx, "b"s) = 2;
  fmt::Println(idx, eo::len(idx), eo::map_get(idx, "b"s));

  auto twice = step([=](int64_t x) mutable -> int64_t { return 2 * x; });
  fmt::Println(twice(4), apply(twice, 5), twice != nullptr);
  step none{};
  fmt::Println(none == nullptr);

  auto s = Spot{Point{.X = 1, .Y = 2}};
  auto p = Point(s);
  fmt::Println(s, p, s == Spot(p));
  fmt::Printf("%T %+v %#v\n"s, s, s, s);

  any x = c;
  if (auto [v, ok] = eo::type_assert_ok<Celsius>(x); ok) {
    fmt::Println("Celsius"s, v);
  }
  auto isFloat = eo::type_assert_ok<double>(x).second;
  fmt::Println(isFloat);
  x = ids;
  if (auto _eo_type_switch = x; eo::holds<slice<uint64_t>>(_eo_type_switch)) {
    auto v = eo::type_assert<slice<uint64_t>>(_eo_type_switch);
    fmt::Println("slice"s, v);
  } else if (eo::holds<IDs>(_eo_type_switch)) {
    auto v = eo::type_assert<IDs>(_eo_type_switch);
    fmt::Println("IDs"s, v);
  }
  fmt::Println(any(Name("raft"s)) == any(n), any(n) == any("raft"s));
  co_return;
}
