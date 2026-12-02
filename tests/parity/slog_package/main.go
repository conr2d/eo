// The tables of Go's log/slog tests (value_test.go, attr_test.go, level_test.go, record_test.go,
// handler_test.go, text_handler_test.go, json_handler_test.go, multi_handler_test.go,
// logger_test.go) and the cases of testing/slogtest, printed as data. Times are fixed, or removed
// with ReplaceAttr where a Logger takes time.Now.
package main

import (
	"bytes"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"log"
	"log/slog"
	"math"
	"strings"
	"sync"
	"time"
)

var testTime = time.Date(2000, 1, 2, 3, 4, 5, 0, time.UTC)

// for testing LogValuer
type replace struct {
	v slog.Value
}

func (r *replace) LogValue() slog.Value { return r.v }

type panickingLogValue struct{}

func (panickingLogValue) LogValue() slog.Value { panic("bad") }

type logValueName struct {
	first, last string
}

func (n logValueName) LogValue() slog.Value {
	return slog.GroupValue(
		slog.String("first", n.first),
		slog.String("last", n.last))
}

// for testing fmt.Sprint
type name struct {
	First, Last string
}

func (n name) String() string { return n.Last + ", " + n.First }

// for testing TextMarshaler
type text struct {
	s string
}

func (t text) String() string { return t.s } // should be ignored

func (t text) MarshalText() ([]byte, error) {
	if t.s == "" {
		return nil, errors.New("text: empty string")
	}
	return []byte(fmt.Sprintf("text{%q}", t.s)), nil
}

// for testing json.Marshaler
type jsonMarshaler struct {
	s string
}

func (j jsonMarshaler) String() string { return j.s } // should be ignored

func (j jsonMarshaler) MarshalJSON() ([]byte, error) {
	if j.s == "" {
		return nil, errors.New("json: empty string")
	}
	return []byte(fmt.Sprintf(`[%q]`, j.s)), nil
}

type jsonMarshalerError struct {
	jsonMarshaler
}

func (jsonMarshalerError) Error() string { return "oops" }

type pair struct {
	A, b int
}

type panicTextAndJsonMarshaler struct {
	msg any
}

func (p panicTextAndJsonMarshaler) MarshalText() ([]byte, error) {
	panic(p.msg)
}

func (p panicTextAndJsonMarshaler) MarshalJSON() ([]byte, error) {
	panic(p.msg)
}

type stringer struct {
	s string
}

func (s *stringer) String() string { return s.s }

// captureHandler keeps the last Record, the attributes of WithAttrs, and the groups of WithGroup.
type captureHandler struct {
	ctx    context.Context
	r      slog.Record
	attrs  []slog.Attr
	groups []string
}

func (h *captureHandler) Handle(ctx context.Context, r slog.Record) error {
	h.ctx = ctx
	h.r = r
	return nil
}

func (*captureHandler) Enabled(context.Context, slog.Level) bool { return true }

func (c *captureHandler) WithAttrs(as []slog.Attr) slog.Handler {
	c2 := &captureHandler{}
	c2.r = c.r
	c2.groups = c.groups
	c2.attrs = concat(c.attrs, as)
	return c2
}

func (c *captureHandler) WithGroup(name string) slog.Handler {
	c2 := &captureHandler{}
	c2.r = c.r
	c2.attrs = c.attrs
	c2.groups = append(c.groups[:len(c.groups):len(c.groups)], name)
	return c2
}

type wrappingHandler struct {
	h slog.Handler
}

func (h wrappingHandler) Enabled(ctx context.Context, level slog.Level) bool {
	return h.h.Enabled(ctx, level)
}
func (h wrappingHandler) WithGroup(name string) slog.Handler { return h.h.WithGroup(name) }
func (h wrappingHandler) WithAttrs(as []slog.Attr) slog.Handler {
	return h.h.WithAttrs(as)
}
func (h wrappingHandler) Handle(ctx context.Context, r slog.Record) error {
	return h.h.Handle(ctx, r)
}

// mockFailingHandler is a handler that always returns an error from its Handle method.
type mockFailingHandler struct {
	slog.Handler
	err error
}

func (h *mockFailingHandler) Handle(ctx context.Context, r slog.Record) error {
	_ = h.Handler.Handle(ctx, r)
	return h.err
}

func concat(s1, s2 []slog.Attr) []slog.Attr {
	s := make([]slog.Attr, len(s1)+len(s2))
	copy(s, s1)
	copy(s[len(s1):], s2)
	return s
}

func attrsSlice(r slog.Record) []slog.Attr {
	s := make([]slog.Attr, 0, r.NumAttrs())
	r.Attrs(func(a slog.Attr) bool { s = append(s, a); return true })
	return s
}

func attrsEqual(as1, as2 []slog.Attr) bool {
	if len(as1) != len(as2) {
		return false
	}
	for i := range as1 {
		if !as1[i].Equal(as2[i]) {
			return false
		}
	}
	return true
}

// panics runs f and returns the value it panics with, as a string, or "no panic".
func panics(f func()) (s string) {
	defer func() {
		if r := recover(); r != nil {
			s = fmt.Sprint(r)
		}
	}()
	f()
	return "no panic"
}

// removeKeys returns a function suitable for HandlerOptions.ReplaceAttr that removes all Attrs with
// the given keys.
func removeKeys(keys ...string) func([]string, slog.Attr) slog.Attr {
	return func(_ []string, a slog.Attr) slog.Attr {
		for _, k := range keys {
			if a.Key == k {
				return slog.Attr{}
			}
		}
		return a
	}
}

func upperCaseKey(_ []string, a slog.Attr) slog.Attr {
	a.Key = strings.ToUpper(a.Key)
	return a
}

func removeTime(_ []string, a slog.Attr) slog.Attr {
	if a.Key == slog.TimeKey {
		return slog.Attr{}
	}
	return a
}

func removeAll(_ []string, a slog.Attr) slog.Attr { return slog.Attr{} }

func kinds() {
	fmt.Println("-- kinds")
	for k := slog.KindAny; k <= slog.KindLogValuer+1; k++ {
		fmt.Println(int(k), k.String(), k)
	}
	fmt.Println(slog.Kind(-1))
}

func valueEqual() {
	fmt.Println("-- value equal")
	var x, y int
	vals := []slog.Value{
		{},
		slog.Int64Value(1),
		slog.Int64Value(2),
		slog.Float64Value(3.5),
		slog.Float64Value(3.7),
		slog.BoolValue(true),
		slog.BoolValue(false),
		slog.TimeValue(testTime),
		slog.TimeValue(time.Time{}),
		slog.TimeValue(time.Date(2001, 1, 2, 3, 4, 5, 0, time.UTC)),
		slog.TimeValue(time.Date(2300, 1, 1, 0, 0, 0, 0, time.UTC)),
		slog.TimeValue(time.Date(1715, 6, 13, 0, 25, 26, 290448384, time.UTC)),
		slog.AnyValue(&x),
		slog.AnyValue(&y),
		slog.GroupValue(slog.Bool("b", true), slog.Int("i", 3)),
		slog.GroupValue(slog.Bool("b", true), slog.Int("i", 4)),
		slog.GroupValue(slog.Bool("b", true), slog.Int("j", 4)),
		slog.DurationValue(3 * time.Second),
		slog.DurationValue(2 * time.Second),
		slog.StringValue("foo"),
		slog.StringValue("fuu"),
		slog.Float64Value(math.NaN()),
		slog.AnyValue(slog.KindBool),
		slog.Uint64Value(1),
	}
	for i, v1 := range vals {
		row := ""
		for j, v2 := range vals {
			got := v1.Equal(v2)
			if got != (i == j) {
				row += "x"
			} else {
				row += "."
			}
		}
		fmt.Println(i, v1.Kind(), row)
	}
	s := panics(func() { slog.AnyValue([]int{1}).Equal(slog.AnyValue([]int{1})) })
	fmt.Println("uncomparable:", s)
}

