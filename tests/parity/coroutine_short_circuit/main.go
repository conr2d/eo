// Conditions and assignments whose && or || has a right operand that calls a coroutine and a left
// operand that builds a string: the right operand runs only when the left one does not decide the
// result. Also a left operand that calls a coroutine, a || of an && whose right operand suspends, an
// && that is an argument, and an && that guards a slice expression in an argument of a coroutine.
package main

import "fmt"

var seen []string

func name(s string) string {
	seen = append(seen, s)
	return s
}

// ready and count pass a value through a channel, so each is translated as a coroutine.
func ready(ch chan int, n int) bool {
	ch <- n
	seen = append(seen, fmt.Sprint("r", n))
	return <-ch > 0
}

func count(ch chan int, n int) int {
	ch <- n
	seen = append(seen, fmt.Sprint("c", n))
	return <-ch
}

// pass hands its argument back after a send and a receive, so it is translated as a coroutine.
func pass(ch chan int, b bool) bool {
	ch <- 0
	<-ch
	return b
}

func main() {
	ch := make(chan int, 1)
	if name("a") == "a" && ready(ch, 1) {
		fmt.Println("a")
	}
	if name("b") == "x" && ready(ch, 2) {
		fmt.Println("b")
	}
	ok := name("c") != "" || ready(ch, 3)
	bad := name("d") == "" || ready(ch, 0)
	fmt.Println(ok, bad)
	if name("e") == "e" && count(ch, 4) == 4 && ready(ch, 5) {
		fmt.Println("e")
	}
	if name("f") == "x" {
		fmt.Println("f")
	} else if name("g") == "x" || ready(ch, 6) {
		fmt.Println("g")
	}
	for i := 0; name("h") == "h" && count(ch, i) < 2; i++ {
		fmt.Println("loop", i)
	}
	if ready(ch, 7) && name("i") == "i" {
		fmt.Println("i")
	}
	if name("j") == "x" && count(ch, 8) > 0 || ready(ch, 9) {
		fmt.Println("j")
	}
	fmt.Println(name("k") == "k" && ready(ch, 10), "tail")
	b := []int{1}
	n := 3
	fmt.Println(pass(ch, n <= len(b) && len(b[:n]) == 3))
	fmt.Println(seen)
}
