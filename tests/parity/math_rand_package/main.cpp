// The math/rand package's top-level functions, which Go seeds at random: the ranges of their
// results, every value of a small Intn, and the panics of Intn and Int63n for a bound that is not
// positive.
#include <eo/fmt.h>
#include <eo/math/rand.h>

#include <cstdint>
#include <string>

using namespace eo;

void attempt(std::string name, fn<void()> f) {
  eo_defer_scope;
  try {
    eo_defer([&] { fmt::Println(name, recover()); });
    f();
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
}

func<> eo_main() {
  auto ok = true;
  auto seen = eo::make_slice<bool>(7);
  for (auto i = int64_t{0}; i < 10000; i++) {
    if (auto f = math::rand::Float64(); f < 0 || f >= 1) {
      ok = false;
    }
    auto n = math::rand::Intn(7);
    if (n < 0 || n >= 7) {
      ok = false;
    } else {
      eo::at(seen, n) = true;
    }
    if (auto m = math::rand::Int63n(int64_t{1099511627776}); m < 0 || m >= int64_t{1099511627776}) {
      ok = false;
    }
    if (math::rand::Int63() < 0 || math::rand::Int() < 0) {
      ok = false;
    }
  }
  fmt::Println("in range:"s, ok);
  fmt::Println("every value of Intn(7):"s, seen);
  attempt("Intn(0):"s, [=]() mutable { math::rand::Intn(0); });
  attempt("Int63n(-1):"s, [=]() mutable { math::rand::Int63n(-1); });
  co_return;
}