func valueString() {
	fmt.Println("-- value string")
	for _, v := range []slog.Value{
		slog.Int64Value(-3),
		slog.Uint64Value(1),
		slog.Float64Value(.15),
		slog.Float64Value(1e21),
		slog.Float64Value(math.Inf(-1)),
		slog.BoolValue(true),
		slog.StringValue("foo"),
		slog.TimeValue(testTime),
		slog.TimeValue(time.Date(2300, 1, 1, 0, 0, 0, 0, time.UTC)),
		slog.TimeValue(time.Time{}),
		slog.AnyValue(time.Duration(3 * time.Second)),
		slog.GroupValue(slog.Int("a", 1), slog.Bool("b", true)),
		slog.GroupValue(),
		slog.AnyValue(nil),
		slog.AnyValue([]string{"x", "y"}),
		slog.AnyValue(name{"Ren", "Hoek"}),
		slog.AnyValue(logValueName{"a", "b"}),
		slog.AnyValue(slog.LevelWarn),
		slog.AnyValue(slog.KindTime),
		{},
	} {
		fmt.Printf("%s %q\n", v.Kind(), v.String())
	}
}

type anyCase struct {
	in   any
	want slog.Value
}

func anyValue() {
	fmt.Println("-- any value")
	for _, test := range []anyCase{
		{1, slog.IntValue(1)},
		{1.5, slog.Float64Value(1.5)},
		{float32(2.5), slog.Float64Value(2.5)},
		{"s", slog.StringValue("s")},
		{true, slog.BoolValue(true)},
		{testTime, slog.TimeValue(testTime)},
		{time.Hour, slog.DurationValue(time.Hour)},
		{[]slog.Attr{slog.Int("i", 3)}, slog.GroupValue(slog.Int("i", 3))},
		{slog.IntValue(4), slog.IntValue(4)},
		{uint(2), slog.Uint64Value(2)},
		{uint8(3), slog.Uint64Value(3)},
		{uint16(4), slog.Uint64Value(4)},
		{uint32(5), slog.Uint64Value(5)},
		{uint64(6), slog.Uint64Value(6)},
		{uintptr(7), slog.Uint64Value(7)},
		{int8(8), slog.Int64Value(8)},
		{int16(9), slog.Int64Value(9)},
		{int32(10), slog.Int64Value(10)},
		{int64(11), slog.Int64Value(11)},
	} {
		got := slog.AnyValue(test.in)
		fmt.Println(got.Kind(), got.String(), got.Equal(test.want))
	}
}

func valueAny() {
	fmt.Println("-- value any")
	for _, want := range []any{
		nil,
		slog.LevelDebug + 100,
		time.UTC,
		slog.KindBool,
		[]slog.Attr{slog.Int("a", 1)},
		int64(2),
		uint64(3),
		true,
		time.Minute,
		time.Time{},
		3.14,
		"foo",
		name{"a", "b"},
	} {
		v := slog.AnyValue(want)
		got := v.Any()
		fmt.Printf("%s %v\n", v.Kind(), got)
	}
	fmt.Printf("%T %T %T\n", slog.AnyValue(slog.KindBool).Any(), slog.AnyValue(slog.LevelWarn).Any(), slog.AnyValue(time.UTC).Any())
}

func accessors() {
	fmt.Println("-- accessors")
	fmt.Println(slog.Int64Value(-5).Int64(), slog.Uint64Value(5).Uint64(), slog.Float64Value(2.5).Float64(), slog.BoolValue(true).Bool())
	fmt.Println(slog.DurationValue(time.Minute).Duration(), slog.TimeValue(testTime).Time())
	fmt.Println(panics(func() { slog.StringValue("x").Int64() }))
	fmt.Println(panics(func() { slog.IntValue(1).Uint64() }))
	fmt.Println(panics(func() { slog.IntValue(1).Bool() }))
	fmt.Println(panics(func() { slog.IntValue(1).Float64() }))
	fmt.Println(panics(func() { slog.IntValue(1).Duration() }))
	fmt.Println(panics(func() { slog.IntValue(1).Time() }))
	fmt.Println(panics(func() { slog.IntValue(1).Group() }))
	fmt.Println(panics(func() { slog.IntValue(1).LogValuer() }))
	fmt.Println(panics(func() { slog.New(nil) }))
}

func logValue() {
	fmt.Println("-- log value")
	r := &replace{slog.StringValue("replaced")}
	v := slog.AnyValue(r)
	fmt.Println(v.Kind(), v.LogValuer().LogValue().Any(), v.Resolve().Any(), v.Resolve().Kind())

	// Resolve max iteration.
	r.v = slog.AnyValue(r) // create a cycle
	got := slog.AnyValue(r).Resolve().Any()
	err, ok := got.(error)
	fmt.Println(ok, err)

	// Groups are not recursively resolved.
	c := slog.Any("c", &replace{slog.StringValue("d")})
	v = slog.AnyValue(&replace{slog.GroupValue(slog.Int("a", 1), slog.Group("b", c))})
	got2 := v.Resolve().Any().([]slog.Attr)
	fmt.Println(len(got2), got2[0], got2[1].Value.Group()[0].Value.Kind())

	// Panics in Resolve are caught and turn into errors.
	v = slog.AnyValue(panickingLogValue{})
	got = v.Resolve().Any()
	gotErr, ok := got.(error)
	fmt.Println(ok, strings.HasPrefix(gotErr.Error(), "LogValue panicked\n"))
}

func valueTime() {
	fmt.Println("-- value time")
	for _, tm := range []time.Time{
		{},
		time.Unix(0, 1e15).UTC(),
		time.Date(2300, 1, 1, 0, 0, 0, 0, time.UTC),
		time.Date(2000, 1, 2, 3, 4, 5, 6, time.FixedZone("X", 3600)),
	} {
		got := slog.TimeValue(tm).Time()
		fmt.Println(got, got.Equal(tm), got.Location() == tm.Location())
	}
}

func emptyGroup() {
	fmt.Println("-- empty group")
	g := slog.GroupValue(
		slog.Int("a", 1),
		slog.Group("g1", slog.Group("g2")),
		slog.Group("g3", slog.Group("g4", slog.Int("b", 2))))
	got := g.Group()
	fmt.Println(got, len(got), cap(got))
	fmt.Println(slog.GroupAttrs("x", slog.Int("a", 1), slog.GroupAttrs("y")))
	fmt.Println(slog.Group("args", "a", 1, "b", slog.Int("c", 2), 3, "d"))
}

func attrs() {
	fmt.Println("-- attrs")
	for _, a := range []slog.Attr{
		slog.String("s", "v"),
		slog.Int64("i64", -1),
		slog.Int("i", 2),
		slog.Uint64("u", 3),
		slog.Float64("f", 1.5),
		slog.Bool("b", false),
		slog.Time("t", testTime),
		slog.Duration("d", 90*time.Second),
		slog.Any("a", nil),
		{},
	} {
		fmt.Println(a.String(), a.Value.Kind(), a.Equal(slog.Attr{}), a.Equal(a))
	}
	fmt.Println(slog.Any("", nil).Equal(slog.Attr{}))
}

func levels() {
	fmt.Println("-- levels")
	for _, l := range []slog.Level{0, slog.LevelError, slog.LevelError + 2, slog.LevelError - 2, slog.LevelWarn,
		slog.LevelWarn - 1, slog.LevelInfo, slog.LevelInfo + 1, slog.LevelInfo - 3, slog.LevelDebug,
		slog.LevelDebug - 2, slog.LevelDebug - 100, slog.LevelError + 100} {
		fmt.Println(int(l), l.String(), l, l.Level())
	}

	want := slog.LevelWarn - 3
	data, err := want.MarshalJSON()
	fmt.Println(string(data), err)
	var got slog.Level
	err = got.UnmarshalJSON(data)
	fmt.Println(got, err)
	data, err = want.MarshalText()
	fmt.Println(string(data), err)
	err = got.UnmarshalText([]byte("ERROR-1"))
	fmt.Println(got, err)
	buf := make([]byte, 4, 16)
	data, err = want.AppendText(buf)
	fmt.Printf("%q %v\n", data, err)

	for _, in := range []string{"DEBUG", "INFO", "WARN", "ERROR", "debug", "iNfo", "INFO+87", "Error-18", "Error-8",
		"", "dbg", "INFO+", "INFO-", "ERROR+23x", "warn+1", "INFO+-1", "INFO++1", "x+1"} {
		var l slog.Level
		err := l.UnmarshalText([]byte(in))
		fmt.Printf("%q %d %v\n", in, int(l), err)
	}
	for _, in := range []string{`"WARN+2"`, `WARN`, `"\u0049NFO"`, `"bogus"`} {
		var l slog.Level
		err := l.UnmarshalJSON([]byte(in))
		fmt.Printf("%s %d %v\n", in, int(l), err)
	}

	b, err := json.Marshal(slog.LevelError + 3)
	fmt.Println(string(b), err)
	var lj slog.Level
	err = json.Unmarshal([]byte(`"debug-1"`), &lj)
	fmt.Println(lj, err)

	var lv slog.LevelVar
	fmt.Println(lv.Level(), lv.String())
	lv.Set(slog.LevelWarn)
	fmt.Println(lv.Level(), lv.String(), &lv)
	data, err = lv.MarshalText()
	fmt.Println(string(data), err)
	var lv2 slog.LevelVar
	err = lv2.UnmarshalText(data)
	fmt.Println(lv2.Level(), err)
	err = lv2.UnmarshalText([]byte("nope"))
	fmt.Println(lv2.Level(), err)
	data, err = lv.AppendText(buf)
	fmt.Printf("%q %v\n", data, err)
	lv.Set(slog.LevelError)
	fmt.Println(lv.String())
	lv.Set(slog.LevelWarn + 1)
	fmt.Println(lv.Level(), lv.String())
}

