// Copyright (c) 2026 Jeeyong "conr2d" Um
// SPDX-License-Identifier: MIT
//
#pragma once
#include <eo/core.h>
#include <eo/io.h>
#include <eo/sync.h>
#include <eo/sync/atomic.h>

#include <cstdint>
#include <string>
#include <string_view>

// Go's log package, ported from Go 1.26's log/log.go and log/internal. log.cpp holds the code. The
// namespace is eo::log. C's log() function from <cmath> is a function in the global namespace, and a
// name followed by :: is looked up only among namespaces and types, so log::Print finds this
// namespace even where ::log is declared.
namespace eo::log {

// The flags of a Logger: which text it puts before each message.
inline constexpr int64_t Ldate = 1;
inline constexpr int64_t Ltime = 2;
inline constexpr int64_t Lmicroseconds = 4;
inline constexpr int64_t Llongfile = 8;
inline constexpr int64_t Lshortfile = 16;
inline constexpr int64_t LUTC = 32;
inline constexpr int64_t Lmsgprefix = 64;
inline constexpr int64_t LstdFlags = 3;

// Go's log.Logger: writes each message to an io.Writer with one Write, after a header that its prefix
// and flags give. Its mutex serializes the writes. It cannot be copied, as Go's must not be. Like the
// other structs of the packages that Eo maps, it is not an aggregate, and reflect sees no fields in
// it.
struct Logger {
  static constexpr std::string_view _eo_name = "log.Logger";

  Logger() = default;

  sync::Mutex outMu;
  io::Writer out{};

  atomic::Pointer<std::string> prefix;
  atomic::Int32 flag;
  atomic::Bool isDiscard;

  static void SetOutput(ptr<Logger> l, io::Writer w);
  static auto Output(ptr<Logger> l, int64_t calldepth, std::string s) -> error;
  static auto output(
    ptr<Logger> l, uintptr_t pc, int64_t calldepth, fn<slice<uint8_t>(slice<uint8_t>)> appendOutput) -> error;
  static void Print(ptr<Logger> l, slice<any> v);
  static void Printf(ptr<Logger> l, std::string format, slice<any> v);
  static void Println(ptr<Logger> l, slice<any> v);
  [[noreturn]] static void Fatal(ptr<Logger> l, slice<any> v);
  [[noreturn]] static void Fatalf(ptr<Logger> l, std::string format, slice<any> v);
  [[noreturn]] static void Fatalln(ptr<Logger> l, slice<any> v);
  [[noreturn]] static void Panic(ptr<Logger> l, slice<any> v);
  [[noreturn]] static void Panicf(ptr<Logger> l, std::string format, slice<any> v);
  [[noreturn]] static void Panicln(ptr<Logger> l, slice<any> v);
  static auto Flags(ptr<Logger> l) -> int64_t;
  static void SetFlags(ptr<Logger> l, int64_t flag);
  static auto Prefix(ptr<Logger> l) -> std::string;
  static void SetPrefix(ptr<Logger> l, std::string prefix);
  static auto Writer(ptr<Logger> l) -> io::Writer;

  using _eo_methods = eo::methods<eo::method<&Logger::Fatal, "Fatal">,
    eo::method<&Logger::Fatalf, "Fatalf">,
    eo::method<&Logger::Fatalln, "Fatalln">,
    eo::method<&Logger::Flags, "Flags">,
    eo::method<&Logger::Output, "Output">,
    eo::method<&Logger::Panic, "Panic">,
    eo::method<&Logger::Panicf, "Panicf">,
    eo::method<&Logger::Panicln, "Panicln">,
    eo::method<&Logger::Prefix, "Prefix">,
    eo::method<&Logger::Print, "Print">,
    eo::method<&Logger::Printf, "Printf">,
    eo::method<&Logger::Println, "Println">,
    eo::method<&Logger::SetFlags, "SetFlags">,
    eo::method<&Logger::SetOutput, "SetOutput">,
    eo::method<&Logger::SetPrefix, "SetPrefix">,
    eo::method<&Logger::Writer, "Writer">>;
};

auto New(io::Writer out, std::string prefix, int64_t flag) -> ptr<Logger>;
auto Default() -> ptr<Logger>;

void SetOutput(io::Writer w);
auto Flags() -> int64_t;
void SetFlags(int64_t flag);
auto Prefix() -> std::string;
void SetPrefix(std::string prefix);
auto Writer() -> io::Writer;

void Print(slice<any> v);
void Printf(std::string format, slice<any> v);
void Println(slice<any> v);
[[noreturn]] void Fatal(slice<any> v);
[[noreturn]] void Fatalf(std::string format, slice<any> v);
[[noreturn]] void Fatalln(slice<any> v);
[[noreturn]] void Panic(slice<any> v);
[[noreturn]] void Panicf(std::string format, slice<any> v);
[[noreturn]] void Panicln(slice<any> v);
auto Output(int64_t calldepth, std::string s) -> error;

// Go's log/internal package: DefaultOutput writes data through the standard logger, using pc for
// the file and line when it is not 0. log/slog's default handler writes with it.
namespace internal {

  auto DefaultOutput() -> fn<error(uintptr_t, slice<uint8_t>)>;

} // namespace internal

} // namespace eo::log
