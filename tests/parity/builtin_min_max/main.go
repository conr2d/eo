// The builtins min and max: integers of every size and sign, floats with NaN, signed zeros, and
// infinities, strings compared byte by byte, defined types, one argument and many, and the order
// in which the arguments are evaluated.
package main

import (
	"fmt"
	"math"
)

type Index uint64

type Celsius float64

type Name string

const KB = 1024

var trace []string

func note(s string, v int) int {
	trace = append(trace, s)
	return v
}

func sign(f float64) string {
	if math.Signbit(f) {
		return "-"
	}
	return "+"
}

func main() {
	var i8a int8 = -128
	var i8b int8 = 127
	var u8a uint8 = 0
	var u8b uint8 = 255
	var i64a int64 = math.MinInt64
	var i64b int64 = math.MaxInt64
	var u64a uint64 = 1
	var u64b uint64 = math.MaxUint64
	var ia int = 3
	var ib int = -7
	var ic int = 5
	fmt.Println(min(i8a, i8b), max(i8a, i8b))
	fmt.Println(min(u8a, u8b), max(u8a, u8b))
	fmt.Println(min(i64a, i64b), max(i64a, i64b))
	fmt.Println(min(u64a, u64b), max(u64a, u64b))
	fmt.Println(min(ia, ib, ic), max(ia, ib, ic), min(ia), max(ic))
	fmt.Println(min(ia, 4), max(ia, 4), min(u64a+1, 2), max(u64b-1, 1))
	var i16 int16 = -300
	var u32 uint32 = 70000
	var r32 rune = 'x'
	fmt.Println(min(i16, -301), max(u32, 69999), min(r32, 'a'), min(ia, KB), max(ia, KB)+min(ib, ic)*2)

	var idx1 Index = 9
	var idx2 Index = 4
	m := min(idx1, idx2)
	fmt.Printf("%T %v %v\n", m, m, max(idx1, idx2))

	nan := math.NaN()
	inf := math.Inf(1)
	ninf := math.Inf(-1)
	pz := 0.0
	nz := math.Copysign(0, -1)
	fmt.Println(min(1.5, nan), max(nan, 1.5), min(nan, inf), max(ninf, nan))
	fmt.Println(min(inf, ninf, 0.25), max(inf, ninf, 0.25), min(ninf, -1e308), max(inf, 1e308))
	fmt.Println(sign(min(pz, nz)), sign(min(nz, pz)), sign(max(pz, nz)), sign(max(nz, pz)))
	fmt.Println(sign(min(pz, pz)), sign(min(nz, nz)), sign(max(pz, pz)), sign(max(nz, nz)))
	fmt.Println(sign(min(pz, nz, pz)), sign(max(nz, pz, nz)), sign(min(1.0, nz)), sign(max(-1.0, nz)))
	fmt.Println(min(nan, nz), max(nz, nan), min(pz, nan), max(nan, pz))

	var fa float32 = 1.25
	var fb float32 = float32(math.NaN())
	var fz float32 = 0
	var fnz float32 = float32(math.Copysign(0, -1))
	fmt.Println(min(fa, 2), max(fa, 2), min(fa, fb), max(fb, fa))
	fmt.Println(sign(float64(min(fz, fnz))), sign(float64(max(fnz, fz))))

	var c1 Celsius = -40
	var c2 Celsius = 100
	c := max(c1, c2, Celsius(nan))
	fmt.Printf("%T %v %v\n", c, c, min(c1, c2))
	c = min(Celsius(nz), Celsius(pz))
	fmt.Println(sign(float64(c)))

	apple := "apple"
	apricot := "apricot"
	app := "app"
	empty := ""
	a := "a"
	ff := "\xff"
	del := "\x7f"
	z := "z"
	b80 := "\x80"
	delff := "\x7f\xff"
	fmt.Printf("%q %q\n", min(apple, apricot, app), max(apple, apricot, app))
	fmt.Printf("%q %q\n", min(empty, a), max(empty, a))
	fmt.Printf("%q %q\n", min(ff, del, z), max(b80, delff))
	fmt.Printf("%q %q\n", min("apple", "app"), max("", "a"))
	var n1 Name = "bob"
	var n2 Name = "alice"
	nm := min(n1, n2)
	fmt.Printf("%T %v %v\n", nm, nm, max(n1, n2, "carol"))

	r := min(note("a", 3), note("b", 1), note("c", 2))
	s := max(note("d", 1), 0, note("e", 5))
	fmt.Println(r, s, trace)
}