func records() {
	fmt.Println("-- records")
	as := []slog.Attr{slog.Int("k1", 1), slog.String("k2", "foo"), slog.Int("k3", 3),
		slog.Int64("k4", -1), slog.Float64("f", 3.1), slog.Uint64("u", 999)}
	r := slog.NewRecord(testTime, slog.LevelInfo, "", 0)
	r.AddAttrs(as...)
	fmt.Println(r.NumAttrs(), attrsSlice(r), attrsEqual(attrsSlice(r), as))
	for _, stop := range []int{2, 6} {
		var got []slog.Attr
		r.Attrs(func(a slog.Attr) bool {
			got = append(got, a)
			return len(got) < stop
		})
		fmt.Println(got)
	}
	fmt.Println(r.Source() == nil, r.Clone().NumAttrs())

	// Add
	for _, args := range [][]any{
		nil,
		{"a", 1},
		{"a", 1, "b", "two"},
		{"a"},
		{"a", 1, "b"},
		{"a", 1, 2, 3},
		{slog.Int("x", 1), "y", slog.Group("g"), slog.Group("h", "i", 2)},
		{"a", 1, "b", 2, "c", 3, "d", 4, "e", 5, "f", 6, "g", 7},
	} {
		r := slog.NewRecord(time.Time{}, 0, "", 0)
		r.Add(args...)
		fmt.Println(r.NumAttrs(), attrsSlice(r))
	}

	// AddAttrs omits empty groups.
	r2 := slog.NewRecord(time.Time{}, 0, "", 0)
	r2.AddAttrs(slog.Group("e1"), slog.Int("a", 1), slog.Group("e2"), slog.Int("b", 2), slog.Int("c", 3), slog.Int("d", 4),
		slog.Int("e", 5), slog.Group("e3"), slog.Int("f", 6))
	fmt.Println(r2.NumAttrs(), attrsSlice(r2))

	// Aliasing: Add sizes the array past the inline Attrs exactly, so a copy that shares it is
	// detected.
	r1 := slog.NewRecord(time.Time{}, 0, "", 0)
	r1.Add("k0", 0, "k1", 1, "k2", 2, "k3", 3, "k4", 4, "k5", 5, slog.Group("empty"))
	rc := r1
	r1AttrsBefore := attrsSlice(r1)
	r1.AddAttrs(slog.Int("p", 0))
	rc.AddAttrs(slog.Int("p", 1))
	fmt.Println(r1AttrsBefore)
	fmt.Println(attrsSlice(r1))
	fmt.Println(attrsSlice(rc))
	r1Attrs := attrsSlice(r1)
	rc = r1.Clone()
	rc.AddAttrs(slog.Int("p", 2))
	fmt.Println(attrsEqual(attrsSlice(r1), r1Attrs), attrsSlice(rc))

	// Five attributes fit inline, so copies share no array and both add without the !BUG.
	r3 := slog.NewRecord(time.Time{}, 0, "", 0)
	r3.Add("k0", 0, "k1", 1, "k2", 2, "k3", 3, "k4", 4, slog.Group("empty"))
	r4 := r3
	r3.AddAttrs(slog.Int("p", 3))
	r4.AddAttrs(slog.Int("p", 4))
	fmt.Println(attrsSlice(r3))
	fmt.Println(attrsSlice(r4))
}

type handlerCase struct {
	name      string
	replace   func([]string, slog.Attr) slog.Attr
	addSource bool
	with      func(slog.Handler) slog.Handler
	attrs     []slog.Attr
}

func withPre(h slog.Handler) slog.Handler {
	return h.WithAttrs([]slog.Attr{slog.Int("pre", 3), slog.String("x", "y")})
}

func withPreGroup(h slog.Handler) slog.Handler {
	return h.WithAttrs([]slog.Attr{slog.Int("pre", 3), slog.String("x", "y")}).WithGroup("s")
}

func withGroups(h slog.Handler) slog.Handler {
	return h.WithAttrs([]slog.Attr{slog.Int("p1", 1)}).
		WithGroup("s1").
		WithAttrs([]slog.Attr{slog.Int("p2", 2)}).
		WithGroup("s2").
		WithAttrs([]slog.Attr{slog.Int("p3", 3)})
}

func withTwoGroups(h slog.Handler) slog.Handler {
	return h.WithAttrs([]slog.Attr{slog.Int("p1", 1)}).WithGroup("s1").WithGroup("s2")
}

func withEmptyGroups(h slog.Handler) slog.Handler { return h.WithGroup("x").WithGroup("y") }

func withEmptyGroupAttrs(h slog.Handler) slog.Handler {
	return h.WithGroup("x").WithAttrs([]slog.Attr{slog.Group("g")}).WithGroup("y")
}

func withOneEmptyGroup(h slog.Handler) slog.Handler {
	return h.WithGroup("x").WithAttrs([]slog.Attr{slog.Int("a", 1)}).WithGroup("y")
}

func withGA(h slog.Handler) slog.Handler {
	return h.WithGroup("g").WithAttrs([]slog.Attr{slog.Int("a", 1)})
}

func withGAHB(h slog.Handler) slog.Handler {
	return h.WithGroup("g").WithAttrs([]slog.Attr{slog.Int("a", 1)}).WithGroup("h").WithAttrs([]slog.Attr{slog.Int("b", 2)})
}

func withGANHB(h slog.Handler) slog.Handler {
	return h.WithGroup("g").WithAttrs([]slog.Attr{slog.Int("a", 1)}).WithAttrs([]slog.Attr{slog.Int("n", 4)}).
		WithGroup("h").WithAttrs([]slog.Attr{slog.Int("b", 2)})
}

func withGXANHB(h slog.Handler) slog.Handler {
	return h.WithGroup("g").WithAttrs([]slog.Attr{slog.Int("x", 0)}).WithAttrs([]slog.Attr{slog.Int("a", 1)}).
		WithAttrs([]slog.Attr{slog.Int("n", 4)}).WithGroup("h").WithAttrs([]slog.Attr{slog.Int("b", 2)})
}

func withG(h slog.Handler) slog.Handler { return h.WithGroup("g") }

func withEmptyAttrs(h slog.Handler) slog.Handler {
	return h.WithAttrs(nil).WithAttrs([]slog.Attr{slog.Group("e")}).WithGroup("").WithAttrs([]slog.Attr{slog.Int("z", 9)})
}

func replaceGroupBuiltin(_ []string, a slog.Attr) slog.Attr {
	if a.Key == slog.TimeKey {
		return slog.Group(slog.TimeKey, "mins", 3, "secs", 2)
	}
	if a.Key == slog.LevelKey {
		return slog.Attr{}
	}
	return a
}

func replaceResolvedGroup(groups []string, a slog.Attr) slog.Attr {
	if a.Value.Kind() == slog.KindGroup {
		return slog.Attr{Key: "bad", Value: slog.IntValue(1)}
	}
	return removeKeys(slog.TimeKey, slog.LevelKey, slog.MessageKey)(groups, a)
}

