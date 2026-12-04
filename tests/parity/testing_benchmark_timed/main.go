package main

import (
	"fmt"
	"os"
	"regexp"
	"testing"
	"time"
)

func matchString(pat, str string) (bool, error) {
	re, err := regexp.Compile(pat)
	if err != nil {
		return false, err
	}
	return re.MatchString(str), nil
}

const benchtime = 20 * time.Millisecond

var prevN int

// checkN reports an N that does not grow as Go's prediction grows it, from the previous N.
func checkN(name string, n int) {
	if n != 1 && (n <= prevN || n > 100*prevN) {
		fmt.Println(name, "N", n, "after", prevN)
	}
	prevN = n
}

func BenchmarkTimed(b *testing.B) {
	checkN("BenchmarkTimed", b.N)
	for i := 0; i < b.N; i++ {
		time.Sleep(time.Millisecond)
	}
	if b.Elapsed() >= benchtime {
		fmt.Println("BenchmarkTimed reached the benchtime")
	}
}

func BenchmarkTimedLoop(b *testing.B) {
	calls := 0
	for b.Loop() {
		calls++
		time.Sleep(time.Millisecond)
	}
	fmt.Println("BenchmarkTimedLoop", calls == b.N, b.N > 1, b.Elapsed() >= benchtime)
}

func main() {
	os.Args = append(os.Args, "-test.bench=.", "-test.benchtime=20ms")
	testing.Main(matchString, nil, []testing.InternalBenchmark{
		{"BenchmarkTimed", BenchmarkTimed},
		{"BenchmarkTimedLoop", BenchmarkTimedLoop},
	}, nil)
}
