//go:build go1.26

// new(x) of an expression, which Go 1.26 allows: the type of x, the default type of an untyped
// constant, one evaluation, and a copy that does not alias x. The build constraint gives this file
// the language version of Go 1.26, while the module stays at Go 1.22.
package main

import "fmt"

type Point struct {
	X, Y int
}

type Celsius float64

var calls int

func next() int {
	calls++
	return calls * 10
}

func main() {
	a := new(1)
	b := new(1.5)
	c := new('a')
	d := new("text")
	e := new(true)
	f := new(uint8(7))
	g := new(Celsius(36.6))
	fmt.Println(*a, *b, *c, *d, *e, *f, *g)
	fmt.Printf("%T %T %T %T %T %T %T\n", a, b, c, d, e, f, g)

	// A copy: the new variable does not alias v.
	v := 3
	p := new(v)
	v = 4
	*p += 10
	fmt.Println(v, *p)

	// A struct value, and a pointer to a copy of it.
	pt := Point{1, 2}
	q := new(pt)
	q.X = 9
	fmt.Println(pt, *q)

	// One evaluation per new, in order.
	r1 := new(next())
	r2 := new(next())
	fmt.Println(*r1, *r2, calls)

	// Each new is a distinct variable.
	s1 := new(5)
	s2 := new(5)
	fmt.Println(s1 == s2, *s1 == *s2)

	// An expression of a slice type: the new variable shares the elements.
	xs := []int{1, 2}
	px := new(xs)
	(*px)[0] = 7
	fmt.Println(xs, *px)
}