func replaceWithLogValuer(groups []string, a slog.Attr) slog.Attr {
	if a.Key == "b" {
		return slog.Any("b", logValueName{"X", "Y"})
	}
	if a.Key == slog.MessageKey {
		return slog.Any(slog.MessageKey, &replace{slog.StringValue("resolved")})
	}
	return a
}

func replaceWithGroups(groups []string, a slog.Attr) slog.Attr {
	if len(groups) > 0 {
		a.Key = strings.Join(groups, "/") + ":" + a.Key
	}
	return a
}

func handlerCases() []handlerCase {
	attrs := []slog.Attr{slog.String("a", "one"), slog.Int("b", 2), slog.Any("", nil)}
	return []handlerCase{
		{name: "basic", attrs: attrs},
		{name: "empty key", attrs: append(attrs[:len(attrs):len(attrs)], slog.Any("", "v"))},
		{name: "cap keys", replace: upperCaseKey, attrs: attrs},
		{name: "remove all", replace: removeAll, attrs: attrs},
		{name: "preformatted", with: withPre, attrs: attrs},
		{name: "preformatted cap keys", replace: upperCaseKey, with: withPre, attrs: attrs},
		{name: "preformatted remove all", replace: removeAll, with: withPre, attrs: attrs},
		{name: "remove built-in", replace: removeKeys(slog.TimeKey, slog.LevelKey, slog.MessageKey), attrs: attrs},
		{name: "preformatted remove built-in", replace: removeKeys(slog.TimeKey, slog.LevelKey, slog.MessageKey), with: withPre, attrs: attrs},
		{name: "groups", replace: removeKeys(slog.TimeKey, slog.LevelKey), attrs: []slog.Attr{
			slog.Int("a", 1),
			slog.Group("g", slog.Int("b", 2), slog.Group("h", slog.Int("c", 3)), slog.Int("d", 4)),
			slog.Int("e", 5),
		}},
		{name: "empty group", replace: removeKeys(slog.TimeKey, slog.LevelKey), attrs: []slog.Attr{slog.Group("g"), slog.Group("h", slog.Int("a", 1))}},
		{name: "nested empty group", replace: removeKeys(slog.TimeKey, slog.LevelKey), attrs: []slog.Attr{
			slog.Group("g", slog.Group("h", slog.Group("i"), slog.Group("j"))),
		}},
		{name: "nested non-empty group", replace: removeKeys(slog.TimeKey, slog.LevelKey), attrs: []slog.Attr{
			slog.Group("g", slog.Group("h", slog.Group("i"), slog.Group("j", slog.Int("a", 1)))),
		}},
		{name: "escapes", replace: removeKeys(slog.TimeKey, slog.LevelKey), attrs: []slog.Attr{
			slog.String("a b", "x\t\n\000y"),
			slog.Group(" b.c=\"\\x2E\t", slog.String("d=e", "f.g\""), slog.Int("m.d", 1)),
		}},
		{name: "LogValuer", replace: removeKeys(slog.TimeKey, slog.LevelKey), attrs: []slog.Attr{
			slog.Int("a", 1), slog.Any("name", logValueName{"Ren", "Hoek"}), slog.Int("b", 2),
		}},
		{name: "resolve", attrs: []slog.Attr{
			slog.Any("", &replace{slog.Value{}}), slog.Any("name", logValueName{"Ren", "Hoek"}),
		}},
		{name: "with-group", replace: removeKeys(slog.TimeKey, slog.LevelKey), with: withPreGroup, attrs: attrs},
		{name: "preformatted with-groups", replace: removeKeys(slog.TimeKey, slog.LevelKey), with: withGroups, attrs: attrs},
		{name: "two with-groups", replace: removeKeys(slog.TimeKey, slog.LevelKey), with: withTwoGroups, attrs: attrs},
		{name: "empty with-groups", replace: removeKeys(slog.TimeKey, slog.LevelKey), with: withEmptyGroups},
		{name: "empty with-groups, no non-empty attrs", replace: removeKeys(slog.TimeKey, slog.LevelKey), with: withEmptyGroupAttrs},
		{name: "one empty with-group", replace: removeKeys(slog.TimeKey, slog.LevelKey), with: withOneEmptyGroup,
			attrs: []slog.Attr{slog.Group("g", slog.Group("h"))}},
		{name: "GroupValue as Attr value", replace: removeKeys(slog.TimeKey, slog.LevelKey),
			attrs: []slog.Attr{{Key: "v", Value: slog.AnyValue(slog.IntValue(3))}}},
		{name: "byte slice", replace: removeKeys(slog.TimeKey, slog.LevelKey), attrs: []slog.Attr{slog.Any("bs", []byte{1, 2, 3, 4})}},
		{name: "json.RawMessage", replace: removeKeys(slog.TimeKey, slog.LevelKey),
			attrs: []slog.Attr{slog.Any("bs", json.RawMessage([]byte("1234")))}},
		{name: "inline group", replace: removeKeys(slog.TimeKey, slog.LevelKey), attrs: []slog.Attr{
			slog.Int("a", 1), slog.Group("", slog.Int("b", 2), slog.Int("c", 3)), slog.Int("d", 4),
		}},
		{name: "unavailable source", replace: removeKeys(slog.LevelKey), addSource: true, attrs: attrs},
		{name: "replace built-in with group", replace: replaceGroupBuiltin},
		{name: "replace empty", replace: removeAll, attrs: []slog.Attr{slog.Group("g", slog.Int("a", 1))}},
		{name: "replace empty 1", with: withGA, replace: removeAll, attrs: []slog.Attr{slog.Group("h", slog.Int("b", 2))}},
		{name: "replace empty 2", with: withGAHB, replace: removeAll, attrs: []slog.Attr{slog.Group("i", slog.Int("c", 3))}},
		{name: "replace empty 3", with: withG, replace: removeAll, attrs: []slog.Attr{slog.Int("a", 1)}},
		{name: "replace empty inline", with: withGAHB, replace: removeAll, attrs: []slog.Attr{slog.Group("", slog.Int("c", 3))}},
		{name: "replace partial empty attrs 1", with: withGAHB, replace: removeKeys(slog.TimeKey, slog.LevelKey, slog.MessageKey, "a"),
			attrs: []slog.Attr{slog.Group("i", slog.Int("c", 3))}},
		{name: "replace partial empty attrs 2", with: withGANHB, replace: removeKeys(slog.TimeKey, slog.LevelKey, slog.MessageKey, "a", "b"),
			attrs: []slog.Attr{slog.Group("i", slog.Int("c", 3))}},
		{name: "replace partial empty attrs 3", with: withGXANHB, replace: removeKeys(slog.TimeKey, slog.LevelKey, slog.MessageKey, "a", "c"),
			attrs: []slog.Attr{slog.Group("i", slog.Int("c", 3))}},
		{name: "replace resolved group", replace: replaceResolvedGroup, attrs: []slog.Attr{slog.Any("name", logValueName{"Perry", "Platypus"})}},
		{name: "group and key (or both) needs quoting", replace: removeKeys(slog.TimeKey, slog.LevelKey), attrs: []slog.Attr{
			slog.Group("prefix", slog.String(" needs quoting ", "v"), slog.String("NotNeedsQuoting", "v")),
			slog.Group("prefix needs quoting", slog.String(" needs quoting ", "v"), slog.String("NotNeedsQuoting", "v")),
		}},
		{name: "group emptied by ReplaceAttr", replace: removeKeys(slog.TimeKey, "a"), attrs: []slog.Attr{
			slog.Group("g", slog.Int("a", 1)), slog.Int("b", 2), slog.Group("h", slog.Int("a", 1), slog.Int("c", 3)),
		}},
		{name: "replace with LogValuer", replace: replaceWithLogValuer, attrs: []slog.Attr{slog.Int("b", 1)}},
		{name: "replace sees groups", replace: replaceWithGroups, with: withGroups, attrs: []slog.Attr{
			slog.Group("g", slog.Int("x", 1), slog.Group("h", slog.Int("y", 2))), slog.Int("z", 3),
		}},
		{name: "empty WithAttrs", replace: removeKeys(slog.TimeKey), with: withEmptyAttrs, attrs: attrs},
	}
}

