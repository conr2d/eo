package main

import (
	"context"
	"fmt"
	"os"
	"regexp"
	"runtime"
	"testing"
)

func matchString(pat, str string) (bool, error) {
	re, err := regexp.Compile(pat)
	if err != nil {
		return false, err
	}
	return re.MatchString(str), nil
}

func TestPass(t *testing.T) {
	t.Log("one", 2)
	t.Logf("multi\nline %d", 3)
	t.Logf("no newline added\n")
}

func TestErrors(t *testing.T) {
	defer fmt.Println("deferred in TestErrors")
	t.Error("first", "error")
	t.Errorf("second %q", "error")
	fmt.Println("failed:", t.Failed())
}

func TestFatal(t *testing.T) {
	defer fmt.Println("deferred after Fatal")
	t.Fatalf("stop %d", 1)
	fmt.Println("unreachable")
}

func TestSkip(t *testing.T) {
	t.Skip("skipping", "now")
	fmt.Println("unreachable")
}

func TestSkipAfterFail(t *testing.T) {
	t.Error("fail first")
	t.SkipNow()
}

func TestSubtests(t *testing.T) {
	t.Cleanup(func() { fmt.Println("cleanup 1 of", t.Name()) })
	t.Cleanup(func() { fmt.Println("cleanup 2 of", t.Name()) })
	ok := t.Run("a b", func(t *testing.T) {
		fmt.Println("in", t.Name())
	})
	fmt.Println("a b ok:", ok)
	t.Run("dup", func(t *testing.T) { fmt.Println("in", t.Name()) })
	t.Run("dup", func(t *testing.T) { fmt.Println("in", t.Name()) })
	t.Run("dup#01", func(t *testing.T) { fmt.Println("in", t.Name()) })
	t.Run("", func(t *testing.T) { fmt.Println("in", t.Name()) })
	t.Run("tab\tandé", func(t *testing.T) { fmt.Println("in", t.Name()) })
	ok = t.Run("fails", func(t *testing.T) {
		t.Cleanup(func() { fmt.Println("cleanup of", t.Name()) })
		t.Run("nested", func(t *testing.T) {
			t.Log("nested log")
			t.Fatal("nested fatal")
		})
		t.Log("after nested")
	})
	fmt.Println("fails ok:", ok)
	t.Run("excluded", func(t *testing.T) { fmt.Println("unreachable") })
	t.Log("end of subtests")
}

func TestHelper(t *testing.T) {
	helper := func() {
		t.Helper()
		t.Log("from helper")
	}
	helper()
}

func TestFailNowParent(t *testing.T) {
	t.Run("child", func(c *testing.T) {
		t.FailNow()
	})
	fmt.Println("unreachable")
}

// reporter and helper are interfaces that a *testing.T implements, as testify's TestingT.
type reporter interface {
	Errorf(format string, args ...any)
}

type helper interface {
	Helper()
}

func report(r reporter) {
	if h, ok := r.(helper); ok {
		h.Helper()
	}
	r.Errorf("via %s", "interface")
}

func TestInterface(t *testing.T) {
	report(t)
}

// check reports through a testing.TB.
func check(tb testing.TB, ok bool, what string) {
	tb.Helper()
	if !ok {
		tb.Errorf("%s: check failed in %s", what, tb.Name())
	}
	tb.Cleanup(func() { fmt.Println("cleanup through TB of", tb.Name(), tb.Failed()) })
}

func TestTB(t *testing.T) {
	check(t, true, "first")
	check(t, false, "second")
}

// A cleanup that calls Goexit: the remaining cleanups still run, and the test passes.
func TestCleanupGoexit(t *testing.T) {
	t.Cleanup(func() { fmt.Println("cleanup after goexit") })
	t.Cleanup(func() { runtime.Goexit() })
}

// A cleanup that calls FailNow while the test panics: the Goexit replaces the panic, and the test
// fails without ending the program.
func TestCleanupFailNowPanic(t *testing.T) {
	t.Cleanup(func() { fmt.Println("cleanup after FailNow") })
	t.Cleanup(func() { t.FailNow() })
	panic("replaced")
}

// The context of a test is canceled just before its cleanups run, and a subtest has its own.
func TestContext(t *testing.T) {
	ctx := t.Context()
	fmt.Println("err before cleanup:", ctx.Err())
	t.Cleanup(func() {
		<-ctx.Done()
		fmt.Println("err in cleanup:", ctx.Err(), t.Context().Err())
	})
	var sub context.Context
	t.Run("sub", func(t *testing.T) {
		sub = t.Context()
		fmt.Println("sub err:", sub.Err(), ctx.Err())
	})
	fmt.Println("sub err after sub:", sub.Err(), ctx.Err())
	var tb testing.TB = t
	fmt.Println("TB err:", tb.Context().Err())
	done := make(chan struct{})
	go func() {
		<-ctx.Done()
		fmt.Println("goroutine saw", ctx.Err())
		close(done)
	}()
	t.Cleanup(func() { <-done })
}

func TestLast(t *testing.T) {
	fmt.Println("last ran")
}

func main() {
	os.Args = append(os.Args, "-test.v", "-test.skip=TestSubtests/excluded")
	testing.Main(matchString, []testing.InternalTest{
		{"TestPass", TestPass},
		{"TestErrors", TestErrors},
		{"TestFatal", TestFatal},
		{"TestSkip", TestSkip},
		{"TestSkipAfterFail", TestSkipAfterFail},
		{"TestSubtests", TestSubtests},
		{"TestHelper", TestHelper},
		{"TestFailNowParent", TestFailNowParent},
		{"TestInterface", TestInterface},
		{"TestTB", TestTB},
		{"TestCleanupGoexit", TestCleanupGoexit},
		{"TestCleanupFailNowPanic", TestCleanupFailNowPanic},
		{"TestContext", TestContext},
		{"TestLast", TestLast},
	}, nil, nil)
}
