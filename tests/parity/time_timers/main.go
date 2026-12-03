// The module's go 1.22 would select the timer channels of Go 1.22 and earlier, so the case asks
// for those of Go 1.23 and later, the default of a module of go 1.23 or later, which Eo maps.

//go:debug asynctimerchan=0
package main

import (
	"fmt"
	"time"
)

func attempt(name string, f func()) {
	defer func() {
		fmt.Println(name, "recovered:", recover())
	}()
	f()
}

func ready(c <-chan time.Time) bool {
	select {
	case <-c:
		return true
	default:
		return false
	}
}

func main() {
	// A timer sends the time it was due.
	start := time.Now()
	t := time.NewTimer(10 * time.Millisecond)
	v := <-t.C
	fmt.Println("fired after 10ms:", v.Sub(start) >= 10*time.Millisecond)

	// Stop and Reset report whether the timer was active.
	fmt.Println("Stop after the value was received:", t.Stop())
	fmt.Println("Reset of a stopped timer:", t.Reset(time.Hour))
	fmt.Println("Stop of an active timer:", t.Stop())
	fmt.Println("Stop again:", t.Stop())

	// A timer that is due has its value at once, and Stop and Reset discard a value not received.
	fmt.Println("Reset(0):", t.Reset(0))
	fmt.Println("Stop with a value not received:", t.Stop())
	fmt.Println("stale value after Stop:", ready(t.C))
	fmt.Println("Reset(0) again:", t.Reset(0))
	fmt.Println("value at once:", ready(t.C))
	fmt.Println("negative duration, value at once:", ready(time.NewTimer(-time.Second).C))
	u := time.NewTimer(time.Hour)
	fmt.Println("Reset of an active timer:", u.Reset(time.Hour))
	fmt.Println("Reset(0) of an active timer:", u.Reset(0))
	fmt.Println("Reset with a value not received:", u.Reset(time.Hour))
	fmt.Println("stale value after Reset:", ready(u.C))
	fmt.Println("Stop:", u.Stop())
	fmt.Println("Stop again:", u.Stop())

	// A value received late is still the time the timer was due.
	late := time.NewTimer(time.Millisecond)
	time.Sleep(20 * time.Millisecond)
	fmt.Println("late value is the due time:", time.Since(<-late.C) >= 19*time.Millisecond)

	// Reset wakes a goroutine blocked on C, and Stop leaves it blocked.
	w := time.NewTimer(time.Hour)
	got := make(chan bool)
	go func() {
		<-w.C
		got <- true
	}()
	time.Sleep(time.Millisecond)
	w.Reset(time.Millisecond)
	fmt.Println("Reset woke the receiver:", <-got)
	s := time.NewTimer(5 * time.Millisecond)
	s.Stop()
	select {
	case <-s.C:
		fmt.Println("stopped timer fired")
	case <-time.After(20 * time.Millisecond):
		fmt.Println("After fired, the stopped timer did not")
	}

	// AfterFunc runs its function in its own goroutine and has no channel.
	done := make(chan int)
	n := 0
	f := time.AfterFunc(time.Millisecond, func() {
		n++
		done <- n
	})
	fmt.Println("AfterFunc's C is nil:", f.C == nil)
	fmt.Println("AfterFunc ran:", <-done)
	fmt.Println("Stop after it ran:", f.Stop())
	fmt.Println("Reset after it ran:", f.Reset(time.Millisecond))
	fmt.Println("AfterFunc ran again:", <-done)
	g := time.AfterFunc(time.Hour, func() { panic("unreachable") })
	fmt.Println("Stop before it ran:", g.Stop())
	fmt.Println("Reset of a stopped AfterFunc:", g.Reset(time.Hour))
	fmt.Println("Stop:", g.Stop())

	// A ticker ticks until Stop, and Reset and Stop discard a tick not received.
	tk := time.NewTicker(time.Millisecond)
	a := <-tk.C
	b := <-tk.C
	fmt.Println("ticks increase:", b.After(a))
	time.Sleep(5 * time.Millisecond)
	tk.Reset(time.Hour)
	fmt.Println("stale tick after Reset:", ready(tk.C))
	tk.Reset(time.Millisecond)
	fmt.Println("tick after Reset:", !(<-tk.C).Before(b))
	tk.Stop()
	time.Sleep(5 * time.Millisecond)
	fmt.Println("tick after Stop:", ready(tk.C))
	tk.Stop()
	fmt.Println("Tick(0) is nil:", time.Tick(0) == nil)
	fmt.Println("Tick(-1) is nil:", time.Tick(-1) == nil)
	<-time.Tick(time.Millisecond)
	fmt.Println("Tick ticked")
	fmt.Printf("%T %T\n", t, tk)

	// The panics of misuse.
	var zt time.Timer
	var ztk time.Ticker
	var nt *time.Timer
	attempt("NewTicker(0)", func() { time.NewTicker(0) })
	attempt("Ticker.Reset(-1)", func() { tk.Reset(-1) })
	attempt("uninitialized Timer.Stop", func() { zt.Stop() })
	attempt("uninitialized Timer.Reset", func() { zt.Reset(time.Second) })
	attempt("uninitialized Ticker.Stop", func() { ztk.Stop() })
	attempt("uninitialized Ticker.Reset", func() { ztk.Reset(time.Second) })
	attempt("uninitialized Ticker.Reset(0)", func() { ztk.Reset(0) })
	attempt("nil Timer.Stop", func() { nt.Stop() })
}
