// The benchmarks of the testing package: the iterations of -test.benchtime=Nx, B.Loop, ReportMetric
// in every precision of the results, metrics that replace ns/op, MB/s, B/op, and allocs/op, logs and
// their truncation, subbenchmarks with duplicate, rewritten, skipped, and failing names, a skipped
// benchmark, Cleanup and Context, the timer, a benchmark that fails after its first run, and the
// -test.bench, -test.skip, -test.count, and -test.run flags, which main adds to os.Args.
// normalize.cmake rewrites Go's source positions, the GOMAXPROCS suffix, ns/op, and the CPU's name.
#include <eo/context.h>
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

auto BenchmarkCount(ptr<testing::B> b) -> func<> {
  fmt::Println("BenchmarkCount N"s, b->N);
  auto sum = int64_t{0};
  for (auto i = int64_t{0}; i < b->N; i++) {
    sum += i;
  }
  (void)sum;
  co_return;
}

auto BenchmarkLoop(ptr<testing::B> b) -> func<> {
  auto n = int64_t{0};
  while (testing::B::Loop(b)) {
    n++;
  }
  fmt::Println("BenchmarkLoop iterations"s, n, "N"s, b->N);
  co_return;
}

auto BenchmarkMetrics(ptr<testing::B> b) -> func<> {
  testing::B::ReportAllocs(b);
  testing::B::ReportMetric(b, 0, "ns/op"s);
  testing::B::ReportMetric(b, 1234.5, "big/op"s);
  testing::B::ReportMetric(b, 123.45, "hundreds/op"s);
  testing::B::ReportMetric(b, 12.345, "tens/op"s);
  testing::B::ReportMetric(b, 1.2345, "ones/op"s);
  testing::B::ReportMetric(b, 0.12345, "tenths/op"s);
  testing::B::ReportMetric(b, 0.012345, "hundredths/op"s);
  testing::B::ReportMetric(b, 0.0012345, "thousandths/op"s);
  testing::B::ReportMetric(b, 0.00012345, "tiny/op"s);
  testing::B::ReportMetric(b, -3, "negative/op"s);
  testing::B::ReportMetric(b, 7, "allocs/op"s);
  testing::B::ReportMetric(b, double(64 * b->N), "B/op"s);
  co_return;
}

auto BenchmarkBytes(ptr<testing::B> b) -> func<> {
  testing::B::SetBytes(b, 1024);
  testing::B::ReportMetric(b, 0, "ns/op"s);
  testing::B::ReportMetric(b, 2.5, "MB/s"s);
  co_return;
}

auto BenchmarkLog(ptr<testing::B> b) -> func<> {
  testing::B::Logf(b, "run with N=%d"s, slice<any>::of({b->N}));
  testing::B::ReportMetric(b, 0, "ns/op"s);
  co_return;
}

auto BenchmarkLongLog(ptr<testing::B> b) -> func<> {
  for (auto i = int64_t{0}; i < 12; i++) {
    testing::B::Log(b, slice<any>::of({"line"s, i}));
  }
  testing::B::ReportMetric(b, 0, "ns/op"s);
  co_return;
}

auto BenchmarkSub(ptr<testing::B> b) -> func<> {
  for (auto name : slice<std::string>::of({"a"s, "b"s, "a"s, "c d"s})) {
    auto ok = co_await testing::B::Run(b, name, [=](ptr<testing::B> b) mutable -> func<> {
      fmt::Println("sub"s, testing::B::Name(b), b->N);
      testing::B::ReportMetric(b, 0, "ns/op"s);
      testing::B::ReportMetric(b, double(eo::len(name)), "len/op"s);
      co_return;
    });
    fmt::Println("Run"s, name, ok);
  }
  co_await testing::B::Run(b, "skip"s, [=](ptr<testing::B> b) mutable -> func<> {
    testing::B::Skip(b, slice<any>::of({"skipped sub"s}));
    co_return;
  });
  co_await testing::B::Run(b, "fail"s, [=](ptr<testing::B> b) mutable -> func<> {
    testing::B::Error(b, slice<any>::of({"failed sub"s}));
    co_return;
  });
}

auto BenchmarkSkipped(ptr<testing::B> b) -> func<> {
  testing::B::Skip(b, slice<any>::of({"not now"s}));
  co_return;
}

auto BenchmarkCleanup(ptr<testing::B> b) -> func<> {
  auto ctx = testing::B::Context(b);
  testing::B::Cleanup(b, [=]() mutable -> func<> {
    fmt::Println("cleanup"s, b->N, ctx.Err());
    co_return;
  });
  fmt::Println("context"s, ctx.Err());
  testing::B::ReportMetric(b, 0, "ns/op"s);
  co_return;
}

auto BenchmarkTimer(ptr<testing::B> b) -> func<> {
  testing::B::StopTimer(b);
  testing::B::StartTimer(b);
  testing::B::ResetTimer(b);
  fmt::Println("elapsed"s, testing::B::Elapsed(b) >= time::Duration{0});
  testing::B::ReportMetric(b, 0, "ns/op"s);
  co_return;
}

auto BenchmarkFail(ptr<testing::B> b) -> func<> {
  if (b->N > 1) {
    testing::B::Fatalf(b, "failed at N=%d"s, slice<any>::of({b->N}));
  }
  testing::B::ReportMetric(b, 0, "ns/op"s);
  co_return;
}

auto BenchmarkNotMatched(ptr<testing::B>) -> func<> {
  fmt::Println("not matched"s);
  co_return;
}

auto TestNotRun(ptr<testing::T>) -> func<> {
  fmt::Println("test not run"s);
  co_return;
}

func<> eo_main() {
  os::Args = eo::append(os::Args,
    {"-test.run=^$"s,
      "-test.bench=^Benchmark[A-Z][a-z]+(Log)?$"s,
      "-test.skip=BenchmarkSub/c"s,
      "-test.benchtime=3x"s,
      "-test.count=2"s});
  auto _eo_list_0 = slice<testing::InternalTest>::of({
    testing::InternalTest{"TestNotRun"s, TestNotRun},
  });
  auto _eo_list_1 = slice<testing::InternalBenchmark>::of({
    testing::InternalBenchmark{"BenchmarkCount"s, BenchmarkCount},
    testing::InternalBenchmark{"BenchmarkLoop"s, BenchmarkLoop},
    testing::InternalBenchmark{"BenchmarkMetrics"s, BenchmarkMetrics},
    testing::InternalBenchmark{"BenchmarkBytes"s, BenchmarkBytes},
    testing::InternalBenchmark{"BenchmarkLog"s, BenchmarkLog},
    testing::InternalBenchmark{"BenchmarkLongLog"s, BenchmarkLongLog},
    testing::InternalBenchmark{"BenchmarkSub"s, BenchmarkSub},
    testing::InternalBenchmark{"BenchmarkSkipped"s, BenchmarkSkipped},
    testing::InternalBenchmark{"BenchmarkCleanup"s, BenchmarkCleanup},
    testing::InternalBenchmark{"BenchmarkTimer"s, BenchmarkTimer},
    testing::InternalBenchmark{"BenchmarkFail"s, BenchmarkFail},
    testing::InternalBenchmark{"BenchmarkNotMatched"s, BenchmarkNotMatched},
  });
  co_await testing::Main(matchString, _eo_list_0, _eo_list_1, nullptr);
}
