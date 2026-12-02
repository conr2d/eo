// Provisional: os.Stdout as an io.Writer, which <eo/os.h> maps as os::Stdout, a ptr<os::File>.
#include <eo/fmt.h>
#include <eo/io.h>
#include <eo/log.h>
#include <eo/log/slog.h>
#include <eo/os.h>

#include <cstdint>
#include <string>

using namespace eo;

auto removeTime(slice<std::string> _eo_arg_0, slog::Attr a) -> slog::Attr {
  if (a.Key == slog::TimeKey) {
    return slog::Attr{};
  }
  return a;
}

func<> eo_main() {
  eo_defer_scope;
  try {
    eo_defer([=] { fmt::Println("deferred: not printed"s); });
    fmt::Println("start"s);
    auto _eo_call_0 =
      slog::NewTextHandler(os::Stdout, New<slog::HandlerOptions>(slog::HandlerOptions{.ReplaceAttr = removeTime}));
    auto l = slog::New(_eo_call_0);
    slog::Logger::Info(l, "to stdout"s, slice<any>::of({"n"s, int64_t{1}}));
    log::SetOutput(os::Stdout);
    log::SetFlags(0);
    log::SetPrefix("fatal: "s);
    log::Print(slice<any>::of({"print"s}));
    auto _eo_call_1 = log::Writer();
    fmt::Println(_eo_call_1 == io::Writer(os::Stdout));
    log::Fatalf("bye %d"s, slice<any>::of({int64_t{1}}));
    fmt::Println("not reached"s);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}
