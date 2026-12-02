// reflect.DeepEqual over every kind that Eo covers: numbers, NaN, strings, nil and typed nil
// interfaces, nil and empty slices and maps, slices and maps compared by identity, arrays, []byte and
// a defined byte slice, funcs, channels, cyclic pointers, structs with unexported fields, and
// interfaces whose dynamic types differ.
#include <eo/fmt.h>
#include <eo/math.h>
#include <eo/reflect.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

using namespace eo;

struct node;
struct inner;
struct outer;
struct bytes;

struct node {
  static constexpr std::string_view _eo_name = "main.node";

  int64_t val{};
  ptr<node> next{};

  auto operator==(const node&) const -> bool = default;
};

struct inner {
  static constexpr std::string_view _eo_name = "main.inner";

  slice<std::string> Tags{};
  map<std::string, int64_t> m{};

  auto operator==(const inner&) const -> bool = default;
};

struct outer {
  static constexpr std::string_view _eo_name = "main.outer";

  std::string Name{};
  inner in{};
  any Any{};
  std::array<slice<int64_t>, 2> Arr{};
  fn<void()> F{};
  chan<int64_t> Ch{};
  slice<uint8_t> Bytes{};

  auto operator==(const outer&) const -> bool = delete;
};

struct bytes : eo::defined<bytes, slice<uint8_t>> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "main.bytes";
};

void check(std::string name, any x, any y) {
  fmt::Println(name, reflect::DeepEqual(x, y));
}

