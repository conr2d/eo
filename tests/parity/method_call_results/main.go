// Calls h(f()) where h is a method, of a struct or of an interface, or a function value. A nil
// function value, and a nil pointer receiver that the method dereferences, panic after f runs, and a
// call in the receiver runs before f. Go does not order the read of the receiver against f, or a
// call through a nil interface, so the case prints nothing that depends on them.
package main

import "fmt"

type T struct{ n int }

func (t T) val(a int, b string) string     { return fmt.Sprint("val ", t.n, " ", a, b) }
func (t *T) viaPtr(a int, b string) string { return fmt.Sprint("ptr ", a, b) }
func (t *T) sum(a, b int) (int, error)     { return t.n + a + b, nil }

type I interface{ val(int, string) string }

// gate holds its total in a channel, so its method add is translated as a coroutine.
type gate struct{ ch chan int }

func (g *gate) add(a, b int) int {
	n := <-g.ch + a + b
	g.ch <- n
	return n
}

func pair(tag string) (int, string) {
	fmt.Println("pair", tag)
	return 1, tag
}

func quiet() (int, string) { return 1, "q" }

func two() (int, int) { return 2, 3 }

func next(n int) *T {
	fmt.Println("next", n)
	return &T{n: n}
}

// waitTwo is a coroutine: it receives from a channel.
func waitTwo(ch chan int) (int, int) {
	a := <-ch
	return a, a + 1
}

func attempt(name string, f func()) {
	defer func() { fmt.Println(name, "recovered:", recover()) }()
	f()
}

func main() {
	var p *T
	attempt("value receiver via nil pointer", func() { fmt.Println(p.val(quiet())) })
	attempt("pointer receiver nil", func() { fmt.Println(p.viaPtr(pair("b"))) })
	var fv func(int, string) string
	attempt("nil func value", func() { fmt.Println(fv(pair("d"))) })

	q := &T{n: 1}
	fmt.Println(q.val(pair("x")))
	v := T{n: 3}
	fmt.Println(v.val(quiet()))
	fmt.Println(next(5).val(pair("z")))
	attempt("pointer receiver dereferenced", func() { fmt.Println(p.sum(two())) })
	var i I = T{n: 4}
	fmt.Println(i.val(pair("e")))
	fv = q.viaPtr
	fmt.Println(fv(pair("f")))
	fmt.Println(q.sum(two()))

	g := &gate{ch: make(chan int, 1)}
	g.ch <- 0
	fmt.Println(g.add(two()))
	ch := make(chan int, 1)
	ch <- 10
	fmt.Println(g.add(waitTwo(ch)))
}
