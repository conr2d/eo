#pragma once

#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/os.h>
#include <eo/regexp.h>
#include <eo/testing.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

#include "github.com/stretchr/testify/assert/package.h"
#include "github.com/stretchr/testify/require/package.h"

using namespace eo;

namespace github_com_conr2d_raft_tests_testify {

namespace _eo_package = ::github_com_conr2d_raft_tests_testify;
namespace assert = ::github_com_stretchr_testify_assert;
namespace require = ::github_com_stretchr_testify_require;

struct entry;

struct entry {
  static constexpr std::string_view _eo_name = "main.entry";

  uint64_t Term{};
  uint64_t Index{};
  slice<uint8_t> Data{};

  auto operator==(const entry&) const -> bool = delete;
};

extern error errBase;

auto matchString(std::string pat, std::string str) -> std::tuple<bool, error>;
auto TestPassing(ptr<testing::T> t) -> func<>;
auto TestFailing(ptr<testing::T> t) -> func<>;
func<> eo_main();

} // namespace github_com_conr2d_raft_tests_testify
