// Random records through TextHandler and JSONHandler: keys and values of every Kind, strings that
// need quoting or are not valid UTF-8, nested and empty groups, WithAttrs and WithGroup chains,
// ReplaceAttr variants, and levels. The first records print in full, and the rest are hashed.
package main

import (
	"bytes"
	"errors"
	"fmt"
	"log/slog"
	"math"
	"strings"
	"time"
)

var seed uint64 = 1

const rounds = 6000

const printed = 300

func next() uint64 {
	seed = seed*6364136223846793005 + 1442695040888963407
	return seed
}

func pick(m int) int {
	return int((next() >> 32) % uint64(m))
}

var pieces = []string{"", "a", "key", "b c", "=", "\"", "\\", "\t", "\n", "\x00", "\x1f", "\x7f", "\xff", "\xc3",
	"é", "µåπ", " ", "\u0085", " ", " ", "�", "￿", "😀", ".", "{", "}", "<&>", "x=y", "-",
	"0", "1.5", "true", "null", " "}

func randString() string {
	n := pick(4)
	s := ""
	for i := 0; i < n; i++ {
		s += pieces[pick(len(pieces))]
	}
	return s
}

var floats = []float64{0, 1, -2.5, 1e21, 1e20, 1e-7, 0.000001, 123.456, 1.0 / 3, 5e-324, math.MaxFloat64}

var zones = []*time.Location{time.UTC, time.FixedZone("A", 3600), time.FixedZone("", -5*3600-30*60), time.FixedZone("Z", 0)}

func randTime() time.Time {
	switch pick(4) {
	case 0:
		return time.Time{}
	case 1:
		return time.Unix(int64(pick(2000000000)), int64(pick(1000000000))).In(zones[pick(len(zones))])
	case 2:
		return time.Date(2000+pick(400), time.Month(1+pick(12)), 1+pick(28), pick(24), pick(60), pick(60), pick(1000)*1000000, zones[pick(len(zones))])
	default:
		return time.Date(1500+pick(9000), time.January, 1, 0, 0, 0, pick(1000000000), time.UTC)
	}
}

type logValueName struct {
	first, last string
}

func (n logValueName) LogValue() slog.Value {
	a := slog.String("first", n.first)
	b := slog.String("last", n.last)
	return slog.GroupValue(a, b)
}

type replace struct {
	S string
	N int
}

func (r *replace) LogValue() slog.Value {
	if r.N%2 == 0 {
		return slog.IntValue(r.N)
	}
	return slog.AnyValue(logValueName{r.S, r.S})
}

type text struct {
	s string
}

func (t text) MarshalText() ([]byte, error) {
	if t.s == "" {
		return nil, errors.New("empty text")
	}
	return []byte("<" + t.s + ">"), nil
}

type pair struct {
	A int
	B string
}

func randAny(depth int) any {
	switch pick(18) {
	case 0:
		return randString()
	case 1:
		return int64(next()) >> uint(pick(64))
	case 2:
		return next() >> uint(pick(64))
	case 3:
		f := floats[pick(len(floats))]
		if pick(2) == 0 {
			f = -f
		}
		return f
	case 4:
		return pick(2) == 0
	case 5:
		return time.Duration(int64(next()) >> uint(pick(64)))
	case 6:
		return randTime()
	case 7:
		return randAttrs(depth + 1)
	case 8:
		return logValueName{randString(), randString()}
	case 9:
		return &replace{randString(), pick(10)}
	case 10:
		return []byte(randString())
	case 11:
		return errors.New(randString())
	case 12:
		return nil
	case 13:
		return slog.Level(pick(30) - 15)
	case 14:
		return pair{pick(100), randString()}
	case 15:
		return []int{pick(10), pick(10)}
	case 16:
		return map[string]int{randString(): pick(10), randString(): pick(10)}
	default:
		return text{randString()}
	}
}

func randValue(depth int) slog.Value {
	switch pick(4) {
	case 0:
		v := randAny(depth)
		return slog.AnyValue(v)
	case 1:
		as := randAttrs(depth + 1)
		return slog.GroupValue(as...)
	case 2:
		return slog.Float64Value(math.NaN())
	default:
		s := randString()
		return slog.StringValue(s)
	}
}

