#include "github.com/conr2d/raft/tests/datadriven/package.h"

namespace github_com_conr2d_raft_tests_datadriven {

auto CmdArg::String(CmdArg arg) -> std::string {
  if (auto _eo_switch = eo::len(arg.Vals); _eo_switch == 0) {
    return arg.Key;

  } else if (_eo_switch == 1) {
    return fmt::Sprintf("%s=%s"s, arg.Key, eo::at(arg.Vals, 0));

  } else {
    auto _eo_call_0 = strings::Join(arg.Vals, ", "s);
    return fmt::Sprintf("%s=(%s)"s, arg.Key, _eo_call_0);
  }
}

// Scan parses the i-th value of arg into dest, which is a *string, an *int, or a *uint64, and
// panics if it cannot.
void CmdArg::Scan(CmdArg arg, int64_t i, any dest) {
  if (auto err = CmdArg::scanErr(arg, i, dest); err != nullptr) {
    panic(err.Error());
  }
}

auto CmdArg::scanErr(CmdArg arg, int64_t i, any dest) -> error {
  if (i < 0 || i >= eo::len(arg.Vals)) {
    return fmt::Errorf("cannot scan index %d of key %s"s, i, arg.Key);
  }
  auto val = eo::at(arg.Vals, i);
  if (auto _eo_type_switch = dest; eo::holds<ptr<std::string>>(_eo_type_switch)) {
    auto dest = eo::type_assert<ptr<std::string>>(_eo_type_switch);
    *dest = val;
  } else if (eo::holds<ptr<int64_t>>(_eo_type_switch)) {
    auto dest = eo::type_assert<ptr<int64_t>>(_eo_type_switch);
    auto [n, err] = strconv::ParseInt(val, 10, 64);
    if (err != nullptr) {
      return err;
    }
    *dest = int64_t(n);
  } else if (eo::holds<ptr<uint64_t>>(_eo_type_switch)) {
    auto dest = eo::type_assert<ptr<uint64_t>>(_eo_type_switch);
    auto [n, err] = strconv::ParseUint(val, 10, 64);
    if (err != nullptr) {
      return err;
    }
    *dest = n;
  } else if (eo::holds<ptr<bool>>(_eo_type_switch)) {
    auto dest = eo::type_assert<ptr<bool>>(_eo_type_switch);
    auto [b, err] = strconv::ParseBool(val);
    if (err != nullptr) {
      return err;
    }
    *dest = b;
  } else {
    auto dest = _eo_type_switch;
    return fmt::Errorf("unsupported type %T for destination #%d (might be easy to add it)"s, dest, i + 1);
  }
  return nullptr;
}

// ScanArgs scans the values of the argument key into dests, as datadriven's TestData.ScanArgs does,
// and panics where it calls t.Fatalf: when the argument is missing, when the number of values is not
// the number of destinations, or when a value cannot be scanned.
void TestData::ScanArgs(ptr<TestData> td, std::string key, slice<any> dests) {
  CmdArg arg;
  for (auto i : eo::range(eo::len(td->CmdArgs))) {
    if (eo::at(td->CmdArgs, i).Key == key) {
      arg = eo::at(td->CmdArgs, i);
      break;
    }
  }
  if (arg.Key == ""s) {
    panic(fmt::Sprintf("%s: missing argument: %s"s, td->Pos, key));
  }
  if (eo::len(dests) != eo::len(arg.Vals)) {
    panic(
      fmt::Sprintf("%s: %s: got %d destinations, but %d values"s, td->Pos, arg.Key, eo::len(dests), eo::len(arg.Vals)));
  }

  for (auto i : eo::range(eo::len(dests))) {
    if (auto err = CmdArg::scanErr(arg, i, eo::at(dests, i)); err != nullptr) {
      panic(fmt::Sprintf("%s: %s: failed to scan argument %d: %v"s, td->Pos, arg.Key, i, err));
    }
  }
}

// ParseLine parses a directive line into its name and arguments, as datadriven does.
auto ParseLine(std::string line) -> std::tuple<std::string, slice<CmdArg>, error> {
  std::string cmd{};
  slice<CmdArg> cmdArgs{};
  error err{};
  line = strings::TrimSpace(line);
  if (line == ""s) {
    return {""s, nullptr, nullptr};
  }
  auto origLine = line;
  auto fail = [=, &line]() mutable -> std::tuple<std::string, slice<CmdArg>, error> {
    auto column = eo::len(origLine) - eo::len(line) + 1;
    return {""s, nullptr, fmt::Errorf("cannot parse directive at column %d: %s"s, column, origLine)};
  };

  // until removes the prefix of line up to the first of chars, and returns it.
  auto until = [=, &line](std::string chars) mutable -> std::string {
    auto idx = strings::IndexAny(line, chars);
    if (idx == -1) {
      idx = eo::len(line);
    }
    auto res = eo::substr(line, 0, idx);
    line = eo::substr(line, idx);
    return res;
  };

  cmd = until(" "s);
  if (cmd == ""s) {
    return fail();
  }
  line = strings::TrimSpace(line);

  while (line != ""s) {
    CmdArg arg{};
    arg.Key = until(" ="s);
    if (arg.Key == ""s) {
      return fail();
    }
    if (line != ""s && eo::at(line, 0) == '=') {
      // Skip the '='.
      line = eo::substr(line, 1);

      if (line == ""s || eo::at(line, 0) == ' ') {
        // Empty value.
        arg.Vals = slice<std::string>::of({""s});
      } else if (eo::at(line, 0) != '(') {
        // Single value.
        auto val = until(" "s);
        arg.Vals = slice<std::string>::of({val});
      } else {
        // Skip the '('.
        auto pos = int64_t{1};
        auto nestLevel = int64_t{1};
        auto lastValStart = pos;
        while (nestLevel > 0) {
          if (pos == eo::len(line)) {
            return fail();
          }
          auto [r, runeSize] = utf8::DecodeRuneInString(eo::substr(line, pos));
          pos += runeSize;
          if (auto _eo_switch = r; _eo_switch == ',') {
            if (nestLevel == 1) {
              arg.Vals = eo::append(arg.Vals, {eo::substr(line, lastValStart, pos - 1)});
              // Skip any spaces after the comma.
              while (pos < eo::len(line) && eo::at(line, pos) == ' ') {
                pos++;
              }
              lastValStart = pos;
            }
          } else if (_eo_switch == '(') {
            nestLevel++;
          } else if (_eo_switch == ')') {
            nestLevel--;
          }
        }
        arg.Vals = eo::append(arg.Vals, {eo::substr(line, lastValStart, pos - 1)});
        line = strings::TrimSpace(eo::substr(line, pos));
      }
    }
    cmdArgs = eo::append(cmdArgs, {arg});
    line = strings::TrimSpace(line);
  }
  return {cmd, cmdArgs, nullptr};
}

auto newLineScanner(std::string contents) -> ptr<lineScanner> {
  auto lines = strings::Split(contents, "\n"s);
  if (eo::at(lines, eo::len(lines) - 1) == ""s) {
    lines = eo::subslice(lines, 0, eo::len(lines) - 1);
  }
  for (auto [i, l] : eo::range(lines)) {
    eo::at(lines, i) = strings::TrimSuffix(l, "\r"s);
  }
  return New<lineScanner>(lineScanner{.lines = lines});
}

auto lineScanner::Scan(ptr<lineScanner> l) -> bool {
  if (l->line == eo::len(l->lines)) {
    return false;
  }
  l->line++;
  return true;
}

auto lineScanner::Text(ptr<lineScanner> l) -> std::string {
  return eo::at(l->lines, l->line - 1);
}

// Parse returns the directives of a test file, as datadriven's testDataReader reads them. It
// panics on a directive that it cannot parse.
auto Parse(std::string sourceName, std::string contents) -> slice<ptr<TestData>> {
  slice<ptr<TestData>> all;
  auto scanner = newLineScanner(contents);
  while (lineScanner::Scan(scanner)) {
    auto d = New<TestData>();
    auto line = lineScanner::Text(scanner);
    d->Pos = fmt::Sprintf("%s:%d"s, sourceName, scanner->line);

    line = strings::TrimSpace(line);
    if (strings::HasPrefix(line, "#"s)) {
      // Skip comment lines.
      continue;
    }
    // Support wrapping directive lines using \, for example:
    //   build-scalar \
    //   vars(int)
    while (strings::HasSuffix(line, "\\"s) && lineScanner::Scan(scanner)) {
      auto nextLine = lineScanner::Text(scanner);
      auto _eo_call_0 = strings::TrimSuffix(line, "\\"s);
      auto _eo_call_1 = strings::TrimSpace(nextLine);
      line = _eo_call_0 + " "s + _eo_call_1;
    }

    auto [cmd, args, err] = ParseLine(line);
    if (err != nullptr) {
      panic(fmt::Sprintf("%s: %v"s, d->Pos, err));
    }
    if (cmd == ""s) {
      // Nothing to do here.
      continue;
    }
    d->Cmd = cmd;
    d->CmdArgs = args;

    auto buf = New<strings::Builder>();
    auto separator = false;
    while (lineScanner::Scan(scanner)) {
      auto line = lineScanner::Text(scanner);
      if (line == "----"s) {
        separator = true;
        break;
      }
      fmt::Fprintln(buf, line);
    }
    d->Input = strings::TrimSpace(buf->String());
    if (separator) {
      d->Expected = readExpected(scanner);
    }
    all = eo::append(all, {d});
  }
  return all;
}

// readExpected reads the expected output of a directive, after its separator. Output that has blank
// lines is between a second separator and a double one.
auto readExpected(ptr<lineScanner> scanner) -> std::string {
  auto buf = New<strings::Builder>();
  std::string line{};
  bool allowBlankLines{};

  if (lineScanner::Scan(scanner)) {
    line = lineScanner::Text(scanner);
    if (line == "----"s) {
      allowBlankLines = true;
    }
  }

  if (allowBlankLines) {
    // Look for two successive lines of "----" before a blank line.
    while (lineScanner::Scan(scanner)) {
      line = lineScanner::Text(scanner);

      if (line == "----"s) {
        if (lineScanner::Scan(scanner)) {
          auto line2 = lineScanner::Text(scanner);
          if (line2 == "----"s) {
            // Read the following blank line.
            if (lineScanner::Scan(scanner) && lineScanner::Text(scanner) != ""s) {
              panic("non-blank line after end of double ---- separator section"s);
            }
            break;
          }

          fmt::Fprintln(buf, line);
          fmt::Fprintln(buf, line2);
          continue;
        }
      }

      fmt::Fprintln(buf, line);
    }
  } else {
    // Terminate on first blank line.
    for (;;) {
      if (strings::TrimSpace(line) == ""s) {
        break;
      }

      fmt::Fprintln(buf, line);

      if (!lineScanner::Scan(scanner)) {
        break;
      }

      line = lineScanner::Text(scanner);
    }
  }
  return buf->String();
}

// RunFile runs f on each directive of the file at path and prints, for each, its position, its
// directive line, and the output, which ends in a newline, as datadriven adds one. It also prints
// the position of each directive whose output is not the expected one, and returns how many there
// were.
//
// The library is built once for every test program, so its function slots are decided over all of
// them: f is a coroutine slot because the interaction test passes InteractionEnv.Handle's
// coroutine, and RunFile, which calls it, is a coroutine.
auto RunFile(std::string path, std::string sourceName, fn<func<std::string>(ptr<TestData>)> f) -> func<int64_t> {
  auto [contents, err] = os::ReadFile(path);
  if (err != nullptr) {
    panic(err.Error());
  }
  auto mismatches = int64_t{0};
  for (auto [_eo_range_key, d] : eo::range(Parse(sourceName, eo::string_from_bytes(contents)))) {
    auto actual = co_await f(d);
    if (!strings::HasSuffix(actual, "\n"s)) {
      actual += "\n"s;
    }
    fmt::Printf("%s: %s"s, d->Pos, d->Cmd);
    for (auto [_eo_range_key, arg] : eo::range(d->CmdArgs)) {
      fmt::Printf(" %s"s, arg);
    }
    fmt::Printf("\n%s"s, actual);
    if (actual != d->Expected) {
      mismatches++;
      fmt::Printf("MISMATCH at %s, expected:\n%s"s, d->Pos, d->Expected);
    }
  }
  co_return mismatches;
}

} // namespace github_com_conr2d_raft_tests_datadriven