func<> eo_main() {
  check("ints"s, int64_t{1}, int64_t{1});
  check("ints differ"s, int64_t{1}, int64_t{2});
  check("int and string"s, int64_t{1}, "1"s);
  check("nil and nil"s, nullptr, nullptr);
  check("nil and typed nil"s, nullptr, ptr<node>{});
  check("typed nils"s, ptr<node>{}, ptr<node>{});
  check("nil and empty slice"s, slice<int64_t>{}, slice<int64_t>::of({}));
  check("nil slices"s, slice<int64_t>{}, slice<int64_t>{});
  check("slices"s, slice<int64_t>::of({1, 2}), slice<int64_t>::of({1, 2}));
  check("slices differ"s, slice<int64_t>::of({1, 2}), slice<int64_t>::of({1, 3}));
  check("slices lengths"s, slice<int64_t>::of({1, 2}), slice<int64_t>::of({1}));

  auto nan = slice<double>::of({math::NaN()});
  check("same NaN slice"s, nan, nan);
  auto _eo_call_0 = math::NaN();
  check("NaN slices"s, nan, slice<double>::of({_eo_call_0}));
  auto _eo_call_1 = math::NaN();
  auto _eo_call_2 = math::NaN();
  check("NaN"s, _eo_call_1, _eo_call_2);
  auto _eo_call_3 = eo::subslice(nan, 0, 0);
  auto _eo_call_4 = eo::subslice(nan, 0, 0);
  check("subslices"s, _eo_call_3, _eo_call_4);

  auto m = map<std::string, double>::of({{"a"s, math::NaN()}});
  check("same NaN map"s, m, m);
  auto _eo_call_5 = math::NaN();
  check("NaN maps"s, m, map<std::string, double>::of({{"a"s, _eo_call_5}}));
  check("maps"s,
    map<std::string, slice<int64_t>>::of({{"a"s, slice<int64_t>::of({1})}}),
    map<std::string, slice<int64_t>>::of({{"a"s, slice<int64_t>::of({1})}}));
  check("maps keys differ"s, map<std::string, int64_t>::of({{"a"s, 1}}), map<std::string, int64_t>::of({{"b"s, 1}}));
  check("nil and empty map"s, map<std::string, int64_t>{}, map<std::string, int64_t>::of({}));
  // Values that differ after equal ones, whose copies an implementation might find at the
  // addresses of copies it already compared.
  check("maps of slices"s,
    map<std::string, slice<int64_t>>::of({{"a"s, slice<int64_t>::of({1})},
      {"b"s, slice<int64_t>::of({2})},
      {"c"s, slice<int64_t>::of({3})},
      {"d"s, slice<int64_t>::of({4})}}),
    map<std::string, slice<int64_t>>::of({{"a"s, slice<int64_t>::of({1})},
      {"b"s, slice<int64_t>::of({2})},
      {"c"s, slice<int64_t>::of({3})},
      {"d"s, slice<int64_t>::of({5})}}));
  check("slices of maps"s,
    slice<map<int64_t, any>>::of({map<int64_t, any>::of({{0, "x"s}}), map<int64_t, any>::of({{0, "x"s}})}),
    slice<map<int64_t, any>>::of({map<int64_t, any>::of({{0, "x"s}}), map<int64_t, any>::of({{0, "y"s}})}));
  check("maps of interfaces"s,
    map<std::string, any>::of({{"a"s, slice<int64_t>::of({1})},
      {"b"s, slice<int64_t>::of({2})},
      {"c"s, slice<int64_t>::of({3})},
      {"d"s, slice<int64_t>::of({4})}}),
    map<std::string, any>::of({{"a"s, slice<int64_t>::of({1})},
      {"b"s, slice<int64_t>::of({2})},
      {"c"s, slice<int64_t>::of({3})},
      {"d"s, slice<int64_t>::of({5})}}));

  check("arrays"s, std::array<int64_t, 2>{1, 2}, std::array<int64_t, 2>{1, 2});
  check("arrays differ"s, std::array<int64_t, 2>{1, 2}, std::array<int64_t, 2>{2, 1});

  check("bytes"s, eo::bytes_from_string("abc"s), eo::bytes_from_string("abc"s));
  check("bytes differ"s, eo::bytes_from_string("abc"s), eo::bytes_from_string("abd"s));
  check("defined bytes"s, bytes(eo::bytes_from_string("abc"s)), bytes(eo::bytes_from_string("abc"s)));
  check("defined bytes and bytes"s, bytes(eo::bytes_from_string("abc"s)), eo::bytes_from_string("abc"s));

  // A func or a channel in an interface is not covered by Eo, so these are compared as fields.
  auto g = [=]() mutable {};
  auto ch = eo::make_chan<int64_t>();

  auto a = New<node>(node{.val = 1});
  a->next = a;
  auto b = New<node>(node{.val = 1});
  b->next = b;
  check("cycles"s, a, b);
  auto c = New<node>(node{.val = 1, .next = New<node>(node{.val = 2})});
  c->next->next = c;
  auto d = New<node>(node{.val = 1, .next = New<node>(node{.val = 3})});
  d->next->next = d;
  check("cycles differ"s, c, d);

  auto p = New<node>(node{.val = 1});
  check("pointers"s, p, New<node>(node{.val = 1}));
  check("structs"s, *p, node{.val = 1});

  auto o1 = outer{.Name = "x"s,
    .in = inner{.Tags = slice<std::string>::of({"t"s}), .m = map<std::string, int64_t>::of({{"k"s, 1}})},
    .Any = slice<int64_t>::of({1}),
    .Arr = std::array<slice<int64_t>, 2>{slice<int64_t>::of({1}), nullptr},
    .Bytes = slice<uint8_t>::of({})};
  auto o2 = outer{.Name = "x"s,
    .in = inner{.Tags = slice<std::string>::of({"t"s}), .m = map<std::string, int64_t>::of({{"k"s, 1}})},
    .Any = slice<int64_t>::of({1}),
    .Arr = std::array<slice<int64_t>, 2>{slice<int64_t>::of({1}), nullptr},
    .Bytes = slice<uint8_t>::of({})};
  check("outer"s, o1, o2);
  eo::map_entry(o2.in.m, "k"s) = 2;
  check("outer unexported differs"s, o1, o2);
  eo::map_entry(o2.in.m, "k"s) = 1;
  o2.Any = slice<int32_t>::of({1});
  check("outer any type differs"s, o1, o2);
  o2.Any = slice<int64_t>::of({1});
  eo::at(o2.Arr, 1) = slice<int64_t>::of({});
  check("outer array differs"s, o1, o2);
  eo::at(o2.Arr, 1) = nullptr;
  o2.Bytes = nullptr;
  check("outer bytes nil"s, o1, o2);
  o2.Bytes = slice<uint8_t>::of({});
  o2.F = g;
  check("outer func"s, o1, o2);
  o2.F = nullptr;
  o1.Ch = ch;
  o2.Ch = ch;
  check("outer same chan"s, o1, o2);
  o2.Ch = eo::make_chan<int64_t>();
  check("outer chans"s, o1, o2);
  o1.Ch = nullptr;
  o2.Ch = nullptr;
  check("outer nil chans and funcs"s, o1, o2);

  error e1{};
  error e2{};
  check("nil errors"s, e1, e2);
  e1 = fmt::Errorf("x"s);
  e2 = fmt::Errorf("x"s);
  check("errors"s, e1, e2);
  check("interfaces in slices"s,
    slice<any>::of({int64_t{1}, "a"s, nullptr}),
    slice<any>::of({int64_t{1}, "a"s, nullptr}));
  check("interfaces in slices differ"s,
    slice<any>::of({int64_t{1}, "a"s, nullptr}),
    slice<any>::of({int64_t{1}, "a"s, int64_t{0}}));
  co_return;
}
