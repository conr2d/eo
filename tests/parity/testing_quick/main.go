// testing/quick: arbitrary values from a seeded Rand, Generator types, Check and CheckEqual with
// their errors, Config's options, and setup errors.
package main

import (
	"errors"
	"fmt"
	"math/rand"
	"reflect"
	"testing/quick"
)

type Point struct {
	X int8
	Y uint16
	Z bool
}

type Inner struct {
	B     bool
	F     float64
	Small float32
}

type Outer struct {
	In   Inner
	M    map[uint8]int
	L    []uint32
	A    [3]int16
	Name []int32
}

// evens is a Generator: a short slice of even numbers.
type evens []int

func (evens) Generate(r *rand.Rand, size int) reflect.Value {
	n := r.Intn(5) + size%3
	s := make([]int, n)
	for i := range s {
		s[i] = 2 * r.Intn(100)
	}
	return reflect.ValueOf(s)
}

// id is a Generator through its pointer type.
type id struct {
	N int
}

func (*id) Generate(r *rand.Rand, _ int) reflect.Value {
	return reflect.ValueOf(&id{N: r.Intn(10)})
}

func seeded(seed int64) *quick.Config {
	return &quick.Config{MaxCount: 20, Rand: rand.New(rand.NewSource(seed))}
}

func main() {
	r := rand.New(rand.NewSource(7))
	for _, t := range []reflect.Type{
		reflect.TypeFor[bool](),
		reflect.TypeFor[int](),
		reflect.TypeFor[uint8](),
		reflect.TypeFor[float32](),
		reflect.TypeFor[string](),
		reflect.TypeFor[[]int16](),
		reflect.TypeFor[map[int8]bool](),
		reflect.TypeFor[*uint](),
		reflect.TypeFor[[4]int](),
		reflect.TypeFor[map[int8][]uint8](),
		reflect.TypeFor[[][]int8](),
		reflect.TypeFor[[2][]bool](),
		reflect.TypeFor[Point](),
		reflect.TypeFor[Outer](),
		reflect.TypeFor[evens](),
		reflect.TypeFor[*id](),
		reflect.TypeFor[chan int](),
	} {
		v, ok := quick.Value(t, r)
		if !ok {
			fmt.Println(t, "no value")
			continue
		}
		if v.Kind() == reflect.String {
			fmt.Println(t, []rune(v.String()))
			continue
		}
		if v.Kind() == reflect.Pointer && !v.IsNil() && v.Elem().Kind() != reflect.Struct {
			fmt.Printf("%v &%#v\n", t, v.Elem().Interface())
			continue
		}
		fmt.Printf("%v %#v\n", t, v.Interface())
	}

	fmt.Println(quick.Check(func(e evens) bool {
		for _, x := range e {
			if x%2 != 0 {
				return false
			}
		}
		return true
	}, seeded(1)))

	err := quick.Check(func(x uint8, p *id) bool {
		return int(x)%7 != 3 || p == nil
	}, seeded(2))
	fmt.Println(err)
	var cErr *quick.CheckError
	if errors.As(err, &cErr) {
		fmt.Println(cErr.Count, len(cErr.In))
	}

	fmt.Println(quick.CheckEqual(func(a, b int16) int32 { return int32(a) + int32(b) },
		func(a, b int16) int32 { return int32(b) + int32(a) }, seeded(3)))

	err = quick.CheckEqual(func(e evens) (int, error) { return len(e), nil },
		func(e evens) (int, error) { return len(e) % 3, nil }, seeded(4))
	fmt.Println(err)
	if eqErr, ok := err.(*quick.CheckEqualError); ok {
		fmt.Println(eqErr.Count, eqErr.In[0], eqErr.Out1, eqErr.Out2)
		fmt.Println(eqErr.In[0].([]int))
	}

	calls := 0
	cfg := &quick.Config{
		MaxCountScale: 0.5,
		Values: func(args []reflect.Value, r *rand.Rand) {
			calls++
			args[0] = reflect.ValueOf(calls)
		},
	}
	fmt.Println(quick.Check(func(n int) bool { return n > 0 }, cfg), calls)

	calls = 0
	fmt.Println(quick.Check(func(b bool) bool { calls++; return true }, nil), calls)

	fmt.Println(quick.Check(func(int) int { return 0 }, nil))
	fmt.Println(quick.Check(func(int) (bool, error) { return true, nil }, nil))
	fmt.Println(quick.CheckEqual(func(int) int { return 0 }, func(int8) int { return 0 }, nil))
	fmt.Println(quick.Check(func(c chan int) bool { return true }, nil))
	var setup quick.SetupError
	fmt.Println(errors.As(quick.Check(func() {}, nil), &setup), setup)
}
