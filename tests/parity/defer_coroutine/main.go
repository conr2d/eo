package main

import (
	"fmt"
	"runtime"
	"sync"
	"time"
)

// node stops as raft's Node does: Stop hands a request to the run goroutine and waits until it ends.
type node struct {
	stopc chan struct{}
	done  chan struct{}
}

func newNode(name string) *node {
	n := &node{stopc: make(chan struct{}), done: make(chan struct{})}
	go n.run(name)
	return n
}

func (n *node) run(name string) {
	<-n.stopc
	fmt.Println("stopping", name)
	close(n.done)
}

func (n *node) Stop() {
	select {
	case n.stopc <- struct{}{}:
	case <-n.done:
		return
	}
	<-n.done
}

func send(ch chan int, v int) {
	ch <- v
}

// The deferred Stop runs after the return value is set and before the caller sees it.
func useNode() int {
	n := newNode("a")
	defer n.Stop()
	fmt.Println("using a")
	return 42
}

// The arguments of a deferred coroutine call are evaluated at the defer statement, and the deferred
// calls run last in, first out, whether coroutines or not.
func ordered(ch chan int) {
	x := 1
	defer fmt.Println("plain, deferred first")
	defer send(ch, x)
	defer fmt.Println("plain, deferred last")
	x = 2
	fmt.Println("x is", x)
}

// A deferred function literal that blocks.
func literal() (s string) {
	defer func() {
		time.Sleep(time.Millisecond)
		s += " and slept"
	}()
	return "returned"
}

// A panic runs the deferred coroutine call and goes on to the caller, whose deferred recover stops
// it.
func stopsThenPanics() {
	n := newNode("b")
	defer n.Stop()
	panic("boom")
}

func panicking() (r any) {
	defer func() {
		r = recover()
	}()
	stopsThenPanics()
	return "unreachable"
}

// A deferred coroutine call that panics replaces the panic, and the remaining calls still run.
func replaced() (r any) {
	defer func() {
		r = recover()
	}()
	defer fmt.Println("runs after the second panic")
	defer func() {
		ch := make(chan int, 1)
		ch <- 1
		<-ch
		panic("second")
	}()
	panic("first")
}

// A deferred call that panics at a normal return.
func panicsAtReturn() (r any) {
	defer func() {
		r = recover()
	}()
	n := newNode("c")
	defer n.Stop()
	defer func() {
		time.Sleep(time.Millisecond)
		panic("at return")
	}()
	return nil
}

// Goexit runs the deferred coroutine calls of every function it leaves.
func stopsThenGoexits() {
	n := newNode("d")
	defer n.Stop()
	runtime.Goexit()
}

func goexiting(done chan bool) {
	defer close(done)
	stopsThenGoexits()
	fmt.Println("unreachable after Goexit")
}

// defer wg.Wait() waits for the workers before the function returns.
func waits() {
	var wg sync.WaitGroup
	wg.Add(1)
	defer wg.Wait()
	go func() {
		time.Sleep(time.Millisecond)
		fmt.Println("worker done")
		wg.Done()
	}()
	fmt.Println("returning from waits")
}

func main() {
	fmt.Println("useNode returned", useNode())
	ch := make(chan int, 1)
	ordered(ch)
	fmt.Println("sent", <-ch)
	fmt.Println(literal())
	fmt.Println("recovered", panicking())
	fmt.Println("recovered", replaced())
	fmt.Println("recovered", panicsAtReturn())
	done := make(chan bool)
	go goexiting(done)
	<-done
	fmt.Println("goexit done")
	waits()
	fmt.Println("waits returned")
}
