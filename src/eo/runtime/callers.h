// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#pragma once
#include <eo/core.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

// Go's runtime.Callers, Caller, CallersFrames, Frame, and Frames, from Go 1.26's extern.go and
// symtab.go. A translated program has no Go program counters and no Go source positions, so Callers
// stores no program counter, Caller reports that it found no caller, and the frames of a program
// counter are those Go gives for a program counter that no function contains: none. Go's code that
// handles a missing caller, such as log's "???" and slog's omitted source, then runs as it does in Go.
namespace eo::runtime {

// Go's runtime.Frame. Go's Func field, a *runtime.Func, is not mapped, and its unexported fields are
// left out.
struct Frame {
  static constexpr std::string_view _eo_name = "runtime.Frame";

  uintptr_t PC{};
  std::string Function{};
  std::string File{};
  int64_t Line{};
  uintptr_t Entry{};

  auto operator==(const Frame&) const -> bool = default;
};

// Go's runtime.Frames: the frames of the program counters given to CallersFrames.
struct Frames {
  static constexpr std::string_view _eo_name = "runtime.Frames";

  slice<uintptr_t> callers{};

  auto operator==(const Frames&) const -> bool = delete;

  // Go's Frames.Next. Go skips each program counter that no function contains, and returns the zero
  // Frame and false when none is left. Every program counter is such a one here.
  static auto Next(ptr<Frames> ci) -> std::tuple<Frame, bool> {
    ci->callers = nullptr;
    return {Frame{}, false};
  }

  using _eo_methods = eo::methods<eo::method<&Frames::Next, "Next">>;
};

// Go's runtime.Callers: fills pc with the program counters of the calling goroutine's stack and
// returns how many it stored. It stores none and returns 0.
inline auto Callers(int64_t skip, slice<uintptr_t> pc) -> int64_t {
  static_cast<void>(skip);
  static_cast<void>(pc);
  return 0;
}

// Go's runtime.Caller: the program counter, file, and line of a caller, and whether it found one.
// It returns 0, "", 0, and false, as Go does for a skip past the top of the stack.
inline auto Caller(int64_t skip) -> std::tuple<uintptr_t, std::string, int64_t, bool> {
  static_cast<void>(skip);
  return {0, std::string{}, 0, false};
}

// Go's runtime.CallersFrames.
inline auto CallersFrames(slice<uintptr_t> callers) -> ptr<Frames> {
  auto ci = New<Frames>();
  ci->callers = std::move(callers);
  return ci;
}

} // namespace eo::runtime
