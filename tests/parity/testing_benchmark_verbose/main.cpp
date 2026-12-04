// The output of tests and benchmarks with -test.v, -test.benchmem, -test.count=2, and a -test.bench
// pattern of two elements, which runs the benchmarks without subbenchmarks once and reports nothing
// for them: the labels after the tests, a line with the name of each benchmark and subbenchmark
// before it runs, logs printed as they are written, skipped and failing benchmarks, and the memory
// statistics of a benchmark that allocates.
// normalize.cmake rewrites Go's source positions, the GOMAXPROCS suffix, the memory statistics, the
// durations, and the CPU's name.
#include <eo/fmt.h>
#include <eo/os.h>
#include <eo/regexp.h>
#include <eo/testing.h>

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

auto BenchmarkPlain(ptr<testing::B> b) -> func<> {
  fmt::Println("plain N"s, b->N);
  testing::B::ReportMetric(b, 0, "ns/op"s);
  testing::B::ReportMetric(b, 1.5, "x/op"s);
  co_return;
}

auto BenchmarkLog(ptr<testing::B> b) -> func<> {
  testing::B::Log(b, slice<any>::of({"log at N"s, b->N}));
  testing::B::ReportMetric(b, 0, "ns/op"s);
  co_return;
}

auto BenchmarkNested(ptr<testing::B> b) -> func<> {
  testing::B::Log(b, slice<any>::of({"parent log"s}));
  co_await testing::B::Run(b, "inner"s, [=](ptr<testing::B> b) mutable -> func<> {
    co_await testing::B::Run(b, "leaf"s, [=](ptr<testing::B> b) mutable -> func<> {
      testing::B::Log(b, slice<any>::of({"leaf log"s, b->N}));
      testing::B::ReportMetric(b, 0, "ns/op"s);
      co_return;
    });
  });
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

auto BenchmarkMem(ptr<testing::B> b) -> func<> {
  testing::B::ReportMetric(b, 0, "ns/op"s);
  testing::B::ReportMetric(b, 3, "allocs/op"s);
  testing::B::ReportMetric(b, 48, "B/op"s);
  co_return;
}

auto TestOne(ptr<testing::T> t) -> func<> {
  testing::T::Log(t, slice<any>::of({"test log"s}));
  co_return;
}

func<> eo_main() {
  os::Args = eo::append(os::Args,
    {"-test.v"s, "-test.bench=./[a-z]"s, "-test.benchtime=2x"s, "-test.benchmem"s, "-test.count=2"s});
  auto _eo_list_0 = slice<testing::InternalTest>::of({
    testing::InternalTest{"TestOne"s, TestOne},
  });
  auto _eo_list_1 = slice<testing::InternalBenchmark>::of({
    testing::InternalBenchmark{"BenchmarkPlain"s, BenchmarkPlain},
    testing::InternalBenchmark{"BenchmarkLog"s, BenchmarkLog},
    testing::InternalBenchmark{"BenchmarkNested"s, BenchmarkNested},
    testing::InternalBenchmark{"BenchmarkSkipped"s, BenchmarkSkipped},
    testing::InternalBenchmark{"BenchmarkMem"s, BenchmarkMem},
  });
  co_await testing::Main(matchString, _eo_list_0, _eo_list_1, nullptr);
}
