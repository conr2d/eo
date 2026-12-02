// Anonymous struct types inside functions: the table of a table-driven loop, with grouped fields
// and a nested anonymous struct, a zero value assigned from a literal of the identical type, ==,
// a pointer, a map value, a copy, a type spelled only in a function literal, which is defined in
// the literal's body, a field of a local type declared in a nested block, and printing.
#include <eo/fmt.h>

#include <cstdint>
#include <string>

using namespace eo;

auto add(int64_t a, int64_t b) -> int64_t {
  return a + b;
}

void table() {
  struct _eo_struct_1 {
    int64_t x{}, y{};

    auto operator==(const _eo_struct_1&) const -> bool = default;
  };
  struct _eo_struct_0 {
    std::string name{};
    int64_t in{}, want{};
    _eo_struct_1 pos{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  for (auto [i, tt] : eo::range(slice<_eo_struct_0>::of({
         _eo_struct_0{"zero"s, 0, 0, _eo_struct_1{}},
         _eo_struct_0{.name = "one"s, .in = 1, .want = 2, .pos = _eo_struct_1{1, 2}},
         _eo_struct_0{.name = "bad"s, .in = 2, .want = 5},
       }))) {
    auto got = add(tt.in, tt.in);
    fmt::Println(i, tt.name, got == tt.want, tt.pos.x + tt.pos.y);
    fmt::Println(tt);
    fmt::Printf("%v %+v\n"s, tt.pos, tt.pos);
  }
}

void values() {
  struct _eo_struct_0 {
    int64_t a{};
    std::string b{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  _eo_struct_0 p{};
  fmt::Println(p, p.a, p.b == ""s);
  p = _eo_struct_0{1, "x"s};
  fmt::Println(p, p == _eo_struct_0{1, "x"s});
  auto c = p;
  c.a = 2;
  fmt::Println(p.a, c.a, p == c);

  struct _eo_struct_1 {
    int64_t n{};

    auto operator==(const _eo_struct_1&) const -> bool = default;
  };
  auto q = New<_eo_struct_1>(_eo_struct_1{.n = 3});
  q->n++;
  fmt::Println(q->n, *q);

  struct _eo_struct_2 {
    int64_t c{};

    auto operator==(const _eo_struct_2&) const -> bool = default;
  };
  auto m = map<std::string, _eo_struct_2>::of({{"a"s, _eo_struct_2{1}}, {"b"s, _eo_struct_2{.c = 2}}});
  fmt::Println(eo::map_get(m, "a"s).c, eo::map_get(m, "b"s).c, eo::map_get(m, "z"s).c, eo::len(m));

  auto f = [=]() mutable -> std::string {
    struct _eo_struct_3 {
      std::string k{};

      auto operator==(const _eo_struct_3&) const -> bool = default;
    };
    auto s = _eo_struct_3{"in literal"s};
    return s.k;
  };
  fmt::Println(f());

  struct _eo_struct_4 {
    slice<int64_t> v{};

    auto operator==(const _eo_struct_4&) const -> bool = default;
  };
  auto ss = slice<_eo_struct_4>::of({_eo_struct_4{slice<int64_t>::of({1, 2})}, _eo_struct_4{nullptr}});
  fmt::Println(eo::len(eo::at(ss, 0).v), eo::at(ss, 1).v == nullptr);

  {
    struct pair {
      int64_t l{}, r{};

      auto operator==(const pair&) const -> bool = default;
    };
    struct _eo_struct_5 {
      pair p{};

      auto operator==(const _eo_struct_5&) const -> bool = default;
    };
    auto w = _eo_struct_5{pair{1, 2}};
    fmt::Println(w.p.r, w);
  }
}

func<> eo_main() {
  table();
  values();
  co_return;
}
