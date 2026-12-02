// Go's fmt functions called with a ...any argument passed on, v...: each element is an operand, as an
// interface value, so Print spaces operands by their dynamic types, and a nil v passes none.
package main

import (
	"errors"
	"fmt"
	"os"
	"strings"
)

var (
	errBase  = errors.New("base")
	errOther = errors.New("other")
)

type level string

func logf(format string, v ...any) string {
	return fmt.Sprintf(format, v...)
}

func logs(v ...interface{}) string {
	return fmt.Sprint(v...)
}

func logln(v ...any) string {
	return fmt.Sprintln(v...)
}

func wrap(format string, v ...any) error {
	return fmt.Errorf(format, v...)
}

func main() {
	v := []any{1, "a", nil, 2.5, []int{1, 2}, level("x"), 3, 4}
	fmt.Printf("%q\n", logs(v...))
	fmt.Printf("%q\n", logln(v...))
	fmt.Printf("%q\n", logf("%d %s %v %.1f %v %s|%x", v...))
	fmt.Printf("%q\n", logf("%d %d"))
	fmt.Printf("%q\n", logf("%[2]d %[1]v", "one", 2))
	fmt.Printf("%q %q\n", logs(), logln())
	fmt.Printf("%q\n", logs("a", "b", 1, 2, "c"))
	var none []any
	fmt.Printf("%q %q\n", fmt.Sprint(none...), fmt.Sprintf("x%d", none...))
	fmt.Println(v)

	err := wrap("ctx %d: %w", 7, errBase)
	fmt.Println(err, errors.Is(err, errBase), errors.Unwrap(err) == errBase)
	err = wrap("%w and %w", errBase, errOther)
	fmt.Println(err, errors.Is(err, errBase), errors.Is(err, errOther))
	err = wrap("%w", "not an error")
	fmt.Println(err, errors.Unwrap(err) == nil)
	err = wrap("%[2]w %[1]w %[2]w", errBase, errOther)
	fmt.Println(err, errors.Is(err, errBase), errors.Is(err, errOther))
	err = wrap("%w %w", errBase, "x")
	fmt.Printf("%T %v\n", err, errors.Unwrap(err) == nil)

	var b strings.Builder
	fmt.Fprint(&b, v[:2]...)
	fmt.Fprintln(&b, v[:2]...)
	fmt.Fprintf(&b, "%v/%v\n", v[5:7]...)
	fmt.Fprintln(os.Stdout, v[:2]...)
	fmt.Print(b.String())
	n, _ := fmt.Println(v[3:5]...)
	fmt.Print(v[1:2]...)
	fmt.Printf("|%d|\n", v[6:]...)
	fmt.Println(n)
	out := fmt.Append([]byte("<"), v[:2]...)
	out = fmt.Appendln(out, v[:2]...)
	out = fmt.Appendf(out, "%d>", v[0:1]...)
	fmt.Printf("%q\n", out)
}
