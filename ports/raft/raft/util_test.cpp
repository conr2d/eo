//@L util_test.go:1
#include "go.etcd.io/raft/v3/package_test.h"

namespace go_etcd_io_raft_v3 {

auto TestDescribeEntry(ptr<testing::T> t) -> func<> {
  auto _eo_call_0 = pb::EntryType::Enum(pb::EntryNormal);
  auto entry = New<pb::Entry>(pb::Entry{
    .Term = New<uint64_t>(uint64_t{1}),
    .Index = New<uint64_t>(uint64_t{2}),
    .Type = _eo_call_0,
    .Data = eo::bytes_from_string("hello\x00world"s),
  });
  require::Equal(t, R"(1/2 EntryNormal "hello\x00world")"s, DescribeEntry(entry, nullptr), nullptr);
  require::Equal(t, "1/2 EntryNormal HELLO\x00WORLD"s, DescribeEntry(entry, testFormatter), nullptr);
  co_return;
}

auto TestLimitSize(ptr<testing::T> t) -> func<> {
  auto ents = slice<ptr<pb::Entry>>::of({
    New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{4}), .Index = New<uint64_t>(uint64_t{4})}),
    New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{5}), .Index = New<uint64_t>(uint64_t{5})}),
    New<pb::Entry>(pb::Entry{.Term = New<uint64_t>(uint64_t{6}), .Index = New<uint64_t>(uint64_t{6})}),
  });
  auto prefix = [=](int64_t size) mutable -> slice<ptr<pb::Entry>> {
    return eo::append_slice(slice<ptr<pb::Entry>>::of({}), eo::subslice(ents, 0, size)); // protect the original slice
  };
  struct _eo_struct_0 {
    uint64_t maxSize{};
    slice<ptr<pb::Entry>> want{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_0 = prefix(eo::len(ents));
  auto _eo_call_1 = prefix(1);
  auto _eo_call_2 = proto::Size(eo::at(ents, 0));
  auto _eo_call_3 = proto::Size(eo::at(ents, 1));
  auto _eo_call_4 = prefix(2);
  auto _eo_call_5 = proto::Size(eo::at(ents, 0));
  auto _eo_call_6 = proto::Size(eo::at(ents, 1));
  auto _eo_call_7 = proto::Size(eo::at(ents, 2));
  auto _eo_call_8 = prefix(2);
  auto _eo_call_9 = proto::Size(eo::at(ents, 0));
  auto _eo_call_10 = proto::Size(eo::at(ents, 1));
  auto _eo_call_11 = proto::Size(eo::at(ents, 2));
  auto _eo_call_12 = prefix(2);
  auto _eo_call_13 = proto::Size(eo::at(ents, 0));
  auto _eo_call_14 = proto::Size(eo::at(ents, 1));
  auto _eo_call_15 = proto::Size(eo::at(ents, 2));
  auto _eo_call_16 = prefix(3);
  for (auto [_eo_range_key, tt] : eo::range(slice<_eo_struct_0>::of({
         _eo_struct_0{math::MaxUint64, _eo_call_0}, // all entries are returned
         // Even if maxSize is zero, the first entry should be returned.
         _eo_struct_0{0, _eo_call_1},
         // Limit to 2.
         _eo_struct_0{uint64_t(_eo_call_2 + _eo_call_3), _eo_call_4},
         _eo_struct_0{uint64_t(_eo_call_5 + _eo_call_6 + _eo_call_7 / 2), _eo_call_8},
         _eo_struct_0{uint64_t(_eo_call_9 + _eo_call_10 + _eo_call_11 - 1), _eo_call_12},
         // All.
         _eo_struct_0{uint64_t(_eo_call_13 + _eo_call_14 + _eo_call_15), _eo_call_16},
       }))) {
    co_await testing::T::Run(t, ""s, [=](ptr<testing::T> t) mutable -> func<> {
      auto got = limitSize(ents, entryEncodingSize(tt.maxSize));
      require::Equal(t, tt.want, got, nullptr);
      auto size = entsSize(got);
      require::True(t, eo::len(got) == 1 || size <= entryEncodingSize(tt.maxSize), nullptr);
      co_return;
    });
  }
}

auto TestIsLocalMsg(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    pb::MessageType msgt{};
    bool isLocal{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{pb::MsgHup, true},
    _eo_struct_0{pb::MsgBeat, true},
    _eo_struct_0{pb::MsgUnreachable, true},
    _eo_struct_0{pb::MsgSnapStatus, true},
    _eo_struct_0{pb::MsgCheckQuorum, true},
    _eo_struct_0{pb::MsgTransferLeader, false},
    _eo_struct_0{pb::MsgProp, false},
    _eo_struct_0{pb::MsgApp, false},
    _eo_struct_0{pb::MsgAppResp, false},
    _eo_struct_0{pb::MsgVote, false},
    _eo_struct_0{pb::MsgVoteResp, false},
    _eo_struct_0{pb::MsgSnap, false},
    _eo_struct_0{pb::MsgHeartbeat, false},
    _eo_struct_0{pb::MsgHeartbeatResp, false},
    _eo_struct_0{pb::MsgTimeoutNow, false},
    _eo_struct_0{pb::MsgReadIndex, false},
    _eo_struct_0{pb::MsgReadIndexResp, false},
    _eo_struct_0{pb::MsgPreVote, false},
    _eo_struct_0{pb::MsgPreVoteResp, false},
    _eo_struct_0{pb::MsgStorageAppend, true},
    _eo_struct_0{pb::MsgStorageAppendResp, true},
    _eo_struct_0{pb::MsgStorageApply, true},
    _eo_struct_0{pb::MsgStorageApplyResp, true},
  });

  for (auto [_eo_range_key, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, fmt::Sprint(tt.msgt), [=](ptr<testing::T> t) mutable -> func<> {
      require::Equal(t, tt.isLocal, IsLocalMsg(tt.msgt), nullptr);
      co_return;
    });
  }
}

