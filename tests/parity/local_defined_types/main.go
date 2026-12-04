// Defined types declared inside a function: over a basic type, a string, a slice, a map, a function,
// and a package-level struct; their conversions, operators, comparisons, %T and %v, and interfaces.
package main

import "fmt"

type Point struct {
	X, Y int
}

func apply(f func(int) int, x int) int {
	return f(x)
}

func main() {
	type Celsius float64
	type Name string
	type IDs []uint64
	type Index map[string]int
	type step func(int) int
	type Spot Point

	c := Celsius(21.5)
	c += 1.5
	fmt.Println(c, c > 20, float64(c)*2)
	fmt.Printf("%T %v %.1f\n", c, c, c)

	n := Name("raft")
	fmt.Println(n+"-"+Name("eo"), len(n), n < "z", string(n))

	ids := IDs{3, 1, 2}
	ids = append(ids, 4)
	fmt.Println(ids, len(ids), ids[1:3], []uint64(ids))
	fmt.Printf("%T %T\n", ids, ids[1:3])

	idx := Index{"a": 1}
	idx["b"] = 2
	fmt.Println(idx, len(idx), idx["b"])

	twice := step(func(x int) int { return 2 * x })
	fmt.Println(twice(4), apply(twice, 5), twice != nil)
	var none step
	fmt.Println(none == nil)

	s := Spot{X: 1, Y: 2}
	p := Point(s)
	fmt.Println(s, p, s == Spot(p))
	fmt.Printf("%T %+v %#v\n", s, s, s)

	var x any = c
	if v, ok := x.(Celsius); ok {
		fmt.Println("Celsius", v)
	}
	_, isFloat := x.(float64)
	fmt.Println(isFloat)
	x = ids
	switch v := x.(type) {
	case []uint64:
		fmt.Println("slice", v)
	case IDs:
		fmt.Println("IDs", v)
	}
	fmt.Println(any(Name("raft")) == any(n), any(n) == any("raft"))
}
