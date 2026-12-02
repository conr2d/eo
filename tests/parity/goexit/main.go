package main

import (
	"fmt"
	"os"
	"runtime"
	"sync"
)

type loud struct{}

// String ends the goroutine that prints a loud, from inside fmt, whose recover does not stop it.
func (loud) String() string {
	runtime.Goexit()
	return "loud"
}

// run starts f in a goroutine and waits until the goroutine ends.
func run(name string, f func()) {
	done := make(chan bool)
	go func() {
		defer close(done)
		defer fmt.Println(name, "ended")
		f()
		fmt.Println("unreachable")
	}()
	<-done
}

func deferred() {
	defer func() { fmt.Println("recover:", recover()) }()
	defer fmt.Println("deferred")
	runtime.Goexit()
}

func nested() {
	defer fmt.Println("outer deferred")
	func() {
		defer fmt.Println("inner deferred")
		runtime.Goexit()
	}()
	fmt.Println("unreachable")
}

// A deferred call panics during the Goexit, and a later one recovers the panic: the Goexit goes on.
func panicDuring() {
	defer fmt.Println("still exiting")
	defer func() { fmt.Println("recovered:", recover()) }()
	defer func() { panic("during goexit") }()
	runtime.Goexit()
}

// The same, with the panic recovered by a calling function.
func panicDuringCaller() {
	defer fmt.Println("caller still exiting")
	defer func() { fmt.Println("caller recovered:", recover()) }()
	func() {
		defer fmt.Println("callee deferred")
		defer func() { panic("during goexit in callee") }()
		runtime.Goexit()
	}()
	fmt.Println("unreachable")
}

// A deferred call calls Goexit during a panic, and a later one panics: the caller recovers that
// panic, and the Goexit goes on.
func goexitDuringPanic() {
	defer fmt.Println("caller of panicking callee still exiting")
	defer func() { fmt.Println("caller recovered:", recover()) }()
	func() {
		defer func() { panic("after goexit") }()
		defer func() { runtime.Goexit() }()
		panic("before goexit")
	}()
	fmt.Println("unreachable")
}

// A panic in a function that a deferred call calls during a Goexit, recovered in that function: the
// deferred call goes on, as in Go, and so does the Goexit after it.
func recoveredBelow() {
	defer func() {
		func() {
			defer func() { fmt.Println("recovered below:", recover()) }()
			panic("below")
		}()
		fmt.Println("deferred call goes on")
	}()
	runtime.Goexit()
}

func printing() {
	fmt.Println("prints", loud{})
}

func once() {
	f := sync.OnceFunc(runtime.Goexit)
	for i := 0; i < 2; i++ {
		func() {
			defer func() {
				r := recover()
				fmt.Printf("%T %v\n", r, r)
			}()
			f()
		}()
	}
}

func main() {
	run("deferred", deferred)
	run("nested", nested)
	run("panic during", panicDuring)
	run("panic during, caller", panicDuringCaller)
	run("goexit during panic", goexitDuringPanic)
	run("recovered below", recoveredBelow)
	run("printing", printing)
	run("once", func() {
		once()
		runtime.Goexit()
	})
	go func() {
		<-make(chan bool, 1)
	}()
	done := make(chan bool)
	go func() {
		<-done
		fmt.Println("main has exited")
		os.Exit(3)
	}()
	defer close(done)
	defer fmt.Println("main deferred")
	runtime.Goexit()
}
