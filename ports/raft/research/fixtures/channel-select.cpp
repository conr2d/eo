#include <eo/select.h>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/use_future.hpp>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <stdexcept>
#include <string_view>

#ifdef COUNT_ALLOCS
namespace {
struct alignas(64) Counts { std::atomic<uint64_t> calls{0}; };
Counts counts[16];
std::atomic<unsigned> next_slot{0};
void record() {
  thread_local auto& c = counts[next_slot.fetch_add(1, std::memory_order_relaxed) % 16];
  c.calls.fetch_add(1, std::memory_order_relaxed);
}
uint64_t allocations() {
  uint64_t total = 0;
  for (auto& c : counts) {
    total += c.calls.load(std::memory_order_relaxed);
  }
  return total;
}
}
extern "C" {
void* __real_malloc(size_t);
void* __real_aligned_alloc(size_t, size_t);
void* __wrap_malloc(size_t size) { record(); return __real_malloc(size); }
void* __wrap_aligned_alloc(size_t alignment, size_t size) {
  record();
  return __real_aligned_alloc(alignment, size);
}
}
#endif

using eo::chan;
using eo::func;
template<bool Select>
auto respond(chan<int> request, chan<int> response, int rounds, bool all_active = false) -> func<> {
  auto idle1 = all_active ? eo::make_chan<int>(0) : chan<int>{};
  auto idle2 = all_active ? eo::make_chan<int>(0) : chan<int>{};
  for (int i = 0; i < rounds; ++i) {
    if constexpr (Select) {
      auto recv = eo::Select{request.recv_case(), idle1.recv_case(), idle2.recv_case()};
      if (co_await recv.index() != 0) {
        throw std::runtime_error("wrong receive");
      }
      auto send = eo::Select{response.send_case(recv.recv<0>()), idle1.recv_case(), idle2.recv_case()};
      if (co_await send.index() != 0) {
        throw std::runtime_error("wrong send");
      }
    } else {
      auto value = co_await *request;
      co_await (response << value);
    }
  }
}
auto exchange(chan<int> request, chan<int> response, int rounds, bool all_active = false) -> func<> {
  for (int i = 0; i < rounds; ++i) {
    co_await (request << i);
    if ((co_await *response) != i) {
      throw std::runtime_error("wrong value");
    }
  }
}
int main(int argc, char** argv) {
  if (argc != 4 && argc != 5) {
    return 1;
  }
  const bool select = std::string_view(argv[1]).starts_with("select");
  const int capacity = std::atoi(argv[2]);
  const int rounds = std::atoi(argv[3]);
  auto request = eo::make_chan<int>(capacity);
  auto response = eo::make_chan<int>(capacity);
  std::optional<boost::asio::thread_pool> peer;
  if (argc == 5 && std::string_view(argv[4]) == "cross") {
    peer.emplace(1);
  }
  auto& responseExecutor = peer ? *peer : eo::runtime::execution_context;
  const auto start = std::chrono::steady_clock::now();
#ifdef COUNT_ALLOCS
  const auto initial = allocations();
#endif
  auto responder = boost::asio::co_spawn(responseExecutor,
    select ? respond<true>(request, response, rounds, std::string_view(argv[1]) == "select-all") : respond<false>(request, response, rounds), boost::asio::use_future);
  auto initiator = boost::asio::co_spawn(eo::runtime::execution_context,
    exchange(request, response, rounds), boost::asio::use_future);
  initiator.get();
  responder.get();
  const auto elapsed = std::chrono::steady_clock::now() - start;
  std::printf("%.2f", std::chrono::duration<double, std::nano>(elapsed).count() / rounds);
#ifdef COUNT_ALLOCS
  std::printf(" %.4f", double(allocations() - initial) / rounds);
#endif
  std::puts("");
#ifdef WAKE_PROBE
  eo::detail::WakeProbe::print();
#endif
}
