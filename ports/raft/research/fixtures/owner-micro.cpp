#include <eo/owner.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string_view>

using namespace eo::detail;

[[gnu::noinline]] auto use(shared_owner<int> value) -> int {
  asm volatile("" ::: "memory");
  return *value.get();
}

int main(int argc, char** argv) {
  if (argc != 2) {
    return 2;
  }
#ifdef EO_RC_CANDIDATE
  local_owner_scope local{std::string_view(argv[1]) == "local"};
#endif
  constexpr auto iters = 20'000'000;
  auto value = make_owner<int>(5);
  int sum = 0;
  const auto start = std::chrono::steady_clock::now();
  for (int i = 0; i != iters; ++i) {
    sum += use(value);
  }
  const auto elapsed = std::chrono::steady_clock::now() - start;
  if (sum != iters * 5) {
    return 1;
  }
  std::printf("%.3f\n", std::chrono::duration<double, std::nano>(elapsed).count() / iters);
}
