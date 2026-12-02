#include <eo/bytes.h>
#include <eo/crypto/rand.h>
#include <eo/fmt.h>
#include <eo/math/big.h>

#include <cstdint>
#include <string>
#include <tuple>

using namespace eo;

void intOf(slice<uint8_t> r, int64_t max) {
  eo_defer_scope;
  try {
    eo_defer([&] {
      if (auto p = recover(); p != nullptr) {
        fmt::Println("recovered:"s, p);
      }
    });
    auto rd = bytes::NewReader(r);
    auto [n, err] = rand::Int(io::Reader(rd), big::NewInt(max));
    auto _eo_call_0 = bytes::Reader::Len(rd);
    fmt::Println(n, err, _eo_call_0);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
}

func<> eo_main() {
  // Int reads the reader it is given, and rejects candidates that are not below max.
  intOf(slice<uint8_t>::of({0xff, 0x05}), 6);
  // The bits above max-1 in the first byte are cleared before the comparison.
  intOf(slice<uint8_t>::of({0x0d}), 6);
  intOf(slice<uint8_t>::of({0xfe, 0x2b}), 300);
  intOf(slice<uint8_t>::of({0x07, 0x06, 0x02}), 6);
  intOf(slice<uint8_t>::of({0x01, 0x2c, 0x01, 0x2b}), 300);
  intOf(slice<uint8_t>::of({0xff, 0xff}), 256);
  intOf(slice<uint8_t>::of({0x80}), 129);
  intOf(slice<uint8_t>::of({0x80, 0x00, 0x00, 0x7f}), 129);
  // A max of 1 reads nothing.
  intOf(slice<uint8_t>::of({0x01}), 1);
  // A short read returns nil and the error.
  intOf(nullptr, 6);
  intOf(slice<uint8_t>::of({0x01}), 300);
  // A max that is not positive panics.
  intOf(nullptr, 0);
  intOf(nullptr, -5);

  // The default reader gives values in range.
  auto max = big::Int::Lsh(New<big::Int>(), big::NewInt(1), 130);
  big::Int::Sub(max, max, big::NewInt(3));
  auto ok = true;
  for (auto i = int64_t{0}; i < 200; i++) {
    auto [n, err] = rand::Int(rand::Reader, max);
    if (err != nullptr || big::Int::Sign(n) < 0 || big::Int::Cmp(n, max) >= 0) {
      ok = false;
    }
  }
  fmt::Println(ok);
  co_return;
}
