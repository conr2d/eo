// Structs whose field is an array of an element type that is not comparable, directly or through a
// defined type: they convert to any and print as other structs do, and comparing two interface
// values that hold one panics, as for a struct with a map field.
#include <eo/fmt.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

using namespace eo;

struct set;
struct pair;
struct cfg;
struct grid;
struct wrap;

struct set : eo::defined<set, map<int64_t, eo::empty_struct>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "main.set";
};

struct pair : eo::defined<pair, std::array<set, 2>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "main.pair";
};

struct cfg {
  static constexpr std::string_view _eo_name = "main.cfg";

  std::string name{};
  pair voters{};

  auto operator==(const cfg&) const -> bool = delete;
};

struct grid {
  static constexpr std::string_view _eo_name = "main.grid";

  std::array<slice<int64_t>, 2> rows{};

  auto operator==(const grid&) const -> bool = delete;
};

struct wrap {
  static constexpr std::string_view _eo_name = "main.wrap";

  cfg c{};
  int64_t n{};

  auto operator==(const wrap&) const -> bool = default;
};

void compare(any a, any b) {
  eo_defer_scope;
  try {
    eo_defer([&] {
      if (auto r = recover(); r != nullptr) {
        fmt::Println("recovered:"s, r);
      }
    });
    fmt::Println(a == b);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
}

func<> eo_main() {
  auto c = cfg{.name = "c"s,
    .voters = pair(std::array<set, 2>{set(map<int64_t, eo::empty_struct>::of({{1, eo::empty_struct{}}})),
      set(map<int64_t, eo::empty_struct>::of({}))})};
  auto g = grid{.rows = std::array<slice<int64_t>, 2>{slice<int64_t>::of({1}), nullptr}};
  any x = c;
  fmt::Println(x, g);
  fmt::Printf("%v %+v\n"s, wrap{c, 2}, g);
  compare(x, x);
  compare(g, g);
  compare(wrap{c, 3}, wrap{c, 3});
  compare(wrap{c, 3}, int64_t{1});
  compare(pair{}, pair{});
  co_return;
}