func handlers() {
	fmt.Println("-- handlers")
	for _, test := range handlerCases() {
		r := slog.NewRecord(testTime, slog.LevelInfo, "message", 0)
		r.AddAttrs(test.attrs...)
		var buf bytes.Buffer
		opts := slog.HandlerOptions{ReplaceAttr: test.replace, AddSource: test.addSource}
		for _, h := range []slog.Handler{slog.NewTextHandler(&buf, &opts), slog.NewJSONHandler(&buf, &opts)} {
			if test.with != nil {
				h = test.with(h)
			}
			buf.Reset()
			if err := h.Handle(nil, r); err != nil {
				fmt.Println(err)
			}
			fmt.Printf("%s: %s", test.name, buf.String())
		}
	}
}

func textHandler() {
	fmt.Println("-- text handler")
	var nilText *text
	for _, a := range []slog.Attr{
		slog.Int("a", 1),
		slog.String("x = y", `qu"o`),
		slog.Any("name", name{"Ren", "Hoek"}),
		slog.Any("x", &pair{A: 1, b: 2}),
		slog.Any("t", text{"abc"}),
		slog.Any("t", text{""}),
		slog.Any("t", nilText),
		slog.Any("a", nil),
		slog.Any("e", io.EOF),
		slog.Any("s", []string{"a b", "c"}),
		slog.Any("m", map[string]int{"z": 1, "a": 2}),
		slog.Any("l", slog.LevelWarn+1),
		slog.Any("k", slog.KindGroup),
		slog.Float64("f", 1e-7),
		slog.Float64("nan", math.NaN()),
		slog.Duration("d", 1500*time.Millisecond),
		slog.Time("t", time.Date(2000, 1, 2, 3, 4, 5, 123456789, time.FixedZone("", -7*3600))),
		slog.Time("t0", time.Time{}),
		slog.String("empty", ""),
		slog.String("utf8", "µåπ"),
		slog.String("bad", "badutf8\xF6"),
		slog.String("nbsp", "a\u00a0b"),
		slog.String("ctl", "\u0085"),
		slog.String("repl", "\ufffd"),
		slog.String("bs", `a\b`),
		slog.Any("bytes", []byte("a\"b")),
		slog.Any("rawjson", json.RawMessage(`{"a":1}`)),
	} {
		for _, opts := range []slog.HandlerOptions{{}, {ReplaceAttr: upperCaseKey}} {
			var buf bytes.Buffer
			h := slog.NewTextHandler(&buf, &opts)
			r := slog.NewRecord(testTime, slog.LevelInfo, "a message", 0)
			r.AddAttrs(a)
			if err := h.Handle(context.Background(), r); err != nil {
				fmt.Println(err)
			}
			fmt.Print(buf.String())
		}
	}

	var buf bytes.Buffer
	var h slog.Handler = slog.NewTextHandler(&buf, nil)
	h = h.WithAttrs([]slog.Attr{slog.Duration("dur", time.Minute), slog.Bool("b", true)})
	// Also test omitting time.
	r := slog.NewRecord(time.Time{}, 0 /* 0 Level is INFO */, "m", 0)
	r.AddAttrs(slog.Int("a", 1))
	h.Handle(context.Background(), r)
	fmt.Print(buf.String())

	for _, tm := range []time.Time{
		time.Date(2000, 1, 2, 3, 4, 5, 0, time.UTC),
		time.Date(2000, 1, 2, 3, 4, 5, 400, time.FixedZone("A", 5*3600+30*60)),
		time.Date(2000, 11, 12, 3, 4, 500, 5e7, time.UTC),
		time.Date(2000, 11, 12, 3, 4, 5, 999999999, time.UTC),
		time.Date(-1, 1, 1, 0, 0, 0, 0, time.UTC),
		time.Date(12345, 1, 1, 0, 0, 0, 0, time.UTC),
	} {
		buf.Reset()
		h := slog.NewTextHandler(&buf, nil)
		h.Handle(nil, slog.NewRecord(tm, slog.LevelDebug, "t", 0))
		fmt.Print(buf.String())
		buf.Reset()
		j := slog.NewJSONHandler(&buf, nil)
		j.Handle(nil, slog.NewRecord(tm, slog.LevelDebug, "t", 0))
		fmt.Print(buf.String())
	}
}

func jsonHandler() {
	fmt.Println("-- json handler")
	for _, opts := range []slog.HandlerOptions{{}, {ReplaceAttr: upperCaseKey}} {
		var buf bytes.Buffer
		h := slog.NewJSONHandler(&buf, &opts)
		r := slog.NewRecord(testTime, slog.LevelInfo, "m", 0)
		r.AddAttrs(slog.Int("a", 1), slog.Any("m", map[string]int{"b": 2}))
		h.Handle(context.Background(), r)
		fmt.Print(buf.String())
	}

	for _, value := range []any{
		"hello\r\n\t\a",
		`"[{escape}]"`,
		"<escapeHTML&>",
		"\u03B8\u2028\u2029\uFFFF\xF6",
		`-123`,
		int64(-9_200_123_456_789_123_456),
		uint64(9_200_123_456_789_123_456),
		-12.75,
		1.23e-9,
		1e21,
		1e20,
		0.000001,
		float32(0.1),
		false,
		time.Minute,
		testTime,
		jsonMarshaler{"xyz"},
		jsonMarshalerError{jsonMarshaler{"pqr"}},
		slog.LevelWarn,
		[]int{1, 2},
		map[string]any{"b": nil, "a": []byte("x")},
		pair{1, 2},
		math.NaN(),
		math.Inf(+1),
		math.Inf(-1),
		io.EOF,
		jsonMarshaler{""},
		&jsonMarshaler{"p"},
		(*jsonMarshaler)(nil),
		nil,
	} {
		var buf bytes.Buffer
		h := slog.NewJSONHandler(&buf, &slog.HandlerOptions{ReplaceAttr: removeKeys(slog.TimeKey, slog.LevelKey, slog.MessageKey)})
		r := slog.NewRecord(time.Time{}, slog.LevelInfo, "", 0)
		r.AddAttrs(slog.Any("v", value))
		h.Handle(nil, r)
		var want bytes.Buffer
		enc := json.NewEncoder(&want)
		enc.SetEscapeHTML(false)
		err := enc.Encode(value)
		fmt.Printf("%s %s %v\n", strings.TrimSuffix(buf.String(), "\n"), strings.TrimSuffix(want.String(), "\n"), err)
	}
}

func handlerEnabled() {
	fmt.Println("-- handler enabled")
	levelVar := func(l slog.Level) *slog.LevelVar {
		al := &slog.LevelVar{}
		al.Set(l)
		return al
	}
	for _, leveler := range []slog.Leveler{nil, slog.LevelWarn, &slog.LevelVar{}, levelVar(slog.LevelWarn), slog.LevelDebug, levelVar(slog.LevelDebug)} {
		h := slog.NewTextHandler(io.Discard, &slog.HandlerOptions{Level: leveler})
		j := slog.NewJSONHandler(io.Discard, &slog.HandlerOptions{Level: leveler})
		fmt.Println(h.Enabled(nil, slog.LevelInfo), j.Enabled(context.Background(), slog.LevelInfo), h.Enabled(nil, slog.LevelError))
	}
	lv := levelVar(slog.LevelError)
	h := slog.NewTextHandler(io.Discard, &slog.HandlerOptions{Level: lv})
	fmt.Println(h.Enabled(nil, slog.LevelWarn))
	lv.Set(slog.LevelWarn)
	fmt.Println(h.Enabled(nil, slog.LevelWarn))
	d := slog.DiscardHandler
	fmt.Println(d.Enabled(nil, slog.LevelError), d.Handle(nil, slog.Record{}), d.WithAttrs(nil) == d, d.WithGroup("g") == d)
	l := slog.New(slog.DiscardHandler)
	l.Info("msg", "a", 1, "b", 2)
	l.Log(nil, slog.LevelWarn+1, "w", slog.Int("a", 1), slog.String("b", "two"))
	l.LogAttrs(nil, slog.LevelInfo+1, "a b c", slog.Int("a", 1), slog.String("b", "two"))
}

type ga struct {
	groups string
	key    string
	val    string
}

var replaceAttrGroups []ga

func recordGroups(gs []string, a slog.Attr) slog.Attr {
	v := a.Value.String()
	if a.Key == slog.TimeKey {
		v = "<now>"
	}
	replaceAttrGroups = append(replaceAttrGroups, ga{strings.Join(gs, ","), a.Key, v})
	return a
}

