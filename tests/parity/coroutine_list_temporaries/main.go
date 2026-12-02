// Calls of coroutines, sends, and conditions whose operands build slices, maps, and arrays from
// braced lists of strings: each list is built before the statement that suspends. A receive in an
// element of a keyed list is saved before the list.
package main

import "fmt"

type item struct {
	name string
	tags []string
}

// total, lookup, describe, and countArr pass a value through a channel, so each is translated as a
// coroutine.
func total(ch chan int, xs []string) int {
	ch <- len(xs)
	n := <-ch
	for _, x := range xs {
		n += len(x)
	}
	return n
}

func lookup(ch chan int, m map[string]int) int {
	ch <- m["a"]
	return <-ch + len(m)
}

func describe(ch chan int, it *item) string {
	ch <- len(it.tags)
	return fmt.Sprint(it.name, <-ch, it.tags)
}

func countArr(ch chan int, a [3]string) int {
	ch <- len(a[1])
	return <-ch
}

var calls int

func name() string {
	calls++
	return fmt.Sprint("n", calls)
}

func main() {
	ch := make(chan int, 1)
	fmt.Println(total(ch, []string{"a", "bb"}))
	xs := []string{"c"}
	n := total(ch, append(xs, "dd", name()))
	fmt.Println(n, xs, calls)
	fmt.Println(lookup(ch, map[string]int{"a": 5, "b": 6}))
	fmt.Println(describe(ch, &item{name: "i", tags: []string{"t", "u"}}))
	fmt.Println(total(ch, []string{3: "z"}), countArr(ch, [3]string{1: "kk"}))
	fmt.Println(total(ch, []string{name(), "b"}))
	fmt.Println(calls)
	names := make(chan string, 1)
	names <- "w"
	fmt.Println(total(ch, []string{2: <-names}))
	fmt.Println(total(ch, append([]string{"a"}, "b")), total(ch, []string{}))

	lists := make(chan []string, 1)
	y := "y"
	lists <- []string{"x", y}
	fmt.Println(<-lists)

	if total(ch, []string{"q"}) > 3 {
		fmt.Println("big")
	} else if total(ch, []string{"r"}) == 2 {
		fmt.Println("two")
	}
	for i := 0; total(ch, []string{"s"}) > i; i++ {
		fmt.Println("loop", i)
	}
}