auto TestIsResponseMsg(ptr<testing::T> t) -> func<> {
  struct _eo_struct_0 {
    pb::MessageType msgt{};
    bool isResponse{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{pb::MsgHup, false},
    _eo_struct_0{pb::MsgBeat, false},
    _eo_struct_0{pb::MsgUnreachable, true},
    _eo_struct_0{pb::MsgSnapStatus, false},
    _eo_struct_0{pb::MsgCheckQuorum, false},
    _eo_struct_0{pb::MsgTransferLeader, false},
    _eo_struct_0{pb::MsgProp, false},
    _eo_struct_0{pb::MsgApp, false},
    _eo_struct_0{pb::MsgAppResp, true},
    _eo_struct_0{pb::MsgVote, false},
    _eo_struct_0{pb::MsgVoteResp, true},
    _eo_struct_0{pb::MsgSnap, false},
    _eo_struct_0{pb::MsgHeartbeat, false},
    _eo_struct_0{pb::MsgHeartbeatResp, true},
    _eo_struct_0{pb::MsgTimeoutNow, false},
    _eo_struct_0{pb::MsgReadIndex, false},
    _eo_struct_0{pb::MsgReadIndexResp, true},
    _eo_struct_0{pb::MsgPreVote, false},
    _eo_struct_0{pb::MsgPreVoteResp, true},
    _eo_struct_0{pb::MsgStorageAppend, false},
    _eo_struct_0{pb::MsgStorageAppendResp, true},
    _eo_struct_0{pb::MsgStorageApply, false},
    _eo_struct_0{pb::MsgStorageApplyResp, true},
  });

  for (auto [i, tt] : eo::range(tests)) {
    auto got = IsResponseMsg(tt.msgt);
    assert::Equal(t, tt.isResponse, got, slice<any>::of({"#%d"s, i}));
  }
  co_return;
}

// TestPayloadSizeOfEmptyEntry ensures that payloadSize of empty entry is always zero.
// This property is important because new leaders append an empty entry to their log,
// and we don't want this to count towards the uncommitted log quota.
auto TestPayloadSizeOfEmptyEntry(ptr<testing::T> t) -> func<> {
  auto e = New<pb::Entry>(pb::Entry{.Data = nullptr});
  require::Equal(t, int64_t{0}, int64_t(payloadSize(e)), nullptr);
  co_return;
}

} // namespace go_etcd_io_raft_v3