func loggers() {
	fmt.Println("-- loggers")
	var buf bytes.Buffer
	l := slog.New(slog.NewTextHandler(&buf, &slog.HandlerOptions{ReplaceAttr: removeTime}))
	l.Info("msg", "a", 1, "b", 2)
	l.Debug("bg", slog.Int("a", 1), "b", 2)
	l.Warn("w", slog.Duration("dur", 3*time.Second))
	l.Error("bad", "a", 1)
	l.Log(nil, slog.LevelWarn+1, "w", slog.Int("a", 1), slog.String("b", "two"))
	l.LogAttrs(context.Background(), slog.LevelInfo+1, "a b c", slog.Int("a", 1), slog.String("b", "two"))
	l.Info("info", "a", []slog.Attr{slog.Int("i", 1)})
	l.Info("info", "a", slog.GroupValue(slog.Int("i", 1)))
	l.DebugContext(nil, "dc")
	l.InfoContext(nil, "ic", "k", "v")
	l.WarnContext(context.Background(), "wc")
	l.ErrorContext(nil, "ec", "err", io.EOF, "c", 3)
	args := []any{"err", io.EOF, "a"}
	l.Error("msg", args...)
	fmt.Print(buf.String())
	fmt.Println(l.Enabled(nil, slog.LevelDebug), l.Enabled(nil, slog.LevelInfo))

	// A second call to Logger.With does not corrupt the original.
	buf.Reset()
	logger := slog.New(slog.NewTextHandler(&buf, &slog.HandlerOptions{ReplaceAttr: removeTime})).With(
		slog.String("app", "playground"),
		slog.String("role", "tester"),
		slog.Int("data_version", 2),
	)
	appLogger := logger.With("type", "log") // this becomes type=met
	_ = logger.With("type", "metric")
	appLogger.Info("foo")
	logger.WithGroup("g").With("a", 1).WithGroup("h").Info("bar", "b", 2)
	logger.WithGroup("g").WithGroup("").Info("baz")
	fmt.Print(buf.String())

	// ReplaceAttr is called with the correct groups.
	h := slog.NewTextHandler(io.Discard, &slog.HandlerOptions{ReplaceAttr: recordGroups})
	slog.New(h).
		With(slog.Int("a", 1)).
		WithGroup("g1").
		With(slog.Int("b", 2)).
		WithGroup("g2").
		With(
			slog.Int("c", 3),
			slog.Group("g3", slog.Int("d", 4)),
			slog.Int("e", 5)).
		Info("m",
			slog.Int("f", 6),
			slog.Group("g4", slog.Int("h", 7)),
			slog.Int("i", 8))
	for _, g := range replaceAttrGroups {
		fmt.Printf("%q %q %q\n", g.groups, g.key, g.val)
	}

	// Attrs go to the handler.
	l1 := slog.New(&captureHandler{}).With("a", 1)
	l2 := slog.New(l1.Handler()).With("b", 2).WithGroup("G")
	l2.Info("m", "c", 3)
	ch := l2.Handler().(*captureHandler)
	// Go's Record.PC is the caller's program counter, which Eo does not have.
	fmt.Println(ch.attrs, attrsSlice(ch.r), ch.groups, ch.r.Message, ch.r.Level, ch.r.Time.IsZero())
	for _, lv := range []slog.Level{slog.LevelDebug, slog.LevelInfo, slog.LevelWarn, slog.LevelError} {
		ch.r = slog.Record{}
		l3 := slog.New(ch)
		switch lv {
		case slog.LevelDebug:
			l3.DebugContext(context.Background(), "msg")
		case slog.LevelInfo:
			l3.InfoContext(nil, "msg")
		case slog.LevelWarn:
			l3.WarnContext(nil, "msg")
		case slog.LevelError:
			l3.ErrorContext(nil, "msg")
		}
		fmt.Println(ch.r.Level, ch.ctx == context.Background())
	}

	// NewLogLogger
	buf.Reset()
	ll := slog.NewLogLogger(slog.NewTextHandler(&buf, &slog.HandlerOptions{ReplaceAttr: removeTime}), slog.LevelWarn)
	ll.Print("hello")
	ll.Printf("%d %s", 1, "two\n")
	ll.Println("x", 3)
	fmt.Print(buf.String())
	fmt.Println(ll.Prefix() == "", ll.Flags())

	// No-ops return the receiver.
	d := slog.Default()
	fmt.Println(d.With() == d, slog.With() == d, d.WithGroup("") == d)
}

func multiHandlers() {
	fmt.Println("-- multi handlers")
	var buf1, buf2 bytes.Buffer
	h1 := slog.NewTextHandler(&buf1, &slog.HandlerOptions{ReplaceAttr: removeTime})
	h2 := slog.NewJSONHandler(&buf2, &slog.HandlerOptions{ReplaceAttr: removeTime})
	multi := slog.NewMultiHandler(h1, h2)
	logger := slog.New(multi)
	logger.Info("hello world", "user", "test")
	logger.With("request_id", "123").Info("request processed")
	logger.WithGroup("req").Info("user login", "user_id", 42)
	fmt.Print(buf1.String(), buf2.String())

	h3 := slog.NewTextHandler(io.Discard, &slog.HandlerOptions{Level: slog.LevelError})
	h4 := slog.NewTextHandler(io.Discard, &slog.HandlerOptions{Level: slog.LevelInfo})
	m2 := slog.NewMultiHandler(h3, h4)
	fmt.Println(m2.Enabled(context.Background(), slog.LevelInfo), m2.Enabled(nil, slog.LevelError), m2.Enabled(nil, slog.LevelDebug))

	buf1.Reset()
	buf2.Reset()
	errFail := errors.New("mock failing")
	h5 := &mockFailingHandler{Handler: slog.NewJSONHandler(&buf2, nil), err: errFail}
	m3 := slog.NewMultiHandler(h5, h1, h5)
	err := m3.Handle(context.Background(), slog.NewRecord(testTime, slog.LevelInfo, "test message", 0))
	fmt.Println(errors.Is(err, errFail), err)
	fmt.Print(buf1.String(), buf2.String())

	empty := slog.NewMultiHandler()
	slog.New(empty).Info("nothing")
	fmt.Println(empty.Handle(context.Background(), slog.NewRecord(testTime, slog.LevelInfo, "test", 0)), empty.Enabled(nil, slog.LevelError))

	buf1.Reset()
	hs := []slog.Handler{h1}
	m4 := slog.NewMultiHandler(hs...)
	hs[0] = nil
	fmt.Println(m4.Handle(context.Background(), slog.NewRecord(testTime, slog.LevelInfo, "test message", 0)))
	fmt.Print(buf1.String())
}

