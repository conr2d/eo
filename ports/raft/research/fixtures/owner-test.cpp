#include <eo/owner.h>
#include <array>
#include <cassert>
#include <thread>
#include <string_view>

using namespace eo::detail;

struct Payload {
  std::atomic<unsigned>& destructions;
  unsigned first = 17;
  unsigned alias = 42;
  ~Payload() { destructions.fetch_add(1, std::memory_order_relaxed); }
};

int main(int argc, char** argv) {
  constexpr auto copies = 10000;
  std::atomic<unsigned> destroyed{0};
  {
    local_owner_scope local{true};
    auto object = make_owner<Payload>(destroyed);
    auto alias = shared_owner<unsigned>{object, &object.get()->alias};
    assert(*alias.get() == 42);
    if (argc > 1 && std::string_view(argv[1]) == "unpublished") {
      std::thread foreign{[owner = std::move(alias)] {}};
      foreign.join();
      return 2;
    }
    alias.publish();
    object = {};
    std::array<std::thread, 4> threads;
    for (auto& thread : threads) {
      thread = std::thread{[alias] {
        for (int i = 0; i != copies; ++i) {
          auto another = alias;
          assert(*another.get() == 42);
        }
      }};
    }
    for (auto& thread : threads) {
      thread.join();
    }
    assert(destroyed.load() == 0);
    // The last retained foreign handle can perform destruction.
    std::thread last{[tail = std::move(alias)] {}};
    last.join();
    assert(destroyed.load() == 1);
  }
  {
    local_owner_scope local{true};
    auto object = make_owner<Payload>(destroyed);
    for (int i = 0; i != copies; ++i) {
      auto copy = object;
      assert(copy.get()->first == 17);
    }
    assert(destroyed.load() == 1);
  }
  assert(destroyed.load() == 2);
}
