// The math/rand package's top-level functions, which Go seeds at random: the ranges of their
// results, every value of a small Intn, and the panics of Intn and Int63n for a bound that is not
// positive.
package main

import (
	"fmt"
	"math/rand"
)

func attempt(name string, f func()) {
	defer func() { fmt.Println(name, recover()) }()
	f()
}

func main() {
	ok := true
	seen := make([]bool, 7)
	for i := 0; i < 10000; i++ {
		if f := rand.Float64(); f < 0 || f >= 1 {
			ok = false
		}
		n := rand.Intn(7)
		if n < 0 || n >= 7 {
			ok = false
		} else {
			seen[n] = true
		}
		if m := rand.Int63n(1 << 40); m < 0 || m >= 1<<40 {
			ok = false
		}
		if rand.Int63() < 0 || rand.Int() < 0 {
			ok = false
		}
	}
	fmt.Println("in range:", ok)
	fmt.Println("every value of Intn(7):", seen)
	attempt("Intn(0):", func() { rand.Intn(0) })
	attempt("Int63n(-1):", func() { rand.Int63n(-1) })
}
