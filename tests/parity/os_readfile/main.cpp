#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/io/fs.h>
#include <eo/os.h>

#include <cstdint>
#include <string>

using namespace eo;

void show(std::string name, bool grown) {
  auto [b, err] = os::ReadFile(name);
  auto sum = int64_t{0};
  for (auto [_eo_range_key, c] : eo::range(b)) {
    sum = sum * 31 + int64_t(c);
    sum %= 1000003;
  }
  if (err == nullptr && grown) {
    // A buffer that grew has a capacity rounded to an allocation size class, which Eo leaves out.
    fmt::Println(name, eo::len(b), eo::cap(b) > eo::len(b), sum);
  } else if (err == nullptr) {
    fmt::Println(name, eo::len(b), eo::cap(b), sum);
  } else {
    // The size of a directory, and so the capacity, depends on the file system.
    fmt::Println(name, eo::len(b), b == nullptr, err);
    fmt::Printf("%T %v\n"s, err, errors::Is(err, fs::ErrNotExist));
  }
}

func<> eo_main() {
  show("testdata/empty.txt"s, false);
  show("testdata/small.txt"s, false);
  show("testdata/511.txt"s, false);
  show("testdata/1000.txt"s, false);
  // A file whose size fstat reports as 0.
  show("/proc/sys/kernel/ostype"s, true);
  // Errors of open and of read.
  show("testdata/missing.txt"s, false);
  show("testdata"s, false);
  show(""s, false);
  // A name with a NUL byte fails to open, where C's open would read testdata/small.txt.
  auto [b, err] = os::ReadFile("testdata/small.txt\x00.bak"s);
  fmt::Printf("%d %v %q\n"s, eo::len(b), b == nullptr, err.Error());
  co_return;
}
