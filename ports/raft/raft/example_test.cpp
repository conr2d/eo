//@L example_test.go:1
#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

void applyToStore(slice<ptr<pb::Entry>> _eo_arg_0) {}
void sendMessages(slice<ptr<pb::Message>> _eo_arg_0) {}
void saveStateToDisk(ptr<pb::HardState> _eo_arg_0) {}
void saveToDisk(slice<ptr<pb::Entry>> _eo_arg_0) {}

auto ExampleNode() -> func<> {
  eo_defer_scope;
  auto c = New<Config>(Config{});
  auto n = co_await StartNode(c, nullptr);
  try {
    auto _eo_defer_receiver_0 = n;
    eo::nil_check(_eo_defer_receiver_0);
    eo_defer_co([=]() mutable { return _eo_defer_receiver_0.Stop(); });

    // stuff to n happens in other goroutines

    // the last known state
    ptr<pb::HardState> prev;
    for (;;) {
      // Ready blocks until there is new state ready.
      auto rd = co_await *n.Ready();
      if (!isHardStateEqual(prev, rd.HardState)) {
        saveStateToDisk(rd.HardState);
        prev = rd.HardState;
      }

      saveToDisk(rd.Entries);
      slice<ptr<pb::Entry>> _eo_go_arg_0_0 = rd.CommittedEntries;
      go([=]() mutable { return applyToStore(_eo_go_arg_0_0); });
      sendMessages(rd.Messages);
    }
    co_await eo_defer_run_co;
  } catch (...) {
    eo_defer_catch;
  }
  co_await eo_defer_panic_co;
  co_return;
}

} // namespace go_etcd_io_raft_v3
