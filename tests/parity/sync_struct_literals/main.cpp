// Literals &T{...} of structs that hold a sync.Mutex, embedded or as a field, or a sync.RWMutex:
// the literal's locks start unlocked, and goroutines then share the struct through its pointer.
#include <eo/fmt.h>
#include <eo/sync.h>

#include <cstdint>
#include <string>
#include <string_view>

using namespace eo;

struct counter;
struct table;
struct pair;

struct counter {
  static constexpr std::string_view _eo_name = "main.counter";

  sync::Mutex Mutex{};
  int64_t n{};
  std::string name{};

  static auto Lock(ptr<counter> _eo_receiver) -> func<>;
  static auto TryLock(ptr<counter> _eo_receiver) -> bool;
  static void Unlock(ptr<counter> _eo_receiver);

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {}, {}};

  using _eo_methods = eo::methods<eo::method<&counter::Lock, "Lock">,
    eo::method<&counter::TryLock, "TryLock">,
    eo::method<&counter::Unlock, "Unlock">>;
};

struct table {
  static constexpr std::string_view _eo_name = "main.table";

  sync::RWMutex mu{};
  map<std::string, int64_t> rows{};
};

struct pair {
  static constexpr std::string_view _eo_name = "main.pair";

  ptr<counter> a{}, b{};

  auto operator==(const pair&) const -> bool = default;
};

auto counter::Lock(ptr<counter> _eo_receiver) -> func<> {
  return _eo_receiver->Mutex.Lock();
}

auto counter::TryLock(ptr<counter> _eo_receiver) -> bool {
  return _eo_receiver->Mutex.TryLock();
}

void counter::Unlock(ptr<counter> _eo_receiver) {
  return _eo_receiver->Mutex.Unlock();
}

func<> eo_main() {
  auto c = New<counter>(counter{.name = "c"s});
  auto t = New<table>(table{.rows = map<std::string, int64_t>::of({{"a"s, 1}})});
  auto p = New<pair>(pair{.a = New<counter>(counter{.name = "a"s}), .b = New<counter>(counter{.n = 10, .name = "b"s})});

  auto wg = New<sync::WaitGroup>();
  for (auto i = int64_t{0}; i < 4; i++) {
    wg->Add(1);
    go([=]() mutable -> func<> {
      eo_defer_scope;
      try {
        auto _eo_defer_receiver_0 = wg;
        eo_defer([=] { _eo_defer_receiver_0->Done(); });
        for (auto j = int64_t{0}; j < 250; j++) {
          co_await t->mu.RLock();
          auto v = eo::map_get(t->rows, "a"s);
          t->mu.RUnlock();
          co_await c->Mutex.Lock();
          c->n += v;
          c->Mutex.Unlock();
          co_await p->a->Mutex.Lock();
          p->a->n++;
          p->a->Mutex.Unlock();
        }
        eo_defer_run;
      } catch (...) {
        eo_defer_panic;
      }
      co_return;
    });
  }
  co_await wg->Wait();
  co_await t->mu.Lock();
  eo::map_entry(t->rows, "a"s) = 2;
  t->mu.Unlock();
  fmt::Println(c->name, c->n, t->rows, p->a->name, p->a->n, p->b->name, p->b->n);
  auto _eo_call_0 = c->Mutex.TryLock();
  auto _eo_call_1 = c->Mutex.TryLock();
  auto _eo_call_2 = t->mu.TryRLock();
  auto _eo_call_3 = t->mu.TryLock();
  fmt::Println(_eo_call_0, _eo_call_1, _eo_call_2, _eo_call_3);
}
