//@L confchange_test.go:1
#include "go.etcd.io/raft/v3/raftpb/package_test.h"

namespace go_etcd_io_raft_v3_raftpb {

auto TestLeaveJoint(ptr<testing::T> t) -> func<> {
  // Verify that ConfChangeV2 has exactly the expected fields.
  // This ensures that if new fields are added to ConfChangeV2, this test will fail.
  auto ccv2Type = reflect::TypeOf(ptr<ConfChangeV2>{}).Elem();
  // 3 user-visible fields (Transition, Changes, Context) + 3 internal protobuf
  // fields (state, unknownFields, sizeCache) added by protoc-gen-go v2.
  auto expectedFieldCount = int64_t{6};
  if (ccv2Type.NumField() != expectedFieldCount) {
    auto _eo_call_0 = ccv2Type.NumField();
    testing::T::Fatalf(t,
      "ConfChangeV2 has %d fields, expected %d. If new fields were added, please update this test."s,
      slice<any>::of({_eo_call_0, expectedFieldCount}));
  }

  struct _eo_struct_0 {
    std::string name{};
    ptr<ConfChangeV2> cc{};
    bool expected{};

    auto operator==(const _eo_struct_0&) const -> bool = default;
  };
  auto _eo_call_1 = ConfChangeTransition::Enum(ConfChangeTransition_ConfChangeTransitionAuto);
  auto _eo_call_2 = ConfChangeTransition::Enum(ConfChangeTransition_ConfChangeTransitionAuto);
  auto _eo_call_3 = ConfChangeTransition::Enum(ConfChangeTransition_ConfChangeTransitionAuto);
  auto _eo_call_4 = ConfChangeTransition::Enum(ConfChangeTransition_ConfChangeTransitionAuto);
  auto _eo_call_5 = ConfChangeType::Enum(ConfChangeAddNode);
  auto _eo_call_6 = ConfChangeTransition::Enum(ConfChangeTransition_ConfChangeTransitionJointImplicit);
  auto _eo_call_7 = ConfChangeTransition::Enum(ConfChangeTransition_ConfChangeTransitionJointExplicit);
  auto _eo_call_8 = ConfChangeTransition::Enum(ConfChangeTransition_ConfChangeTransitionAuto);
  auto _eo_call_9 = ConfChangeType::Enum(ConfChangeAddNode);
  auto _eo_call_10 = ConfChangeType::Enum(ConfChangeRemoveNode);
  auto tests = slice<_eo_struct_0>::of({
    _eo_struct_0{
      .name = "empty conf change (all zero values)"s,
      .cc = New<ConfChangeV2>(ConfChangeV2{
        .Transition = nullptr,
        .Changes = nullptr,
        .Context = nullptr,
      }),
      .expected = true,
    },
    _eo_struct_0{
      .name = "empty conf change with auto transition explicitly set"s,
      .cc = New<ConfChangeV2>(ConfChangeV2{
        .Transition = _eo_call_1,
        .Changes = nullptr,
        .Context = nullptr,
      }),
      .expected = true,
    },
    _eo_struct_0{
      .name = "empty changes with context (context should be ignored)"s,
      .cc = New<ConfChangeV2>(ConfChangeV2{
        .Transition = _eo_call_2,
        .Changes = nullptr,
        .Context = eo::bytes_from_string("some context"s),
      }),
      .expected = true,
    },

    _eo_struct_0{
      .name = "empty changes slice with auto transition"s,
      .cc = New<ConfChangeV2>(ConfChangeV2{
        .Transition = _eo_call_3,
        .Changes = slice<ptr<ConfChangeSingle>>::of({}),
        .Context = nullptr,
      }),
      .expected = true,
    },
    _eo_struct_0{
      .name = "non-empty changes"s,
      .cc = New<ConfChangeV2>(ConfChangeV2{
        .Transition = _eo_call_4,
        .Changes = slice<ptr<ConfChangeSingle>>::of({
          New<ConfChangeSingle>(ConfChangeSingle{
            .Type = _eo_call_5,
            .NodeId = New<uint64_t>(),
          }),
        }),
        .Context = nullptr,
      }),
      .expected = false,
    },
    _eo_struct_0{
      .name = "joint implicit transition with empty changes"s,
      .cc = New<ConfChangeV2>(ConfChangeV2{
        .Transition = _eo_call_6,
        .Changes = nullptr,
        .Context = nullptr,
      }),
      .expected = false,
    },
    _eo_struct_0{
      .name = "joint explicit transition with empty changes"s,
      .cc = New<ConfChangeV2>(ConfChangeV2{
        .Transition = _eo_call_7,
        .Changes = nullptr,
        .Context = nullptr,
      }),
      .expected = false,
    },
    _eo_struct_0{
      .name = "auto transition with multiple changes"s,
      .cc = New<ConfChangeV2>(ConfChangeV2{
        .Transition = _eo_call_8,
        .Changes = slice<ptr<ConfChangeSingle>>::of({
          New<ConfChangeSingle>(ConfChangeSingle{.Type = _eo_call_9, .NodeId = New<uint64_t>()}),
          New<ConfChangeSingle>(ConfChangeSingle{.Type = _eo_call_10, .NodeId = New<uint64_t>()}),
        }),
        .Context = nullptr,
      }),
      .expected = false,
    },
  });

  for (auto [_eo_range_key, tt] : eo::range(tests)) {
    co_await testing::T::Run(t, tt.name, [=](ptr<testing::T> t) mutable -> func<> {
      auto got = ConfChangeV2::LeaveJoint(tt.cc);
      if (got != tt.expected) {
        testing::T::Errorf(t, "LeaveJoint() = %v, want %v"s, slice<any>::of({got, tt.expected}));
      }
      co_return;
    });
  }
}

} // namespace go_etcd_io_raft_v3_raftpb
