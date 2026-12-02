package main

import (
	"fmt"
	"runtime"
)

// The main goroutine calls Goexit, and no other goroutine is left: the program ends with status 2.
func main() {
	defer fmt.Println("deferred")
	runtime.Goexit()
	fmt.Println("unreachable")
}
