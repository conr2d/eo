package main

import (
	"fmt"
	"math"
	"reflect"
)

type node struct {
	val  int
	next *node
}

type inner struct {
	Tags []string
	m    map[string]int
}

type outer struct {
	Name  string
	in    inner
	Any   any
	Arr   [2][]int
	F     func()
	Ch    chan int
	Bytes []byte
}

type bytes []byte

func check(name string, x, y any) {
	fmt.Println(name, reflect.DeepEqual(x, y))
}

func main() {
	check("ints", 1, 1)
	check("ints differ", 1, 2)
	check("int and string", 1, "1")
	check("nil and nil", nil, nil)
	check("nil and typed nil", nil, (*node)(nil))
	check("typed nils", (*node)(nil), (*node)(nil))
	check("nil and empty slice", []int(nil), []int{})
	check("nil slices", []int(nil), []int(nil))
	check("slices", []int{1, 2}, []int{1, 2})
	check("slices differ", []int{1, 2}, []int{1, 3})
	check("slices lengths", []int{1, 2}, []int{1})

	nan := []float64{math.NaN()}
	check("same NaN slice", nan, nan)
	check("NaN slices", nan, []float64{math.NaN()})
	check("NaN", math.NaN(), math.NaN())
	check("subslices", nan[:0], nan[:0])

	m := map[string]float64{"a": math.NaN()}
	check("same NaN map", m, m)
	check("NaN maps", m, map[string]float64{"a": math.NaN()})
	check("maps", map[string][]int{"a": {1}}, map[string][]int{"a": {1}})
	check("maps keys differ", map[string]int{"a": 1}, map[string]int{"b": 1})
	check("nil and empty map", map[string]int(nil), map[string]int{})
	// Values that differ after equal ones, whose copies an implementation might find at the
	// addresses of copies it already compared.
	check("maps of slices",
		map[string][]int{"a": {1}, "b": {2}, "c": {3}, "d": {4}},
		map[string][]int{"a": {1}, "b": {2}, "c": {3}, "d": {5}})
	check("slices of maps",
		[]map[int]any{{0: "x"}, {0: "x"}},
		[]map[int]any{{0: "x"}, {0: "y"}})
	check("maps of interfaces",
		map[string]any{"a": []int{1}, "b": []int{2}, "c": []int{3}, "d": []int{4}},
		map[string]any{"a": []int{1}, "b": []int{2}, "c": []int{3}, "d": []int{5}})

	check("arrays", [2]int{1, 2}, [2]int{1, 2})
	check("arrays differ", [2]int{1, 2}, [2]int{2, 1})

	check("bytes", []byte("abc"), []byte("abc"))
	check("bytes differ", []byte("abc"), []byte("abd"))
	check("defined bytes", bytes("abc"), bytes("abc"))
	check("defined bytes and bytes", bytes("abc"), []byte("abc"))

	// A func or a channel in an interface is not covered by Eo, so these are compared as fields.
	g := func() {}
	ch := make(chan int)

	a := &node{val: 1}
	a.next = a
	b := &node{val: 1}
	b.next = b
	check("cycles", a, b)
	c := &node{val: 1, next: &node{val: 2}}
	c.next.next = c
	d := &node{val: 1, next: &node{val: 3}}
	d.next.next = d
	check("cycles differ", c, d)

	p := &node{val: 1}
	check("pointers", p, &node{val: 1})
	check("structs", *p, node{val: 1})

	o1 := outer{Name: "x", in: inner{Tags: []string{"t"}, m: map[string]int{"k": 1}}, Any: []int{1}, Arr: [2][]int{{1}, nil}, Bytes: []byte{}}
	o2 := outer{Name: "x", in: inner{Tags: []string{"t"}, m: map[string]int{"k": 1}}, Any: []int{1}, Arr: [2][]int{{1}, nil}, Bytes: []byte{}}
	check("outer", o1, o2)
	o2.in.m["k"] = 2
	check("outer unexported differs", o1, o2)
	o2.in.m["k"] = 1
	o2.Any = []int32{1}
	check("outer any type differs", o1, o2)
	o2.Any = []int{1}
	o2.Arr[1] = []int{}
	check("outer array differs", o1, o2)
	o2.Arr[1] = nil
	o2.Bytes = nil
	check("outer bytes nil", o1, o2)
	o2.Bytes = []byte{}
	o2.F = g
	check("outer func", o1, o2)
	o2.F = nil
	o1.Ch = ch
	o2.Ch = ch
	check("outer same chan", o1, o2)
	o2.Ch = make(chan int)
	check("outer chans", o1, o2)
	o1.Ch = nil
	o2.Ch = nil
	check("outer nil chans and funcs", o1, o2)

	var e1, e2 error
	check("nil errors", e1, e2)
	e1 = fmt.Errorf("x")
	e2 = fmt.Errorf("x")
	check("errors", e1, e2)
	check("interfaces in slices", []any{1, "a", nil}, []any{1, "a", nil})
	check("interfaces in slices differ", []any{1, "a", nil}, []any{1, "a", 0})
}
