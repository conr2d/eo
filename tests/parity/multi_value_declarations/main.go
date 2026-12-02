// Declarations of several values that are not one call: separate declarations when every operand
// on the left is new, and temporaries otherwise, which read the right side before any operand on
// the left is declared or assigned.
package main

import (
	"errors"
	"fmt"
)

var calls []string

var hooks []func()

var keep *int

func f(s string, v int) int {
	calls = append(calls, s)
	return v
}

func add(a, b int) int {
	return a + b
}

func boom() int {
	panic("boom")
}

// partial redeclares x with a right operand that panics, so x keeps its old value.
func partial() (out int) {
	x := 1
	defer func() {
		fmt.Println("recovered:", recover())
		out = x
	}()
	x, z := 10, boom()
	fmt.Println(z)
	return x
}

func main() {
	// Separate declarations.
	x, y := 1, 2
	fmt.Println(x, y)
	var a, b = f("a", 3), f("b", 4)
	fmt.Println(a, b, calls)
	var c, d int64 = 5, 6
	fmt.Println(c, d)
	s, r, fl := "s", 'r', 1.5
	fmt.Println(s, r, fl)
	var e1, e2 error = nil, errors.New("e2")
	fmt.Println(e1, e2)
	m, k := 7, 8
	keep = &m
	fmt.Println(*keep, k)

	// Separate declarations: the new x and y hide the outer ones that the right side reads.
	{
		x, y := y, x
		fmt.Println(x, y)
	}
	fmt.Println(x, y)

	// Temporaries: x is not new, and z reads its old value.
	x, z := 10, x
	fmt.Println(x, z)

	// Temporaries: the blank identifier still evaluates its operand.
	_, w := f("blank", 0), 9
	fmt.Println(w, calls)

	// Temporaries: bx is boxed and reused.
	bx := 1
	hooks = append(hooks, func() { bx++ })
	bx, by := 5, bx
	hooks[0]()
	fmt.Println(bx, by)

	// Temporaries: a var with the blank identifier, and a new boxed variable.
	var _, v = f("var", 0), "v"
	fmt.Println(v, calls)
	nb, bx := 2, 7
	keep = &nb
	fmt.Println(*keep, bx)

	// Temporaries: _ in the middle, and a variable that a function on the right reads.
	msg := "old"
	read := func() string { return msg }
	msg, _, got := "new", f("mid", 0), read()
	fmt.Println(msg, got, calls)

	// Separate declarations: only x is renamed, because the statement reads the outer x.
	{
		x, y := 1, x
		fmt.Println(x, y)
	}

	// All blank: each operand is still evaluated, in order.
	var _, _ = f("p", 0), f("q", 0)
	fmt.Println(calls)

	// Temporaries: an operand that needs temporaries of its own gets them before the binding.
	sum, msg := add(f("s1", 1), f("s2", 2)), msg+"!"
	fmt.Println(sum, msg, calls)

	// Temporaries: a panic on the right leaves the reused variable unchanged.
	fmt.Println(partial())
}
