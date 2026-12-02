#pragma once

#include <eo/fmt.h>
#include <eo/os.h>
#include <eo/strconv.h>
#include <eo/strings.h>
#include <eo/unicode/utf8.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

// Package datadriven reads the test files of github.com/cockroachdb/datadriven v1.0.2, whose format
// etcd raft's tests use. It keeps the parts of that package that read a file and parse its
// directives, without the testing.T that ties it to go test, so that a test program and its C++
// translation can run the same files and print what each directive gives.
namespace github_com_conr2d_raft_tests_datadriven {

namespace _eo_package = ::github_com_conr2d_raft_tests_datadriven;

struct TestData;
struct CmdArg;
struct lineScanner;

// CmdArg is an argument of a directive: a key, and zero or more values.
struct CmdArg {
  static constexpr std::string_view _eo_name = "datadriven.CmdArg";

  std::string Key{};
  slice<std::string> Vals{};

  auto operator==(const CmdArg&) const -> bool = default;

  static auto String(CmdArg arg) -> std::string;
  // Scan parses the i-th value of arg into dest, which is a *string, an *int, a *uint64, or a *bool,
  // and panics if it cannot.
  static void Scan(CmdArg arg, int64_t i, any dest);
  static auto scanErr(CmdArg arg, int64_t i, any dest) -> error;

  using _eo_methods = eo::methods<eo::method<&CmdArg::String, "String">,
    eo::method<&CmdArg::Scan, "Scan">,
    eo::method<&CmdArg::scanErr, "scanErr">>;
};

// TestData is a directive of a test file, as in datadriven.
struct TestData {
  static constexpr std::string_view _eo_name = "datadriven.TestData";

  // Pos is the file name and line number of the directive.
  std::string Pos{};
  // Cmd is the name of the directive.
  std::string Cmd{};
  // CmdArgs are the arguments of the directive.
  slice<CmdArg> CmdArgs{};
  // Input is the text between the directive and the separator, trimmed.
  std::string Input{};
  // Expected is the text after the separator.
  std::string Expected{};

  auto operator==(const TestData&) const -> bool = default;

  // ScanArgs scans the values of the argument key into dests, as datadriven's TestData.ScanArgs does,
  // and panics where it calls t.Fatalf: when the argument is missing, when the number of values is not
  // the number of destinations, or when a value cannot be scanned.
  static void ScanArgs(ptr<TestData> td, std::string key, slice<any> dests);

  using _eo_methods = eo::methods<eo::method<&TestData::ScanArgs, "ScanArgs">>;
};

// lineScanner yields the lines of a file, without their line terminators, and counts them.
struct lineScanner {
  static constexpr std::string_view _eo_name = "datadriven.lineScanner";

  slice<std::string> lines{};
  int64_t line{};

  auto operator==(const lineScanner&) const -> bool = default;

  static auto Scan(ptr<lineScanner> l) -> bool;
  static auto Text(ptr<lineScanner> l) -> std::string;

  using _eo_methods = eo::methods<eo::method<&lineScanner::Scan, "Scan">, eo::method<&lineScanner::Text, "Text">>;
};

auto ParseLine(std::string line) -> std::tuple<std::string, slice<CmdArg>, error>;
auto newLineScanner(std::string contents) -> ptr<lineScanner>;
auto Parse(std::string sourceName, std::string contents) -> slice<ptr<TestData>>;
auto readExpected(ptr<lineScanner> scanner) -> std::string;
auto RunFile(std::string path, std::string sourceName, fn<func<std::string>(ptr<TestData>)> f) -> func<int64_t>;

inline func<> eo_init() {
  co_return;
}

} // namespace github_com_conr2d_raft_tests_datadriven