func bridge() {
	fmt.Println("-- bridge")
	var logbuf, slogbuf bytes.Buffer
	orig := slog.Default()
	origWriter := log.Writer()
	origFlags := log.Flags()
	fmt.Println(origFlags, origWriter == io.Writer(nil))

	// The default slog.Logger's handler uses the log package's default output.
	log.SetOutput(&logbuf)
	log.SetFlags(0)
	slog.Info("msg", "a", 1)
	slog.Info("msg", "p", nil)
	var r *stringer
	slog.Info("msg", "r", r)
	slog.Warn("msg", "b", 2)
	slog.Error("msg", "err", io.EOF, "c", 3)
	slog.Debug("msg", "c", 3)
	slog.Log(nil, slog.LevelInfo+1, "log", "d", 4)
	slog.LogAttrs(nil, slog.LevelWarn-1, "logattrs", slog.Int("e", 5))
	slog.InfoContext(nil, "ic")
	slog.DebugContext(nil, "dc")
	slog.WarnContext(nil, "wc")
	slog.ErrorContext(nil, "ec")
	slog.With("w", 1).WithGroup("g").Info("with", "x", 2)
	log.SetPrefix("pfx: ")
	slog.Info("prefixed")
	log.SetFlags(log.Lmsgprefix)
	slog.Info("msgprefix")
	log.SetPrefix("")
	log.SetFlags(0)
	// Wrapping the default handler.
	logger := slog.New(wrappingHandler{slog.Default().Handler()})
	logger.Info("msg", "d", 4)
	fmt.Print(logbuf.String())
	logbuf.Reset()

	// The level of the bridge.
	for _, lv := range []slog.Level{slog.LevelDebug, slog.LevelInfo, slog.LevelWarn} {
		old := slog.SetLogLoggerLevel(lv)
		slog.Debug("a")
		slog.Info("a")
		fmt.Println(old)
	}
	slog.SetLogLoggerLevel(slog.LevelInfo)
	fmt.Print(logbuf.String())
	logbuf.Reset()

	// Panics in values.
	for _, in := range []any{
		(*panicTextAndJsonMarshaler)(nil),
		panicTextAndJsonMarshaler{io.ErrUnexpectedEOF},
		panicTextAndJsonMarshaler{"panicking"},
		panicTextAndJsonMarshaler{42},
	} {
		slog.Info("msg", "p", in)
	}
	fmt.Print(logbuf.String())
	logbuf.Reset()

	// Once slog.SetDefault is called, the direction is reversed: the default log.Logger's output goes
	// through the handler, and SetDefault clears the flags.
	log.SetFlags(log.Lmsgprefix)
	slog.SetDefault(slog.New(slog.NewTextHandler(&slogbuf, &slog.HandlerOptions{ReplaceAttr: removeTime})))
	fmt.Println(log.Flags(), slog.Default() != orig)
	log.Print("msg2")
	log.Printf("%s %d\n\n", "two newlines", 2)
	log.Println("ln", 3)
	log.Output(1, "output")
	slog.Info("direct", "a", 1)
	slog.SetLogLoggerLevel(slog.LevelError)
	log.Print("error")
	slog.SetLogLoggerLevel(slog.LevelInfo)
	fmt.Print(slogbuf.String())
	slogbuf.Reset()

	// Panics in values go through the JSON handler.
	slog.SetDefault(slog.New(slog.NewJSONHandler(&slogbuf, &slog.HandlerOptions{ReplaceAttr: removeTime})))
	for _, in := range []any{
		(*panicTextAndJsonMarshaler)(nil),
		panicTextAndJsonMarshaler{io.ErrUnexpectedEOF},
		panicTextAndJsonMarshaler{"panicking"},
		panicTextAndJsonMarshaler{42},
	} {
		slog.Info("msg", "p", in)
	}
	log.Print("via log")
	fmt.Print(slogbuf.String())
	slogbuf.Reset()

	// The default log.Logger always outputs at Info level.
	slog.SetDefault(slog.New(slog.NewTextHandler(&slogbuf, &slog.HandlerOptions{Level: slog.LevelWarn})))
	log.Print("should not appear")
	fmt.Printf("%q\n", slogbuf.String())

	// Setting the default to a Logger with the default handler does not redirect log again, and
	// does not deadlock.
	slog.SetDefault(orig)
	slog.SetDefault(slog.Default())
	log.SetOutput(&logbuf)
	log.SetFlags(0)
	slog.Info("A")
	log.Print("B")
	fmt.Print(logbuf.String())
	logbuf.Reset()

	// Setting log's output again breaks the connection.
	slog.SetDefault(slog.New(slog.NewTextHandler(&slogbuf, nil)))
	slogbuf.Reset()
	log.SetOutput(&logbuf)
	log.Print("msg3")
	fmt.Printf("%q %q\n", logbuf.String(), slogbuf.String())

	slog.SetDefault(orig)
	log.SetOutput(origWriter)
	log.SetFlags(origFlags)
}

func logPackage() {
	fmt.Println("-- log")
	var b bytes.Buffer
	l := log.New(&b, "Test:", 0)
	l.Println("hello", 23, "world")
	l.Printf("hello %d world", 23)
	l.Print("hello", 23, "world")
	l.Print("a", "b", 1, 2, "c")
	l.Print()
	l.Println()
	l.Printf("")
	l.Output(2, "out")
	l.SetFlags(log.Lmsgprefix)
	l.Print("msgprefix")
	l.SetPrefix("")
	l.Print("noprefix")
	fmt.Print(b.String())
	fmt.Println(l.Prefix() == "", l.Flags(), l.Writer() == &b)

	// Flags with a time: check the shape of the header.
	b.Reset()
	l2 := log.New(&b, "P ", log.Ldate|log.Ltime|log.Lmicroseconds|log.LUTC)
	l2.Print("timed")
	fmt.Println(shape(b.String()))
	b.Reset()
	l2.SetFlags(log.LstdFlags | log.Lmsgprefix)
	l2.Print("timed")
	fmt.Println(shape(b.String()))
	b.Reset()
	l2.SetFlags(log.Ltime)
	l2.Print("timed")
	fmt.Println(shape(b.String()))
	b.Reset()
	l2.SetFlags(log.Ldate)
	l2.Print("timed")
	fmt.Println(shape(b.String()))
	b.Reset()
	l2.SetFlags(log.Lmicroseconds | log.LUTC)
	l2.Print("timed")
	fmt.Println(shape(b.String()))

	// Panic, Panicf, and Panicln log, then panic with the message.
	b.Reset()
	l.SetFlags(0)
	l.SetPrefix("p:")
	fmt.Printf("%q\n", panics(func() { l.Panic("a", 1, 2, "b") }))
	fmt.Printf("%q\n", panics(func() { l.Panicf("%d-%d", 1, 2) }))
	fmt.Printf("%q\n", panics(func() { l.Panicln("x", 1) }))
	fmt.Print(b.String())

	// The package-level functions use the standard logger.
	b.Reset()
	std := log.Default()
	log.SetOutput(&b)
	log.SetFlags(0)
	log.SetPrefix("std ")
	log.Print("p", 1)
	log.Printf("%x", 255)
	log.Println("ln")
	log.Output(1, "output")
	fmt.Printf("%q\n", panics(func() { log.Panic("x") }))
	fmt.Printf("%q\n", panics(func() { log.Panicf("%v", true) }))
	fmt.Printf("%q\n", panics(func() { log.Panicln("y") }))
	fmt.Print(b.String())
	fmt.Println(log.Prefix(), log.Flags(), log.Writer() == &b, std == log.Default(), std.Prefix())
	log.SetPrefix("")

	// A Logger that writes to io.Discard formats nothing.
	l3 := log.New(io.Discard, "", 0)
	l3.Print(panicTextAndJsonMarshaler{"never"})
	fmt.Println(l3.Writer() == io.Discard)

	// A zero Logger has no writer until SetOutput.
	var l4 log.Logger
	l4.SetOutput(&b)
	b.Reset()
	l4.Print("zero logger")
	fmt.Print(b.String())
}

// shape replaces each digit with 9, so that a header with the time prints the same each run.
func shape(s string) string {
	out := []byte(s)
	for i := range out {
		if out[i] >= '0' && out[i] <= '9' {
			out[i] = '9'
		}
	}
	return string(out)
}

// check is one of testing/slogtest's checks: op is "has" for hasKey, "missing" for missingKey, and
// "attr" for hasAttr, applied inside the groups of group, as inGroup does.
type check struct {
	op    string
	group []string
	key   string
	want  any
}

func runCheck(m map[string]any, c check) string {
	for _, g := range c.group {
		v, ok := m[g]
		if !ok {
			return fmt.Sprintf("missing group %q", g)
		}
		gm, ok := v.(map[string]any)
		if !ok {
			return fmt.Sprintf("value for group %q is not map[string]any", g)
		}
		m = gm
	}
	v, ok := m[c.key]
	switch c.op {
	case "missing":
		if ok {
			return fmt.Sprintf("unexpected key %q", c.key)
		}
	case "has":
		if !ok {
			return fmt.Sprintf("missing key %q", c.key)
		}
	default:
		if !ok {
			return fmt.Sprintf("missing key %q", c.key)
		}
		if v != c.want {
			return fmt.Sprintf("%q: got %#v, want %#v", c.key, v, c.want)
		}
	}
	return ""
}

type slogtestCase struct {
	name   string
	f      func(*slog.Logger)
	mod    func(*slog.Record)
	checks []check
}

// slogtestWrapper is testing/slogtest's wrapper: it changes the Record before the Handler sees it.
type slogtestWrapper struct {
	slog.Handler
	mod func(*slog.Record)
}

func (h *slogtestWrapper) Handle(ctx context.Context, r slog.Record) error {
	h.mod(&r)
	return h.Handler.Handle(ctx, r)
}