func randAttr(depth int) slog.Attr {
	key := randString()
	if depth < 3 && pick(5) == 0 {
		v := randValue(depth)
		return slog.Attr{Key: key, Value: v}
	}
	v := randAny(depth)
	return slog.Any(key, v)
}

func randAttrs(depth int) []slog.Attr {
	if depth >= 3 {
		return nil
	}
	n := pick(4)
	var as []slog.Attr
	for i := 0; i < n; i++ {
		a := randAttr(depth)
		as = append(as, a)
	}
	return as
}

func upperCaseKey(_ []string, a slog.Attr) slog.Attr {
	a.Key = strings.ToUpper(a.Key)
	return a
}

func dropShort(_ []string, a slog.Attr) slog.Attr {
	if len(a.Key) == 1 || a.Key == slog.TimeKey {
		return slog.Attr{}
	}
	return a
}

func groupPath(groups []string, a slog.Attr) slog.Attr {
	a.Key = strings.Join(groups, "/") + "|" + a.Key
	if a.Value.Kind() == slog.KindTime {
		return slog.String(a.Key, a.Value.Time().Format(time.RFC3339))
	}
	return a
}

func toLogValuer(_ []string, a slog.Attr) slog.Attr {
	if a.Value.Kind() == slog.KindBool {
		return slog.Any(a.Key, logValueName{"t", a.Key})
	}
	if a.Value.Kind() == slog.KindString {
		if n := len(a.Value.String()); n > 3 {
			return slog.Group(a.Key, "len", n)
		}
	}
	return a
}

var replacers = []func([]string, slog.Attr) slog.Attr{nil, upperCaseKey, dropShort, groupPath, toLogValuer}

var levels = []slog.Level{slog.LevelDebug, slog.LevelInfo, slog.LevelWarn, slog.LevelError, slog.LevelInfo + 2,
	slog.LevelDebug - 3, slog.LevelError + 7}

func randArgs() []any {
	n := pick(8)
	var args []any
	for i := 0; i < n; i++ {
		switch pick(3) {
		case 0:
			a := randAttr(1)
			args = append(args, a)
		case 1:
			v := randAny(1)
			args = append(args, v)
		default:
			args = append(args, randString())
		}
	}
	return args
}

// fnv is FNV-1a over the bytes of s.
func fnv(h uint64, s string) uint64 {
	for i := 0; i < len(s); i++ {
		h ^= uint64(s[i])
		h *= 1099511628211
	}
	return h
}

func main() {
	var buf bytes.Buffer
	hash := uint64(14695981039346656037)
	for round := 0; round < rounds; round++ {
		opts := slog.HandlerOptions{ReplaceAttr: replacers[pick(len(replacers))]}
		if pick(4) == 0 {
			opts.Level = levels[pick(len(levels))]
		}
		var h slog.Handler
		if pick(2) == 0 {
			h = slog.NewTextHandler(&buf, &opts)
		} else {
			h = slog.NewJSONHandler(&buf, &opts)
		}
		ops := pick(4)
		for i := 0; i < ops; i++ {
			if pick(2) == 0 {
				as := randAttrs(0)
				h = h.WithAttrs(as)
			} else {
				h = h.WithGroup(randString())
			}
		}
		level := levels[pick(len(levels))]
		msg := randString()
		r := slog.NewRecord(randTime(), level, msg, 0)
		if pick(2) == 0 {
			as := randAttrs(0)
			r.AddAttrs(as...)
			as = randAttrs(0)
			r.AddAttrs(as...)
		} else {
			args := randArgs()
			r.Add(args...)
		}
		buf.Reset()
		enabled := h.Enabled(nil, level)
		if enabled {
			if err := h.Handle(nil, r); err != nil {
				fmt.Println("error:", err)
			}
		}
		out := buf.String()
		if round < printed {
			fmt.Printf("%d %t %q\n", round, enabled, out)
			var as []slog.Attr
			r.Attrs(func(a slog.Attr) bool {
				as = append(as, a)
				return true
			})
			g := slog.GroupValue(as...)
			fmt.Printf("  %d %q\n", r.NumAttrs(), g.String())
		}
		hash = fnv(hash, out)
		if (round+1)%1000 == 0 {
			fmt.Printf("hash %d %016x\n", round+1, hash)
		}
	}
}
