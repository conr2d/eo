// go and defer statements that call a method of an interface value: the receiver and the arguments
// are evaluated in the launching goroutine, and a nil interface panics there, before the launch.
package main

import (
	"fmt"
	"sync"
)

type Greeter interface {
	Greet(name string, n int)
}

type Sender interface {
	Send(v int)
}

type english struct {
	wg *sync.WaitGroup
}

func (e english) Greet(name string, n int) {
	fmt.Println("hello", name, n)
	if e.wg != nil {
		e.wg.Done()
	}
}

type relay struct {
	ch chan int
}

func (p *relay) Send(v int) {
	p.ch <- v
}

var calls int

func next() int {
	calls++
	return calls
}

func launchNil(g Greeter) {
	defer func() {
		fmt.Println("recovered go:", recover(), calls)
	}()
	go g.Greet("nobody", next())
	fmt.Println("not reached")
}

func deferNil(g Greeter) {
	defer func() {
		fmt.Println("recovered defer:", recover(), calls)
	}()
	defer g.Greet("nobody", next())
	fmt.Println("not reached")
}

func deferred(g Greeter) {
	name := "first"
	defer g.Greet(name, next())
	name = "second"
	g = english{}
	fmt.Println("body", name)
}

func send(s Sender, v int) {
	defer s.Send(v)
	fmt.Println("sending", v)
}

func main() {
	var wg sync.WaitGroup
	wg.Add(1)
	var g Greeter = english{wg: &wg}
	name := "go"
	go g.Greet(name, next())
	name = "changed"
	g = nil
	wg.Wait()

	p := &relay{ch: make(chan int)}
	var s Sender = p
	go s.Send(7)
	s = nil
	fmt.Println("received", <-p.ch)

	deferred(english{})

	go send(p, 9)
	fmt.Println("received", <-p.ch)

	launchNil(nil)
	deferNil(nil)
	fmt.Println(name, calls)
}
