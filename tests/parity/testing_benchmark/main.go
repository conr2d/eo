package main

import (
	"fmt"
	"os"
	"regexp"
	"testing"
)

func matchString(pat, str string) (bool, error) {
	re, err := regexp.Compile(pat)
	if err != nil {
		return false, err
	}
	return re.MatchString(str), nil
}

func BenchmarkCount(b *testing.B) {
	fmt.Println("BenchmarkCount N", b.N)
	sum := 0
	for i := 0; i < b.N; i++ {
		sum += i
	}
	_ = sum
}

func BenchmarkLoop(b *testing.B) {
	n := 0
	for b.Loop() {
		n++
	}
	fmt.Println("BenchmarkLoop iterations", n, "N", b.N)
}

func BenchmarkMetrics(b *testing.B) {
	b.ReportAllocs()
	b.ReportMetric(0, "ns/op")
	b.ReportMetric(1234.5, "big/op")
	b.ReportMetric(123.45, "hundreds/op")
	b.ReportMetric(12.345, "tens/op")
	b.ReportMetric(1.2345, "ones/op")
	b.ReportMetric(0.12345, "tenths/op")
	b.ReportMetric(0.012345, "hundredths/op")
	b.ReportMetric(0.0012345, "thousandths/op")
	b.ReportMetric(0.00012345, "tiny/op")
	b.ReportMetric(-3, "negative/op")
	b.ReportMetric(7, "allocs/op")
	b.ReportMetric(float64(64*b.N), "B/op")
}

func BenchmarkBytes(b *testing.B) {
	b.SetBytes(1024)
	b.ReportMetric(0, "ns/op")
	b.ReportMetric(2.5, "MB/s")
}

func BenchmarkLog(b *testing.B) {
	b.Logf("run with N=%d", b.N)
	b.ReportMetric(0, "ns/op")
}

func BenchmarkLongLog(b *testing.B) {
	for i := 0; i < 12; i++ {
		b.Log("line", i)
	}
	b.ReportMetric(0, "ns/op")
}

func BenchmarkSub(b *testing.B) {
	for _, name := range []string{"a", "b", "a", "c d"} {
		ok := b.Run(name, func(b *testing.B) {
			fmt.Println("sub", b.Name(), b.N)
			b.ReportMetric(0, "ns/op")
			b.ReportMetric(float64(len(name)), "len/op")
		})
		fmt.Println("Run", name, ok)
	}
	b.Run("skip", func(b *testing.B) {
		b.Skip("skipped sub")
	})
	b.Run("fail", func(b *testing.B) {
		b.Error("failed sub")
	})
}

func BenchmarkSkipped(b *testing.B) {
	b.Skip("not now")
}

func BenchmarkCleanup(b *testing.B) {
	ctx := b.Context()
	b.Cleanup(func() {
		fmt.Println("cleanup", b.N, ctx.Err())
	})
	fmt.Println("context", ctx.Err())
	b.ReportMetric(0, "ns/op")
}

func BenchmarkTimer(b *testing.B) {
	b.StopTimer()
	b.StartTimer()
	b.ResetTimer()
	fmt.Println("elapsed", b.Elapsed() >= 0)
	b.ReportMetric(0, "ns/op")
}

func BenchmarkFail(b *testing.B) {
	if b.N > 1 {
		b.Fatalf("failed at N=%d", b.N)
	}
	b.ReportMetric(0, "ns/op")
}

func BenchmarkNotMatched(b *testing.B) {
	fmt.Println("not matched")
}

func TestNotRun(t *testing.T) {
	fmt.Println("test not run")
}

func main() {
	os.Args = append(os.Args, "-test.run=^$", "-test.bench=^Benchmark[A-Z][a-z]+(Log)?$", "-test.skip=BenchmarkSub/c",
		"-test.benchtime=3x", "-test.count=2")
	testing.Main(matchString, []testing.InternalTest{
		{"TestNotRun", TestNotRun},
	}, []testing.InternalBenchmark{
		{"BenchmarkCount", BenchmarkCount},
		{"BenchmarkLoop", BenchmarkLoop},
		{"BenchmarkMetrics", BenchmarkMetrics},
		{"BenchmarkBytes", BenchmarkBytes},
		{"BenchmarkLog", BenchmarkLog},
		{"BenchmarkLongLog", BenchmarkLongLog},
		{"BenchmarkSub", BenchmarkSub},
		{"BenchmarkSkipped", BenchmarkSkipped},
		{"BenchmarkCleanup", BenchmarkCleanup},
		{"BenchmarkTimer", BenchmarkTimer},
		{"BenchmarkFail", BenchmarkFail},
		{"BenchmarkNotMatched", BenchmarkNotMatched},
	}, nil)
}
