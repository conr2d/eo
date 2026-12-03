package main

import (
	"context"
	"errors"
	"fmt"
	"time"
)

type key string

type timeouter interface {
	Timeout() bool
}

// A Context of the program's own, which context cannot see into, so a child of it waits for it in
// a goroutine.
type customCtx struct {
	context.Context
	done chan struct{}
}

func (c *customCtx) Done() <-chan struct{} {
	return c.done
}

func (c *customCtx) Err() error {
	select {
	case <-c.done:
		return context.Canceled
	default:
		return nil
	}
}

func isDone(ctx context.Context) bool {
	select {
	case <-ctx.Done():
		return true
	default:
		return false
	}
}

func attempt(name string, f func()) {
	defer func() {
		fmt.Println(name, "recovered:", recover())
	}()
	f()
}

func main() {
	bg := context.Background()
	_, ok := bg.Deadline()
	fmt.Println(bg, context.TODO(), bg.Done() == nil, bg.Err(), bg.Value(key("k")), ok)
	fmt.Println(bg == context.Background(), bg == context.TODO())
	fmt.Printf("%T %T\n", bg, context.TODO())

	// Cancel closes Done and sets Err once.
	ctx, cancel := context.WithCancel(bg)
	fmt.Println(ctx, isDone(ctx), ctx.Err(), context.Cause(ctx))
	cancel()
	<-ctx.Done()
	fmt.Println(isDone(ctx), ctx.Err(), errors.Is(ctx.Err(), context.Canceled), context.Cause(ctx))
	cancel()
	fmt.Println(ctx.Err() == context.Canceled)

	// Canceling a parent cancels its children, which keep their values.
	parent, pcancel := context.WithCancel(bg)
	child, ccancel := context.WithCancel(parent)
	defer ccancel()
	vctx := context.WithValue(child, key("k"), "v")
	fmt.Println(vctx)
	fmt.Println(vctx.Value(key("k")), vctx.Value("k"), vctx.Value(key("x")))
	wc := context.WithoutCancel(vctx)
	fmt.Println(wc, wc.Value(key("k")), wc.Done() == nil)
	results := make(chan int)
	for i := range 3 {
		go func() {
			<-vctx.Done()
			results <- i
		}()
	}
	pcancel()
	sum := 0
	for range 3 {
		sum += <-results
	}
	fmt.Println(sum, child.Err(), vctx.Err(), isDone(vctx), wc.Err(), context.Cause(wc))

	// Values are found through every kind of context.
	c1 := context.WithValue(bg, key("a"), 1)
	c2 := context.WithValue(c1, key("b"), 2)
	c3, cancel3 := context.WithCancel(c2)
	c4, cancel4 := context.WithTimeout(c3, time.Hour)
	fmt.Println(c4.Value(key("a")), c4.Value(key("b")), c4.Value(key("c")))
	fmt.Println(context.WithValue(c3, "s", time.Second))

	// A deadline later than the parent's is the parent's.
	d4, ok4 := c4.Deadline()
	c5, cancel5 := context.WithDeadline(c4, d4.Add(time.Minute))
	d5, ok5 := c5.Deadline()
	fmt.Println(ok4, ok5, d4.Equal(d5))
	cancel3()
	<-c5.Done()
	fmt.Println(c4.Err(), c5.Err())
	cancel4()
	cancel5()

	// A cause set by the CancelCauseFunc reaches the children.
	cc, ccause := context.WithCancelCause(bg)
	ccChild, ccChildCancel := context.WithCancel(cc)
	ccause(errors.New("boom"))
	fmt.Println(cc.Err(), context.Cause(cc), ccChild.Err(), context.Cause(ccChild))
	ccChildCancel()
	cn, cnCancel := context.WithCancelCause(bg)
	cnCancel(nil)
	fmt.Println(context.Cause(cn))

	// A deadline closes Done with DeadlineExceeded.
	tctx, tcancel := context.WithTimeout(bg, 10*time.Millisecond)
	<-tctx.Done()
	err := tctx.Err()
	t, isTimeouter := err.(timeouter)
	fmt.Println(err, errors.Is(err, context.DeadlineExceeded), context.Cause(tctx) == context.DeadlineExceeded)
	fmt.Printf("%T %v %v\n", err, isTimeouter, t.Timeout())
	tcancel()
	fmt.Println(tctx.Err())
	tc, tcCancel := context.WithTimeoutCause(bg, time.Millisecond, errors.New("slow"))
	<-tc.Done()
	fmt.Println(tc.Err(), context.Cause(tc))
	tcCancel()

	// A deadline that has passed cancels at once.
	past, pastCancel := context.WithDeadline(bg, time.Now().Add(-time.Second))
	fmt.Println(isDone(past), past.Err())
	pastCancel()
	fmt.Println(past.Err())
	early, earlyCancel := context.WithTimeout(bg, time.Hour)
	earlyCancel()
	fmt.Println(early.Err(), context.Cause(early))

	// A child of a Context of the program's own.
	cp := &customCtx{Context: bg, done: make(chan struct{})}
	cpChild, cpCancel := context.WithCancel(cp)
	fmt.Println(cpChild, isDone(cpChild))
	close(cp.done)
	<-cpChild.Done()
	fmt.Println(cpChild.Err(), context.Cause(cpChild))
	cpCancel()
	closed := &customCtx{Context: bg, done: make(chan struct{})}
	close(closed.done)
	closedChild, closedCancel := context.WithCancel(closed)
	fmt.Println(isDone(closedChild), closedChild.Err())
	closedCancel()

	attempt("nil parent", func() { _, c := context.WithCancel(nil); c() })
	attempt("nil parent value", func() { _ = context.WithValue(nil, key("k"), 1) })
	attempt("nil key", func() { _ = context.WithValue(bg, nil, 1) })
	attempt("slice key", func() { _ = context.WithValue(bg, []int{1}, 1) })
}
