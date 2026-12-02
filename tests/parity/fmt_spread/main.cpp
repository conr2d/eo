// Go's fmt functions called with a ...any argument passed on, v...: each element is an operand, as an
// interface value, so Print spaces operands by their dynamic types, and a nil v passes none.
#include <eo/errors.h>
#include <eo/fmt.h>
#include <eo/strings.h>

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

using namespace eo;

struct level;

struct level : eo::defined<level, std::string> {
  using defined::defined;
  static constexpr std::string_view _eo_name = "main.level";
};

error errBase{};
error errOther{};

auto logf(std::string format, slice<any> v) -> std::string {
  return fmt::Sprintf(format, eo::spread(v));
}

auto logs(slice<any> v) -> std::string {
  return fmt::Sprint(eo::spread(v));
}

auto logln(slice<any> v) -> std::string {
  return fmt::Sprintln(eo::spread(v));
}

auto wrap(std::string format, slice<any> v) -> error {
  return fmt::Errorf(format, eo::spread(v));
}

func<> eo_main() {
  auto v = slice<any>::of(
    {int64_t{1}, "a"s, nullptr, double{2.5}, slice<int64_t>::of({1, 2}), level{"x"s}, int64_t{3}, int64_t{4}});
  fmt::Printf("%q\n"s, logs(v));
  fmt::Printf("%q\n"s, logln(v));
  fmt::Printf("%q\n"s, logf("%d %s %v %.1f %v %s|%x"s, v));
  fmt::Printf("%q\n"s, logf("%d %d"s, nullptr));
  fmt::Printf("%q\n"s, logf("%[2]d %[1]v"s, slice<any>::of({"one"s, int64_t{2}})));
  auto _eo_call_0 = logs(nullptr);
  auto _eo_call_1 = logln(nullptr);
  fmt::Printf("%q %q\n"s, _eo_call_0, _eo_call_1);
  fmt::Printf("%q\n"s, logs(slice<any>::of({"a"s, "b"s, int64_t{1}, int64_t{2}, "c"s})));
  slice<any> none{};
  auto _eo_call_2 = fmt::Sprint(eo::spread(none));
  auto _eo_call_3 = fmt::Sprintf("x%d"s, eo::spread(none));
  fmt::Printf("%q %q\n"s, _eo_call_2, _eo_call_3);
  fmt::Println(v);

  auto err = wrap("ctx %d: %w"s, slice<any>::of({int64_t{7}, errBase}));
  auto _eo_call_4 = errors::Is(err, errBase);
  auto _eo_call_5 = errors::Unwrap(err);
  fmt::Println(err, _eo_call_4, _eo_call_5 == errBase);
  err = wrap("%w and %w"s, slice<any>::of({errBase, errOther}));
  auto _eo_call_6 = errors::Is(err, errBase);
  auto _eo_call_7 = errors::Is(err, errOther);
  fmt::Println(err, _eo_call_6, _eo_call_7);
  err = wrap("%w"s, slice<any>::of({"not an error"s}));
  fmt::Println(err, errors::Unwrap(err) == nullptr);
  err = wrap("%[2]w %[1]w %[2]w"s, slice<any>::of({errBase, errOther}));
  auto _eo_call_8 = errors::Is(err, errBase);
  auto _eo_call_9 = errors::Is(err, errOther);
  fmt::Println(err, _eo_call_8, _eo_call_9);
  err = wrap("%w %w"s, slice<any>::of({errBase, "x"s}));
  fmt::Printf("%T %v\n"s, err, errors::Unwrap(err) == nullptr);

  auto b = New<strings::Builder>();
  fmt::Fprint(b, eo::spread(eo::subslice(v, 0, 2)));
  fmt::Fprintln(b, eo::spread(eo::subslice(v, 0, 2)));
  fmt::Fprintf(b, "%v/%v\n"s, eo::spread(eo::subslice(v, 5, 7)));
  fmt::Fprintln(stdout, eo::spread(eo::subslice(v, 0, 2)));
  fmt::Print(b->String());
  auto n = std::get<0>(fmt::Println(eo::spread(eo::subslice(v, 3, 5))));
  fmt::Print(eo::spread(eo::subslice(v, 1, 2)));
  fmt::Printf("|%d|\n"s, eo::spread(eo::subslice(v, 6)));
  fmt::Println(n);
  auto out = fmt::Append(eo::bytes_from_string("<"s), eo::spread(eo::subslice(v, 0, 2)));
  out = fmt::Appendln(out, eo::spread(eo::subslice(v, 0, 2)));
  out = fmt::Appendf(out, "%d>"s, eo::spread(eo::subslice(v, 0, 1)));
  fmt::Printf("%q\n"s, out);
  co_return;
}

func<> eo_init() {
  errBase = errors::New("base"s);
  errOther = errors::New("other"s);
  co_return;
}
