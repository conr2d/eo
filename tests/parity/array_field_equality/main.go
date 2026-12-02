// Structs whose field is an array of an element type that is not comparable, directly, through a
// defined type, through a nested array, or through a struct that is not comparable, including an
// array of length 0: they convert to any and print as other structs do, and comparing two interface
// values that hold one panics, as for a struct with a map field.
package main

import "fmt"

type set map[int]struct{}

type pair [2]set

type cfg struct {
	name   string
	voters pair
}

type grid struct {
	rows [2][]int
}

type deep struct {
	cells [2][3][]int
	none  [0][]int
	cfgs  [2]cfg
}

type wrap struct {
	c cfg
	n int
}

func compare(a, b any) {
	defer func() {
		if r := recover(); r != nil {
			fmt.Println("recovered:", r)
		}
	}()
	fmt.Println(a == b)
}

func main() {
	c := cfg{name: "c", voters: pair{set{1: {}}, set{}}}
	g := grid{rows: [2][]int{{1}, nil}}
	var x any = c
	fmt.Println(x, g)
	fmt.Printf("%v %+v\n", wrap{c, 2}, g)
	compare(x, x)
	compare(g, g)
	compare(wrap{c, 3}, wrap{c, 3})
	compare(wrap{c, 3}, 1)
	compare(pair{}, pair{})
	d := deep{}
	fmt.Println(d)
	compare(d, d)
	compare([2][]int{{1}, nil}, [2][]int{})
}
