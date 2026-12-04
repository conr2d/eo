//@L inflights_test.go:1
#include "go.etcd.io/raft/v3/tracker/package_test.h"

namespace go_etcd_io_raft_v3_tracker {

auto TestInflightsAdd(ptr<testing::T> t) -> func<> {
  // no rotating case
  auto in = New<Inflights>(Inflights{
    .size = 10,
    .buffer = eo::make_slice<inflight>(10),
  });

  for (auto i = int64_t{0}; i < 5; i++) {
    Inflights::Add(in, uint64_t(i), uint64_t(100 + i));
  }

  auto wantIn = New<Inflights>(Inflights{
    .start = 0,
    .count = 5,
    .bytes = 510,
    .size = 10,
    .buffer = inflightsBuffer(
      //       ↓------------
      slice<uint64_t>::of({0, 1, 2, 3, 4, 0, 0, 0, 0, 0}),
      slice<uint64_t>::of({100, 101, 102, 103, 104, 0, 0, 0, 0, 0})),
  });
  require::Equal(t, wantIn, in, nullptr);

  for (auto i = int64_t{5}; i < 10; i++) {
    Inflights::Add(in, uint64_t(i), uint64_t(100 + i));
  }

  auto wantIn2 = New<Inflights>(Inflights{
    .start = 0,
    .count = 10,
    .bytes = 1045,
    .size = 10,
    .buffer = inflightsBuffer(
      //       ↓---------------------------
      slice<uint64_t>::of({0, 1, 2, 3, 4, 5, 6, 7, 8, 9}),
      slice<uint64_t>::of({100, 101, 102, 103, 104, 105, 106, 107, 108, 109})),
  });
  require::Equal(t, wantIn2, in, nullptr);

  // rotating case
  auto in2 = New<Inflights>(Inflights{
    .start = 5,
    .size = 10,
    .buffer = eo::make_slice<inflight>(10),
  });

  for (auto i = int64_t{0}; i < 5; i++) {
    Inflights::Add(in2, uint64_t(i), uint64_t(100 + i));
  }

  auto wantIn21 = New<Inflights>(Inflights{
    .start = 5,
    .count = 5,
    .bytes = 510,
    .size = 10,
    .buffer = inflightsBuffer(
      //                      ↓------------
      slice<uint64_t>::of({0, 0, 0, 0, 0, 0, 1, 2, 3, 4}),
      slice<uint64_t>::of({0, 0, 0, 0, 0, 100, 101, 102, 103, 104})),
  });
  require::Equal(t, wantIn21, in2, nullptr);

  for (auto i = int64_t{5}; i < 10; i++) {
    Inflights::Add(in2, uint64_t(i), uint64_t(100 + i));
  }

  auto wantIn22 = New<Inflights>(Inflights{
    .start = 5,
    .count = 10,
    .bytes = 1045,
    .size = 10,
    .buffer = inflightsBuffer(
      //       -------------- ↓------------
      slice<uint64_t>::of({5, 6, 7, 8, 9, 0, 1, 2, 3, 4}),
      slice<uint64_t>::of({105, 106, 107, 108, 109, 100, 101, 102, 103, 104})),
  });
  require::Equal(t, wantIn22, in2, nullptr);
  co_return;
}

auto TestInflightFreeTo(ptr<testing::T> t) -> func<> {
  // no rotating case
  auto in = NewInflights(10, 0);
  for (auto i = int64_t{0}; i < 10; i++) {
    Inflights::Add(in, uint64_t(i), uint64_t(100 + i));
  }

  Inflights::FreeLE(in, 0);

  auto wantIn0 = New<Inflights>(Inflights{
    .start = 1,
    .count = 9,
    .bytes = 945,
    .size = 10,
    .buffer = inflightsBuffer(
      //          ↓------------------------
      slice<uint64_t>::of({0, 1, 2, 3, 4, 5, 6, 7, 8, 9}),
      slice<uint64_t>::of({100, 101, 102, 103, 104, 105, 106, 107, 108, 109})),
  });
  require::Equal(t, wantIn0, in, nullptr);

  Inflights::FreeLE(in, 4);

  auto wantIn = New<Inflights>(Inflights{
    .start = 5,
    .count = 5,
    .bytes = 535,
    .size = 10,
    .buffer = inflightsBuffer(
      //                      ↓------------
      slice<uint64_t>::of({0, 1, 2, 3, 4, 5, 6, 7, 8, 9}),
      slice<uint64_t>::of({100, 101, 102, 103, 104, 105, 106, 107, 108, 109})),
  });
  require::Equal(t, wantIn, in, nullptr);

  Inflights::FreeLE(in, 8);

  auto wantIn2 = New<Inflights>(Inflights{
    .start = 9,
    .count = 1,
    .bytes = 109,
    .size = 10,
    .buffer = inflightsBuffer(
      //                                  ↓
      slice<uint64_t>::of({0, 1, 2, 3, 4, 5, 6, 7, 8, 9}),
      slice<uint64_t>::of({100, 101, 102, 103, 104, 105, 106, 107, 108, 109})),
  });
  require::Equal(t, wantIn2, in, nullptr);

  // rotating case
  for (auto i = int64_t{10}; i < 15; i++) {
    Inflights::Add(in, uint64_t(i), uint64_t(100 + i));
  }

  Inflights::FreeLE(in, 12);

  auto wantIn3 = New<Inflights>(Inflights{
    .start = 3,
    .count = 2,
    .bytes = 227,
    .size = 10,
    .buffer = inflightsBuffer(
      //                   ↓-----
      slice<uint64_t>::of({10, 11, 12, 13, 14, 5, 6, 7, 8, 9}),
      slice<uint64_t>::of({110, 111, 112, 113, 114, 105, 106, 107, 108, 109})),
  });
  require::Equal(t, wantIn3, in, nullptr);

  Inflights::FreeLE(in, 14);

  auto wantIn4 = New<Inflights>(Inflights{
    .start = 0,
    .count = 0,
    .size = 10,
    .buffer = inflightsBuffer(
      //       ↓
      slice<uint64_t>::of({10, 11, 12, 13, 14, 5, 6, 7, 8, 9}),
      slice<uint64_t>::of({110, 111, 112, 113, 114, 105, 106, 107, 108, 109})),
  });
  require::Equal(t, wantIn4, in, nullptr);
  co_return;
}

auto TestInflightsFull(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    std::string name{};
    int64_t size{};
    uint64_t maxBytes{};
    int64_t fullAt{};
    uint64_t freeLE{};
    int64_t againAt{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  for (auto [_eo_range_key, tc] :
    eo::range(slice<_eo_struct_0>::of({
      _eo_struct_0{.name = "always-full"s, .size = 0, .fullAt = 0},
      _eo_struct_0{.name = "single-entry"s, .size = 1, .fullAt = 1, .freeLE = 1, .againAt = 2},
      _eo_struct_0{.name = "single-entry-overflow"s, .size = 1, .maxBytes = 10, .fullAt = 1, .freeLE = 1, .againAt = 2},
      _eo_struct_0{.name = "multi-entry"s, .size = 15, .fullAt = 15, .freeLE = 6, .againAt = 22},
      _eo_struct_0{.name = "slight-overflow"s, .size = 8, .maxBytes = 400, .fullAt = 4, .freeLE = 2, .againAt = 7},
      _eo_struct_0{.name = "exact-max-bytes"s, .size = 8, .maxBytes = 406, .fullAt = 4, .freeLE = 3, .againAt = 8},
      _eo_struct_0{.name = "larger-overflow"s, .size = 15, .maxBytes = 408, .fullAt = 5, .freeLE = 1, .againAt = 6},
    }))) {
    co_await testing::T::Run(t, tc.name, [=](ptr<testing::T> t) mutable -> func<> {
      eo_defer_scope;
      auto in = NewInflights(tc.size, tc.maxBytes);

      auto addUntilFull = [=](int64_t begin, int64_t end) mutable {
        for (auto i = begin; i < end; i++) {
          auto _eo_call_0 = Inflights::Full(in);
          require::False(t, _eo_call_0, slice<any>::of({"full at %d, want %d"s, i, end}));
          Inflights::Add(in, uint64_t(i), uint64_t(100 + i));
        }
        auto _eo_call_1 = Inflights::Full(in);
        require::True(t, _eo_call_1, slice<any>::of({"not full at %d"s, end}));
      };

      addUntilFull(0, tc.fullAt);
      Inflights::FreeLE(in, tc.freeLE);
      addUntilFull(tc.fullAt, tc.againAt);

      try {
        eo_defer([&] { assert::NotNil(t, recover(), slice<any>::of({"Add() did not panic"s})); });
        Inflights::Add(in, 100, 1024);
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
      co_return;
    });
  }
}

auto TestInflightsReset(ptr<testing::T> t) -> func<> {
  auto in = NewInflights(10, 1000);
  // Imitate a semi-realistic flow during which the inflight tracker is
  // periodically reset to empty. Byte usage must not "leak" across resets.
  auto index = uint64_t{0};
  for (auto epoch = int64_t{0}; epoch < 100; epoch++) {
    Inflights::reset(in);
    // Add 5 messages. They should not max out the limit yet.
    for (auto i = int64_t{0}; i < 5; i++) {
      require::False(t, Inflights::Full(in), nullptr);
      index++;
      Inflights::Add(in, index, 16);
    }
    // Ack all but last 2 indices.
    Inflights::FreeLE(in, index - 2);
    require::False(t, Inflights::Full(in), nullptr);
    require::Equal(t, int64_t{2}, Inflights::Count(in), nullptr);
  }
  Inflights::FreeLE(in, index);
  require::Equal(t, int64_t{0}, Inflights::Count(in), nullptr);
  co_return;
}

auto inflightsBuffer(slice<uint64_t> indices, slice<uint64_t> sizes) -> slice<inflight> {
  if (eo::len(indices) != eo::len(sizes)) {
    panic("len(indices) != len(sizes)"s);
  }
  auto buffer = eo::make_slice<inflight>(0, eo::len(indices));
  for (auto [i, idx] : eo::range(indices)) {
    buffer = eo::append(buffer, {inflight{.index = idx, .bytes = eo::at(sizes, i)}});
  }
  return buffer;
}

} // namespace go_etcd_io_raft_v3_tracker
