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

func BenchmarkPlain(b *testing.B) {
	fmt.Println("plain N", b.N)
	b.ReportMetric(0, "ns/op")
	b.ReportMetric(1.5, "x/op")
}

func BenchmarkLog(b *testing.B) {
	b.Log("log at N", b.N)
	b.ReportMetric(0, "ns/op")
}

func BenchmarkNested(b *testing.B) {
	b.Log("parent log")
	b.Run("inner", func(b *testing.B) {
		b.Run("leaf", func(b *testing.B) {
			b.Log("leaf log", b.N)
			b.ReportMetric(0, "ns/op")
		})
	})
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

func BenchmarkMem(b *testing.B) {
	b.ReportMetric(0, "ns/op")
	b.ReportMetric(3, "allocs/op")
	b.ReportMetric(48, "B/op")
}

func TestOne(t *testing.T) {
	t.Log("test log")
}

func main() {
	os.Args = append(os.Args, "-test.v", "-test.bench=./[a-z]", "-test.benchtime=2x", "-test.benchmem", "-test.count=2")
	testing.Main(matchString, []testing.InternalTest{
		{"TestOne", TestOne},
	}, []testing.InternalBenchmark{
		{"BenchmarkPlain", BenchmarkPlain},
		{"BenchmarkLog", BenchmarkLog},
		{"BenchmarkNested", BenchmarkNested},
		{"BenchmarkSkipped", BenchmarkSkipped},
		{"BenchmarkMem", BenchmarkMem},
	}, nil)
}
