// Interface methods that implementations translate as coroutines: methods that lock a mutex or
// receive from a channel, with pointer and value receivers, called through the interface from
// goroutines; a promoted Lock in an interface beside a plain Unlock, held while a call through the
// interface waits for it; a panic inside a method that holds the mutex; conversions and type
// assertions between interfaces; and a call through a nil interface.
#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/sync.h>
#include <eo/time.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

using namespace eo;

struct Store;
struct Getter;
struct Locker;
struct lockedStore;
struct chanStore;

struct Store : interface<Store> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "main.Store";

  auto Get(std::string k) const -> func<std::tuple<int64_t, error>>;
  auto Put(std::string k, int64_t v) const -> func<>;

  using _eo_methods = eo::methods<eo::method<&Store::Get, "Get">, eo::method<&Store::Put, "Put">>;
};

struct Getter : interface<Getter> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "main.Getter";

  auto Get(std::string k) const -> func<std::tuple<int64_t, error>>;

  using _eo_methods = eo::methods<eo::method<&Getter::Get, "Get">>;
};

struct Locker : interface<Locker> {
  using interface::interface;
  static constexpr std::string_view _eo_name = "main.Locker";

  auto Lock() const -> func<>;
  void Unlock() const;

  using _eo_methods = eo::methods<eo::method<&Locker::Lock, "Lock">, eo::method<&Locker::Unlock, "Unlock">>;
};

// lockedStore guards its map with a mutex, which its users can lock too.
struct lockedStore {
  static constexpr std::string_view _eo_name = "main.lockedStore";

  sync::Mutex Mutex{};
  map<std::string, int64_t> m{};

  static auto Get(ptr<lockedStore> s, std::string k) -> func<std::tuple<int64_t, error>>;
  static auto Put(ptr<lockedStore> s, std::string k, int64_t v) -> func<>;
  static auto Lock(ptr<lockedStore> _eo_receiver) -> func<>;
  static auto TryLock(ptr<lockedStore> _eo_receiver) -> bool;
  static void Unlock(ptr<lockedStore> _eo_receiver);

  static constexpr eo::field _eo_fields[] = {{.embedded = true}, {}};

  using _eo_methods = eo::methods<eo::method<&lockedStore::Get, "Get">,
    eo::method<&lockedStore::Put, "Put">,
    eo::method<&lockedStore::Lock, "Lock">,
    eo::method<&lockedStore::TryLock, "TryLock">,
    eo::method<&lockedStore::Unlock, "Unlock">>;
};

// chanStore guards its map with a token in a channel. Its methods have value receivers.
struct chanStore {
  static constexpr std::string_view _eo_name = "main.chanStore";

  chan<empty_struct> tok{};
  map<std::string, int64_t> m{};

  auto operator==(const chanStore&) const -> bool = default;

  static auto Get(chanStore s, std::string k) -> func<std::tuple<int64_t, error>>;
  static auto Put(chanStore s, std::string k, int64_t v) -> func<>;

  using _eo_methods = eo::methods<eo::method<&chanStore::Get, "Get">, eo::method<&chanStore::Put, "Put">>;
};

auto Store::Get(std::string k) const -> func<std::tuple<int64_t, error>> {
  return _eo_call<&Store::Get>(k);
}

auto Store::Put(std::string k, int64_t v) const -> func<> {
  return _eo_call<&Store::Put>(k, v);
}

auto Getter::Get(std::string k) const -> func<std::tuple<int64_t, error>> {
  return _eo_call<&Getter::Get>(k);
}

auto Locker::Lock() const -> func<> {
  return _eo_call<&Locker::Lock>();
}

void Locker::Unlock() const {
  return _eo_call<&Locker::Unlock>();
}

auto lockedStore::Lock(ptr<lockedStore> _eo_receiver) -> func<> {
  return _eo_receiver->Mutex.Lock();
}

auto lockedStore::TryLock(ptr<lockedStore> _eo_receiver) -> bool {
  return _eo_receiver->Mutex.TryLock();
}

void lockedStore::Unlock(ptr<lockedStore> _eo_receiver) {
  return _eo_receiver->Mutex.Unlock();
}

auto lockedStore::Get(ptr<lockedStore> s, std::string k) -> func<std::tuple<int64_t, error>> {
  int64_t _eo_result_0{};
  error _eo_result_1{};
  eo_defer_scope;
  co_await s->Mutex.Lock();
  try {
    auto _eo_defer_receiver_0 = ptr(s, &s->Mutex);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });
    if (k == "boom"s) {
      panic("boom"s);
    }
    auto [v, ok] = eo::map_get_ok(s->m, k);
    if (!ok) {
      std::tie(_eo_result_0, _eo_result_1) = std::tuple<int64_t, error>{0, errors::New("missing "s + k)};
      eo_defer_run;
      co_return std::tuple<int64_t, error>{_eo_result_0, _eo_result_1};
    }
    std::tie(_eo_result_0, _eo_result_1) = std::tuple<int64_t, error>{v, nullptr};
    eo_defer_run;
    co_return std::tuple<int64_t, error>{_eo_result_0, _eo_result_1};
  } catch (...) {
    eo_defer_panic;
  }
  co_return std::tuple<int64_t, error>{_eo_result_0, _eo_result_1};
}

auto lockedStore::Put(ptr<lockedStore> s, std::string k, int64_t v) -> func<> {
  co_await s->Mutex.Lock();
  eo::map_entry(s->m, k) = v;
  s->Mutex.Unlock();
}

auto newChanStore() -> func<ptr<chanStore>> {
  auto s = New<chanStore>(chanStore{.tok = eo::make_chan<empty_struct>(1), .m = map<std::string, int64_t>::of({})});
  co_await (s->tok << empty_struct{});
  co_return s;
}