var builtins = []check{{op: "has", key: slog.TimeKey}, {op: "has", key: slog.LevelKey}, {op: "attr", key: slog.MessageKey, want: "msg"}}

func slogtestCases() []slogtestCase {
	return []slogtestCase{
		{name: "built-ins", f: func(l *slog.Logger) { l.Info("message") },
			checks: []check{{op: "has", key: slog.TimeKey}, {op: "has", key: slog.LevelKey}, {op: "attr", key: slog.MessageKey, want: "message"}}},
		{name: "attrs", f: func(l *slog.Logger) { l.Info("message", "k", "v") },
			checks: []check{{op: "attr", key: "k", want: "v"}}},
		{name: "empty-attr", f: func(l *slog.Logger) { l.Info("msg", "a", "b", "", nil, "c", "d") },
			checks: []check{{op: "attr", key: "a", want: "b"}, {op: "missing", key: ""}, {op: "attr", key: "c", want: "d"}}},
		{name: "zero-time", f: func(l *slog.Logger) { l.Info("msg", "k", "v") },
			mod: func(r *slog.Record) { r.Time = time.Time{} }, checks: []check{{op: "missing", key: slog.TimeKey}}},
		{name: "WithAttrs", f: func(l *slog.Logger) {
			l2 := l.With("a", "b")
			l2.Info("msg", "k", "v")
		}, checks: []check{{op: "attr", key: "a", want: "b"}, {op: "attr", key: "k", want: "v"}}},
		{name: "groups", f: func(l *slog.Logger) {
			c := slog.String("c", "d")
			g := slog.Group("G", c)
			l.Info("msg", "a", "b", g, "e", "f")
		}, checks: []check{{op: "attr", key: "a", want: "b"}, {op: "attr", group: []string{"G"}, key: "c", want: "d"},
			{op: "attr", key: "e", want: "f"}}},
		{name: "empty-group", f: func(l *slog.Logger) {
			g := slog.Group("G")
			l.Info("msg", "a", "b", g, "e", "f")
		}, checks: []check{{op: "attr", key: "a", want: "b"}, {op: "missing", key: "G"}, {op: "attr", key: "e", want: "f"}}},
		{name: "inline-group", f: func(l *slog.Logger) {
			c := slog.String("c", "d")
			g := slog.Group("", c)
			l.Info("msg", "a", "b", g, "e", "f")
		}, checks: []check{{op: "attr", key: "a", want: "b"}, {op: "attr", key: "c", want: "d"}, {op: "attr", key: "e", want: "f"}}},
		{name: "WithGroup", f: func(l *slog.Logger) {
			l2 := l.WithGroup("G")
			l2.Info("msg", "a", "b")
		}, checks: append(builtins[:3:3], check{op: "missing", key: "a"}, check{op: "attr", group: []string{"G"}, key: "a", want: "b"})},
		{name: "multi-With", f: func(l *slog.Logger) {
			l2 := l.With("a", "b").WithGroup("G").With("c", "d").WithGroup("H")
			l2.Info("msg", "e", "f")
		}, checks: append(builtins[:3:3], check{op: "attr", key: "a", want: "b"}, check{op: "attr", group: []string{"G"}, key: "c", want: "d"},
			check{op: "attr", group: []string{"G", "H"}, key: "e", want: "f"})},
		{name: "empty-group-record", f: func(l *slog.Logger) {
			l2 := l.With("a", "b").WithGroup("G").With("c", "d").WithGroup("H")
			l2.Info("msg")
		}, checks: append(builtins[:3:3], check{op: "attr", key: "a", want: "b"}, check{op: "attr", group: []string{"G"}, key: "c", want: "d"},
			check{op: "missing", group: []string{"G"}, key: "H"})},
		{name: "nested-empty-group-record", f: func(l *slog.Logger) {
			l2 := l.With("a", "b").WithGroup("G").With("c", "d").WithGroup("H").WithGroup("I")
			l2.Info("msg")
		}, checks: append(builtins[:3:3], check{op: "attr", key: "a", want: "b"}, check{op: "attr", group: []string{"G"}, key: "c", want: "d"},
			check{op: "missing", group: []string{"G"}, key: "H"}, check{op: "missing", group: []string{"G"}, key: "I"})},
		{name: "resolve", f: func(l *slog.Logger) {
			v := slog.StringValue("replaced")
			l.Info("msg", "k", &replace{v})
		}, checks: []check{{op: "attr", key: "k", want: "replaced"}}},
		{name: "resolve-groups", f: func(l *slog.Logger) {
			a := slog.String("a", "v1")
			v := slog.StringValue("v2")
			b := slog.Any("b", &replace{v})
			g := slog.Group("G", a, b)
			l.Info("msg", g)
		}, checks: []check{{op: "attr", group: []string{"G"}, key: "a", want: "v1"}, {op: "attr", group: []string{"G"}, key: "b", want: "v2"}}},
		{name: "resolve-WithAttrs", f: func(l *slog.Logger) {
			v := slog.StringValue("replaced")
			l = l.With("k", &replace{v})
			l.Info("msg")
		}, checks: []check{{op: "attr", key: "k", want: "replaced"}}},
		{name: "resolve-WithAttrs-groups", f: func(l *slog.Logger) {
			a := slog.String("a", "v1")
			v := slog.StringValue("v2")
			b := slog.Any("b", &replace{v})
			g := slog.Group("G", a, b)
			l = l.With(g)
			l.Info("msg")
		}, checks: []check{{op: "attr", group: []string{"G"}, key: "a", want: "v1"}, {op: "attr", group: []string{"G"}, key: "b", want: "v2"}}},
		{name: "empty-PC", f: func(l *slog.Logger) { l.Info("message") },
			mod: func(r *slog.Record) { r.PC = 0 }, checks: []check{{op: "missing", key: slog.SourceKey}}},
	}
}

func slogtest() {
	fmt.Println("-- slogtest")
	var buf bytes.Buffer
	for _, c := range slogtestCases() {
		buf.Reset()
		var h slog.Handler = slog.NewJSONHandler(&buf, nil)
		if c.mod != nil {
			h = &slogtestWrapper{h, c.mod}
		}
		l := slog.New(h)
		c.f(l)
		var m map[string]any
		if err := json.Unmarshal(buf.Bytes(), &m); err != nil {
			fmt.Println(c.name, err)
			continue
		}
		failed := 0
		for _, ck := range c.checks {
			if s := runCheck(m, ck); s != "" {
				fmt.Println(c.name, s)
				failed++
			}
		}
		delete(m, slog.TimeKey)
		fmt.Println(c.name, failed, m)
	}
}

func concurrentWrites() {
	fmt.Println("-- concurrent writes")
	count := 500
	for _, json := range []bool{false, true} {
		var buf bytes.Buffer
		var h slog.Handler
		if json {
			h = slog.NewJSONHandler(&buf, nil)
		} else {
			h = slog.NewTextHandler(&buf, nil)
		}
		sub1 := h.WithAttrs([]slog.Attr{slog.Bool("sub1", true)})
		sub2 := h.WithAttrs([]slog.Attr{slog.Bool("sub2", true)})
		var wg sync.WaitGroup
		for i := 0; i < count; i++ {
			sub1Record := slog.NewRecord(time.Time{}, slog.LevelInfo, "hello from sub1", 0)
			sub1Record.AddAttrs(slog.Int("i", i))
			sub2Record := slog.NewRecord(time.Time{}, slog.LevelInfo, "hello from sub2", 0)
			sub2Record.AddAttrs(slog.Int("i", i))
			wg.Add(1)
			go func() {
				defer wg.Done()
				sub1.Handle(nil, sub1Record)
				sub2.Handle(nil, sub2Record)
			}()
		}
		wg.Wait()
		s := buf.String()
		fmt.Println(json, strings.Count(s, "hello from sub1"), strings.Count(s, "hello from sub2"), strings.Count(s, "\n"))
	}
}

func main() {
	kinds()
	valueEqual()
	valueString()
	anyValue()
	valueAny()
	accessors()
	logValue()
	valueTime()
	emptyGroup()
	attrs()
	levels()
	records()
	handlers()
	textHandler()
	jsonHandler()
	handlerEnabled()
	loggers()
	multiHandlers()
	bridge()
	logPackage()
	slogtest()
	concurrentWrites()
}
