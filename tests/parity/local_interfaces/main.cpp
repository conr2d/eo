#include <eo/fmt.h>

#include <cstdint>
#include <string>
#include <string_view>

using namespace eo;

struct Sizer;
struct Box;
struct Label;

struct Sizer : interface<Sizer> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "main.Sizer";

  auto Size() const -> int64_t;

  using _eo_methods = eo::methods<eo::method<&Sizer::Size, "Size">>;
};

struct Box {
  static constexpr std::string_view _eo_name = "main.Box";

  int64_t W{};
  int64_t H{};

  auto operator==(const Box&) const -> bool = default;

  static auto Size(Box b) -> int64_t;
  static void Grow(ptr<Box> b, int64_t k);

  using _eo_methods = eo::methods<eo::method<&Box::Size, "Size">, eo::method<&Box::Grow, "Grow">>;
};

struct Label : eo::defined<Label, std::string> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "main.Label";

  static auto Size(Label l) -> int64_t;

  using _eo_methods = eo::methods<eo::method<&Label::Size, "Size">>;
};

auto Sizer::Size() const -> int64_t {
  return _eo_call<&Sizer::Size>();
}

auto Box::Size(Box b) -> int64_t {
  return b.W * b.H;
}

void Box::Grow(ptr<Box> b, int64_t k) {
  b->W *= k;
  b->H *= k;
}

auto Label::Size(Label l) -> int64_t {
  return eo::len(l);
}

func<> eo_main() {
  struct Grower : interface<Grower> {
    using interface::interface;
    static constexpr auto _eo_name() -> std::string_view {
      return "main.Grower";
    }

    auto Size() const -> int64_t {
      return _eo_call<&Grower::Size>();
    }

    void Grow(int64_t k) const {
      return _eo_call<&Grower::Grow>(k);
    }

    using _eo_methods = eo::methods<eo::method<&Grower::Size, "Size">, eo::method<&Grower::Grow, "Grow">>;
  };
  auto measure = [&](Grower g, int64_t k) -> int64_t {
    g.Grow(k);
    return g.Size();
  };
  auto b = New<Box>(Box{.W = 2, .H = 3});
  auto n = measure(b, 2);
  fmt::Println(n, b->W, b->H);

  Grower g = b;
  Sizer s = g;
  fmt::Println(s.Size(), g != nullptr, s == Sizer(b));
  fmt::Printf("%T %T %v\n"s, g, slice<Grower>{}, g);

  any x = Label{"abc"s};
  if (auto ok = eo::type_assert_ok<Grower>(x).second; !ok) {
    fmt::Println("Label is not a Grower"s);
  }
  x = b;
  if (auto [h, ok] = eo::type_assert_ok<Grower>(x); ok) {
    h.Grow(10);
    fmt::Println(Box::Size(*b));
  }

  [&]() {
    eo_defer_scope;
    try {
      eo_defer([&] { fmt::Println("recovered:"s, recover()); });
      any y = Label{"abc"s};
      static_cast<void>(eo::type_assert<Grower>(y));
      eo_defer_run;
    } catch (...) {
      eo_defer_panic;
    }
  }();
  [&]() {
    eo_defer_scope;
    try {
      eo_defer([&] { fmt::Println("recovered:"s, recover()); });
      Sizer z = Label{"abc"s};
      static_cast<void>(eo::type_assert<Grower>(z));
      eo_defer_run;
    } catch (...) {
      eo_defer_panic;
    }
  }();
  [&]() {
    eo_defer_scope;
    try {
      eo_defer([&] { fmt::Println("recovered:"s, recover()); });
      Grower n{};
      n.Grow(1);
      eo_defer_run;
    } catch (...) {
      eo_defer_panic;
    }
  }();
  co_return;
}
