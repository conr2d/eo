// Benchmarks that run for -test.benchtime=20ms: b.N grows as Go's prediction grows it until a run
// reaches the benchtime, in a benchmark that loops b.N times and in one that calls B.Loop.
// normalize.cmake rewrites the GOMAXPROCS suffix, the iterations, ns/op, and the CPU's name.
#include <eo/fmt.h>
#include <eo/os.h>
#include <eo/regexp.h>
#include <eo/testing.h>
#include <eo/time.h>

#include <string>
#include <tuple>

using namespace eo;

auto matchString(std::string pat, std::string str) -> std::tuple<bool, error> {
  auto [re, err] = regexp::Compile(pat);
  if (err != nullptr) {
    return {false, err};
  }
  return {regexp::Regexp::MatchString(re, str), nullptr};
}

constexpr auto benchtime = time::Duration{20} * time::Millisecond;

int64_t prevN{};

// checkN reports an N that does not grow as Go's prediction grows it, from the previous N.
void checkN(std::string name, int64_t n) {
  if (n != 1 && (n <= prevN || n > 100 * prevN)) {
    fmt::Println(name, "N"s, n, "after"s, prevN);
  }
  prevN = n;
}

auto BenchmarkTimed(ptr<testing::B> b) -> func<> {
  checkN("BenchmarkTimed"s, b->N);
  for (auto i = int64_t{0}; i < b->N; i++) {
    co_await time::Sleep(time::Millisecond);
  }
  if (testing::B::Elapsed(b) >= benchtime) {
    fmt::Println("BenchmarkTimed reached the benchtime"s);
  }
}

auto BenchmarkTimedLoop(ptr<testing::B> b) -> func<> {
  auto calls = int64_t{0};
  while (testing::B::Loop(b)) {
    calls++;
    co_await time::Sleep(time::Millisecond);
  }
  fmt::Println("BenchmarkTimedLoop"s, calls == b->N, b->N > 1, testing::B::Elapsed(b) >= benchtime);
}

func<> eo_main() {
  os::Args = eo::append(os::Args, {"-test.bench=."s, "-test.benchtime=20ms"s});
  auto _eo_list_0 = slice<testing::InternalBenchmark>::of({
    testing::InternalBenchmark{"BenchmarkTimed"s, BenchmarkTimed},
    testing::InternalBenchmark{"BenchmarkTimedLoop"s, BenchmarkTimedLoop},
  });
  co_await testing::Main(matchString, nullptr, _eo_list_0, nullptr);
}
