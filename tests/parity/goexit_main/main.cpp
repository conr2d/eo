// The main goroutine calls Goexit, and no other goroutine is left: the program ends with status 2.
#include <eo/fmt.h>

#include <string>

using namespace eo;

func<> eo_main() {
  eo_defer_scope;
  try {
    auto _eo_defer_arg_0_0 = std::string{"deferred"s};
    eo_defer([=] { fmt::Println(_eo_defer_arg_0_0); });
    runtime::Goexit();
    fmt::Println("unreachable"s);
    eo_defer_run;
  } catch (...) {
    eo_defer_panic;
  }
  co_return;
}
