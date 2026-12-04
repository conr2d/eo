// Interface types declared inside a function: method calls, an embedded package-level interface,
// conversions to and from other interfaces, type assertions and their panics, and %T.
package main

import "fmt"

type Sizer interface {
	Size() int
}

type Box struct {
	W, H int
}

func (b Box) Size() int {
	return b.W * b.H
}

func (b *Box) Grow(k int) {
	b.W *= k
	b.H *= k
}

type Label string

func (l Label) Size() int {
	return len(l)
}

func main() {
	type Grower interface {
		Sizer
		Grow(k int)
	}
	measure := func(g Grower, k int) int {
		g.Grow(k)
		return g.Size()
	}
	b := &Box{W: 2, H: 3}
	n := measure(b, 2)
	fmt.Println(n, b.W, b.H)

	var g Grower = b
	var s Sizer = g
	fmt.Println(s.Size(), g != nil, s == Sizer(b))
	fmt.Printf("%T %T %v\n", g, []Grower{}, g)

	var x any = Label("abc")
	if _, ok := x.(Grower); !ok {
		fmt.Println("Label is not a Grower")
	}
	x = b
	if h, ok := x.(Grower); ok {
		h.Grow(10)
		fmt.Println(b.Size())
	}

	func() {
		defer func() {
			fmt.Println("recovered:", recover())
		}()
		var y any = Label("abc")
		_ = y.(Grower)
	}()
	func() {
		defer func() {
			fmt.Println("recovered:", recover())
		}()
		var z Sizer = Label("abc")
		_ = z.(Grower)
	}()
	func() {
		defer func() {
			fmt.Println("recovered:", recover())
		}()
		var n Grower
		n.Grow(1)
	}()
}