auto chanStore::Get(chanStore s, std::string k) -> func<std::tuple<int64_t, error>> {
  co_await *s.tok;
  auto [v, ok] = eo::map_get_ok(s.m, k);
  co_await (s.tok << empty_struct{});
  if (!ok) {
    co_return std::tuple<int64_t, error>{0, errors::New("missing "s + k)};
  }
  co_return std::tuple<int64_t, error>{v, nullptr};
}

auto chanStore::Put(chanStore s, std::string k, int64_t v) -> func<> {
  co_await *s.tok;
  eo::map_entry(s.m, k) = v;
  co_await (s.tok << empty_struct{});
}

auto fill(Store s, std::string prefix, int64_t n, ptr<sync::WaitGroup> wg) -> func<> {
  eo_defer_scope;
  try {
    auto _eo_defer_receiver_0 = wg;
    eo_defer([=] { _eo_defer_receiver_0->Done(); });
    for (auto i = int64_t{0}; i < n; i++) {
      co_await s.Put(fmt::Sprint(prefix, i), i);
    }
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

auto sum(Store s, std::string prefix, int64_t n) -> func<int64_t> {
  auto t = int64_t{0};
  for (auto i = int64_t{0}; i < n; i++) {
    auto [v, err] = co_await s.Get(fmt::Sprint(prefix, i));
    if (err != nullptr) {
      fmt::Println(err);
      continue;
    }
    t += v;
  }
  co_return t;
}

// getRecover calls s.Get and recovers a panic from it.
auto getRecover(Getter s, std::string k) -> func<> {
  eo_defer_scope;
  try {
    eo_defer([&] { fmt::Println("recovered:"s, recover()); });
    std::apply(fmt::Println, co_await s.Get(k));
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

// callNil calls a method through s, which is nil, and recovers the panic.
auto callNil(Store s) -> func<> {
  eo_defer_scope;
  try {
    eo_defer([&] { fmt::Println("recovered:"s, recover()); });
    co_await s.Put("z"s, 1);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}

func<> eo_main() {
  auto locked = New<lockedStore>();
  locked->m = map<std::string, int64_t>::of({});
  auto _eo_call_0 = co_await newChanStore();
  auto stores = slice<Store>::of({locked, _eo_call_0});
  for (auto [_eo_range_key, s] : eo::range(stores)) {
    auto wg = New<sync::WaitGroup>();
    for (auto [_eo_range_key, p] : eo::range(slice<std::string>::of({"a"s, "b"s, "c"s}))) {
      wg->Add(1);
      Store _eo_go_arg_0_0 = s;
      std::string _eo_go_arg_0_1 = p;
      int64_t _eo_go_arg_0_2 = int64_t{100};
      ptr<sync::WaitGroup> _eo_go_arg_0_3 = wg;
      go([=]() mutable { return fill(_eo_go_arg_0_0, _eo_go_arg_0_1, _eo_go_arg_0_2, _eo_go_arg_0_3); });
    }
    co_await wg->Wait();
    auto _eo_call_1 = co_await sum(s, "a"s, 100);
    auto _eo_call_2 = co_await sum(s, "b"s, 100);
    auto _eo_call_3 = co_await sum(s, "c"s, 100);
    auto total = _eo_call_1 + _eo_call_2 + _eo_call_3;
    fmt::Printf("%T %d %d\n"s, s, total, co_await sum(s, "d"s, 1));
  }

  // The caller holds the mutex, so a call through the interface waits for it.
  auto ls = eo::type_assert<ptr<lockedStore>>(eo::at(stores, 0));
  Locker l = ls;
  co_await l.Lock();
  auto started = eo::make_chan<empty_struct>();
  auto done = eo::make_chan<empty_struct>();
  go([=]() mutable -> func<> {
    co_await (started << empty_struct{});
    co_await eo::at(stores, 0).Put("a1"s, 7);
    co_await (done << empty_struct{});
  });
  co_await *started;
  co_await time::Sleep(time::Duration{10000000});
  eo::map_entry(ls->m, "a1"s) = 42;
  l.Unlock();
  co_await *done;
  fmt::Println(eo::map_get(ls->m, "a1"s));

  // A panic inside Get, which holds the mutex: its deferred Unlock runs, so the mutex is free.
  co_await getRecover(eo::at(stores, 0), "boom"s);
  co_await eo::at(stores, 0).Put("a2"s, 8);
  auto _eo_call_4 = ls->Mutex.TryLock();
  fmt::Println(_eo_call_4, eo::map_get(ls->m, "a2"s));
  ls->Mutex.Unlock();

  // A value receiver through a value, conversions and type assertions between interfaces, and a
  // call through a nil interface.
  Store vs = *co_await newChanStore();
  co_await vs.Put("v"s, 3);
  std::apply(fmt::Println, co_await vs.Get("v"s));
  Getter g = eo::at(stores, 1);
  co_await getRecover(g, "b7"s);
  any x = eo::at(stores, 1);
  if (auto [s, ok] = eo::type_assert_ok<Store>(x); ok) {
    auto [v, err] = co_await s.Get("b7"s);
    fmt::Println(v, err);
  }
  if (auto ok = eo::type_assert_ok<Store>(g).second; ok) {
    fmt::Println("a Getter that is a Store"s);
  }
  auto isStore = eo::type_assert_ok<Store>(any(int64_t{42})).second;
  auto isLocker = eo::type_assert_ok<Locker>(x).second;
  fmt::Println(isStore, isLocker);
  Store none{};
  co_await callNil(none);
}
