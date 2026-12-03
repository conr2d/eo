#include <eo/bufio.h>
#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/io.h>
#include <eo/io/fs.h>
#include <eo/os.h>
#include <eo/strings.h>

#include <cstdint>
#include <string>
#include <tuple>

using namespace eo;

func<> eo_main() {
  fmt::Println(os::File::Name(os::Stdin));
  // A read of nothing reads nothing.
  auto [n, err] = os::File::Read(os::Stdin, nullptr);
  fmt::Println(n, err);
  // os.Stdin is not buffered, so the scanner below reads on from the fifth byte.
  auto buf = eo::make_slice<uint8_t>(4);
  std::tie(n, err) = io::ReadFull(os::Stdin, buf);
  fmt::Printf("%d %v %q\n"s, n, err, eo::subslice(buf, 0, n));
  auto sc = bufio::NewScanner(os::Stdin);
  // A small buffer, which grows for the long line.
  bufio::Scanner::Buffer(sc, eo::make_slice<uint8_t>(16), 1 << 20);
  while (bufio::Scanner::Scan(sc)) {
    auto f = strings::Fields(bufio::Scanner::Text(sc));
    fmt::Println(eo::len(f), f);
  }
  fmt::Println(bufio::Scanner::Err(sc));
  // At the end of the input.
  std::tie(n, err) = os::File::Read(os::Stdin, buf);
  fmt::Println(n, err, err == io::EOF_);
  ptr<os::File> none{};
  std::tie(std::ignore, err) = os::File::Read(none, buf);
  fmt::Println(err, errors::Is(err, os::ErrInvalid));
  // The input is a file open only for reading, so even an empty write fails.
  std::tie(n, err) = os::File::Write(os::Stdin, nullptr);
  fmt::Println(n, err);
  std::tie(n, err) = os::File::Write(os::Stdin, eo::bytes_from_string("x"s));
  auto pe = New<ptr<fs::PathError>>();
  auto ok = errors::As(err, pe);
  fmt::Println(n, err, ok, (*pe)->Op, (*pe)->Path);
  // The output is a pipe open only for writing.
  std::tie(n, err) = os::File::Read(os::Stdout, buf);
  ok = errors::As(err, pe);
  fmt::Println(n, err, ok, (*pe)->Op, (*pe)->Path);
  auto r = io::Reader(os::Stdin);
  auto isWriter = eo::type_assert_ok<io::Writer>(r).second;
  fmt::Println(isWriter);
  co_return;
}
