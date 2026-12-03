// The module's go 1.22 would select the timer channels of Go 1.22 and earlier, whose len and cap are
// 1, so the case asks for those of Go 1.23 and later, which Eo maps.

//go:debug asynctimerchan=0
package main

import (
	"fmt"
	"time"
)

type queue struct {
	items chan string
}

func size(c <-chan string) int {
	return len(c)
}

func main() {
	// len counts the buffered values; a nil or unbuffered channel has none.
	var nilc chan int
	fmt.Println("nil:", len(nilc), cap(nilc))
	unbuf := make(chan int)
	fmt.Println("unbuffered:", len(unbuf), cap(unbuf))
	c := make(chan string, 3)
	fmt.Println("empty:", len(c), cap(c))
	c <- "a"
	c <- "b"
	fmt.Println("two sent:", len(c), size(c))
	<-c
	fmt.Println("one received:", len(c))
	c <- "c"
	c <- "d"
	fmt.Println("full:", len(c), len(c) == cap(c))

	// A closed channel keeps its buffered values until they are received.
	close(c)
	fmt.Println("closed:", len(c))
	for len(c) > 0 {
		v := <-c
		fmt.Println("received", v, "left", len(c))
	}
	fmt.Println("drained:", len(c))

	// A blocked sender is not counted.
	done := make(chan bool)
	go func() {
		unbuf <- 1
		done <- true
	}()
	time.Sleep(10 * time.Millisecond)
	fmt.Println("blocked sender:", len(unbuf))
	fmt.Println("received", <-unbuf, <-done)

	// A field, and len in an expression.
	q := &queue{items: make(chan string, 4)}
	q.items <- "x"
	fmt.Println("field:", len(q.items), cap(q.items)-len(q.items))

	// The channel of a timer or a ticker reports len and cap 0, even with a value to receive.
	t := time.NewTimer(0)
	time.Sleep(10 * time.Millisecond)
	fmt.Println("timer:", len(t.C), cap(t.C))
	fmt.Println("timer value received:", !(<-t.C).IsZero())
	tk := time.NewTicker(time.Millisecond)
	time.Sleep(10 * time.Millisecond)
	fmt.Println("ticker:", len(tk.C), cap(tk.C))
	tk.Stop()
	a := time.After(0)
	time.Sleep(10 * time.Millisecond)
	fmt.Println("After:", len(a), cap(a))
	fmt.Println("After value received:", !(<-a).IsZero())
}
