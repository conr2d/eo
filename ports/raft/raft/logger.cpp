//@L logger.go:1
#include "go.etcd.io/raft/v3/package.h"

namespace go_etcd_io_raft_v3 {

void Logger::Debug(slice<any> v) const {
  return _eo_call<&Logger::Debug>(v);
}

void Logger::Debugf(std::string format, slice<any> v) const {
  return _eo_call<&Logger::Debugf>(format, v);
}

void Logger::Error(slice<any> v) const {
  return _eo_call<&Logger::Error>(v);
}

void Logger::Errorf(std::string format, slice<any> v) const {
  return _eo_call<&Logger::Errorf>(format, v);
}

void Logger::Info(slice<any> v) const {
  return _eo_call<&Logger::Info>(v);
}

void Logger::Infof(std::string format, slice<any> v) const {
  return _eo_call<&Logger::Infof>(format, v);
}

void Logger::Warning(slice<any> v) const {
  return _eo_call<&Logger::Warning>(v);
}

void Logger::Warningf(std::string format, slice<any> v) const {
  return _eo_call<&Logger::Warningf>(format, v);
}

void Logger::Fatal(slice<any> v) const {
  return _eo_call<&Logger::Fatal>(v);
}

void Logger::Fatalf(std::string format, slice<any> v) const {
  return _eo_call<&Logger::Fatalf>(format, v);
}

void Logger::Panic(slice<any> v) const {
  return _eo_call<&Logger::Panic>(v);
}

void Logger::Panicf(std::string format, slice<any> v) const {
  return _eo_call<&Logger::Panicf>(format, v);
}

void DefaultLogger::Fatalln(DefaultLogger _eo_receiver, slice<any> v) {
  return log::Logger::Fatalln(_eo_receiver.Logger, v);
}

auto DefaultLogger::Flags(DefaultLogger _eo_receiver) -> int64_t {
  return log::Logger::Flags(_eo_receiver.Logger);
}

auto DefaultLogger::Output(DefaultLogger _eo_receiver, int64_t calldepth, std::string s) -> error {
  return log::Logger::Output(_eo_receiver.Logger, calldepth, s);
}

void DefaultLogger::Panicln(DefaultLogger _eo_receiver, slice<any> v) {
  return log::Logger::Panicln(_eo_receiver.Logger, v);
}

auto DefaultLogger::Prefix(DefaultLogger _eo_receiver) -> std::string {
  return log::Logger::Prefix(_eo_receiver.Logger);
}

void DefaultLogger::Print(DefaultLogger _eo_receiver, slice<any> v) {
  return log::Logger::Print(_eo_receiver.Logger, v);
}

void DefaultLogger::Printf(DefaultLogger _eo_receiver, std::string format, slice<any> v) {
  return log::Logger::Printf(_eo_receiver.Logger, format, v);
}

void DefaultLogger::Println(DefaultLogger _eo_receiver, slice<any> v) {
  return log::Logger::Println(_eo_receiver.Logger, v);
}

void DefaultLogger::SetFlags(DefaultLogger _eo_receiver, int64_t flag) {
  return log::Logger::SetFlags(_eo_receiver.Logger, flag);
}

void DefaultLogger::SetOutput(DefaultLogger _eo_receiver, io::Writer w) {
  return log::Logger::SetOutput(_eo_receiver.Logger, w);
}

void DefaultLogger::SetPrefix(DefaultLogger _eo_receiver, std::string prefix) {
  return log::Logger::SetPrefix(_eo_receiver.Logger, prefix);
}

auto DefaultLogger::Writer(DefaultLogger _eo_receiver) -> io::Writer {
  return log::Logger::Writer(_eo_receiver.Logger);
}

//@doc SetLogger
void SetLogger(Logger l) {
  raftLoggerMu.BlockingLock();
  raftLogger = l;
  raftLoggerMu.Unlock();
}

//@doc ResetDefaultLogger
void ResetDefaultLogger() {
  SetLogger(defaultLogger);
}

auto getLogger() -> Logger {
  Logger _eo_result_0{};
  eo_defer_scope;
  raftLoggerMu.BlockingLock();
  try {
    auto _eo_defer_receiver_0 = ref(raftLoggerMu);
    eo_defer([=] { _eo_defer_receiver_0->Unlock(); });
    _eo_result_0 = raftLogger;
    eo_defer_run;
    return _eo_result_0;
  } catch (...) {
    eo_defer_panic;
  }
  return _eo_result_0;
}

//@doc DefaultLogger.EnableTimestamps
void DefaultLogger::EnableTimestamps(ptr<DefaultLogger> l) {
  log::Logger::SetFlags(l->Logger, log::Logger::Flags(l->Logger) | log::Ldate | log::Ltime);
}

//@doc DefaultLogger.EnableDebug
void DefaultLogger::EnableDebug(ptr<DefaultLogger> l) {
  l->debug = true;
}

void DefaultLogger::Debug(ptr<DefaultLogger> l, slice<any> v) {
  if (l->debug) {
    log::Logger::Output(l->Logger, calldepth, header("DEBUG"s, fmt::Sprint(eo::spread(v))));
  }
}

void DefaultLogger::Debugf(ptr<DefaultLogger> l, std::string format, slice<any> v) {
  if (l->debug) {
    log::Logger::Output(l->Logger, calldepth, header("DEBUG"s, fmt::Sprintf(format, eo::spread(v))));
  }
}

void DefaultLogger::Info(ptr<DefaultLogger> l, slice<any> v) {
  log::Logger::Output(l->Logger, calldepth, header("INFO"s, fmt::Sprint(eo::spread(v))));
}

void DefaultLogger::Infof(ptr<DefaultLogger> l, std::string format, slice<any> v) {
  log::Logger::Output(l->Logger, calldepth, header("INFO"s, fmt::Sprintf(format, eo::spread(v))));
}

void DefaultLogger::Error(ptr<DefaultLogger> l, slice<any> v) {
  log::Logger::Output(l->Logger, calldepth, header("ERROR"s, fmt::Sprint(eo::spread(v))));
}

void DefaultLogger::Errorf(ptr<DefaultLogger> l, std::string format, slice<any> v) {
  log::Logger::Output(l->Logger, calldepth, header("ERROR"s, fmt::Sprintf(format, eo::spread(v))));
}

void DefaultLogger::Warning(ptr<DefaultLogger> l, slice<any> v) {
  log::Logger::Output(l->Logger, calldepth, header("WARN"s, fmt::Sprint(eo::spread(v))));
}

void DefaultLogger::Warningf(ptr<DefaultLogger> l, std::string format, slice<any> v) {
  log::Logger::Output(l->Logger, calldepth, header("WARN"s, fmt::Sprintf(format, eo::spread(v))));
}

void DefaultLogger::Fatal(ptr<DefaultLogger> l, slice<any> v) {
  log::Logger::Output(l->Logger, calldepth, header("FATAL"s, fmt::Sprint(eo::spread(v))));
  os::Exit(1);
}

void DefaultLogger::Fatalf(ptr<DefaultLogger> l, std::string format, slice<any> v) {
  log::Logger::Output(l->Logger, calldepth, header("FATAL"s, fmt::Sprintf(format, eo::spread(v))));
  os::Exit(1);
}

void DefaultLogger::Panic(ptr<DefaultLogger> l, slice<any> v) {
  log::Logger::Panic(l->Logger, v);
}

void DefaultLogger::Panicf(ptr<DefaultLogger> l, std::string format, slice<any> v) {
  log::Logger::Panicf(l->Logger, format, v);
}

auto header(std::string lvl, std::string msg) -> std::string {
  return fmt::Sprintf("%s: %s"s, lvl, msg);
}

} // namespace go_etcd_io_raft_v3
