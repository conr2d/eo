// Anonymous struct types inside functions: the table of a table-driven loop, with grouped fields
// and a nested anonymous struct, a zero value assigned from a literal of the identical type, ==,
// a pointer, a map value, a copy, a type spelled only in a function literal, which is defined in
// the literal's body, a field of a local type declared in a nested block, and printing.
package main

import "fmt"

func add(a, b int) int { return a + b }

func table() {
	for i, tt := range []struct {
		name     string
		in, want int
		pos      struct{ x, y int }
	}{
		{"zero", 0, 0, struct{ x, y int }{}},
		{name: "one", in: 1, want: 2, pos: struct{ x, y int }{1, 2}},
		{name: "bad", in: 2, want: 5},
	} {
		got := add(tt.in, tt.in)
		fmt.Println(i, tt.name, got == tt.want, tt.pos.x+tt.pos.y)
		fmt.Println(tt)
		fmt.Printf("%v %+v\n", tt.pos, tt.pos)
	}
}

func values() {
	var p struct {
		a int
		b string
	}
	fmt.Println(p, p.a, p.b == "")
	p = struct {
		a int
		b string
	}{1, "x"}
	fmt.Println(p, p == struct {
		a int
		b string
	}{1, "x"})
	c := p
	c.a = 2
	fmt.Println(p.a, c.a, p == c)

	q := &struct{ n int }{n: 3}
	q.n++
	fmt.Println(q.n, *q)

	m := map[string]struct{ c int }{"a": {1}, "b": {c: 2}}
	fmt.Println(m["a"].c, m["b"].c, m["z"].c, len(m))

	f := func() string {
		s := struct{ k string }{"in literal"}
		return s.k
	}
	fmt.Println(f())

	ss := []struct{ v []int }{{[]int{1, 2}}, {nil}}
	fmt.Println(len(ss[0].v), ss[1].v == nil)

	{
		type pair struct{ l, r int }
		w := struct{ p pair }{pair{1, 2}}
		fmt.Println(w.p.r, w)
	}
}

func main() {
	table()
	values()
}
