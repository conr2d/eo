// A math/rand Rand with a seeded source gives Go's sequence: rngSource and each method of Rand.
package main

import (
	"fmt"
	"math/rand"
)

// counter is a Source without Uint64, so Rand builds a Uint64 from two Int63 calls.
type counter struct {
	n int64
}

func (c *counter) Int63() int64 {
	c.n += 0x123456789
	return c.n & (1<<63 - 1)
}

func (c *counter) Seed(seed int64) {
	c.n = seed
}

func main() {
	for _, seed := range []int64{1, 0, -7, 42, 1 << 40, -1 << 62} {
		r := rand.New(rand.NewSource(seed))
		fmt.Println(seed, r.Int63(), r.Uint32(), r.Uint64(), r.Int31(), r.Int())
		fmt.Println(r.Int63n(1<<20), r.Int63n(1000000007), r.Int31n(64), r.Int31n(1000), r.Intn(10), r.Intn(1<<40))
		fmt.Println(r.Float64(), r.Float32(), r.Perm(10))
		b := make([]byte, 5)
		n, err := r.Read(b)
		fmt.Println(n, err, b)
		n, err = r.Read(b[:3])
		fmt.Println(n, err, b)
	}

	r := rand.New(rand.NewSource(3))
	first := r.Int63()
	r.Seed(3)
	fmt.Println(first == r.Int63())

	// Seed drops the bytes that Read kept from its last Int63.
	b := make([]byte, 2)
	r.Read(b)
	r.Seed(4)
	r.Read(b)
	fmt.Println(b)

	// Bounds that reject about half of the values, and the bound where Intn moves to Int63n.
	for i := 0; i < 20; i++ {
		fmt.Println(r.Int31n(1<<30+1), r.Int63n(1<<62+1), r.Intn(1<<31-1), r.Intn(1<<31))
	}

	s := rand.NewSource(9)
	_, ok := s.(rand.Source64)
	fmt.Println(ok, s.Int63())

	c := rand.New(&counter{})
	fmt.Println(c.Int63(), c.Uint64(), c.Intn(100))
	c.Seed(5)
	fmt.Println(c.Int63())

	sum := 0
	r = rand.New(rand.NewSource(11))
	for i := 0; i < 100000; i++ {
		sum += r.Intn(1000)
	}
	fmt.Println(sum)

	for _, f := range []func(){
		func() { r.Intn(0) },
		func() { r.Int63n(-1) },
		func() { r.Int31n(0) },
	} {
		func() {
			defer func() {
				fmt.Println("recovered:", recover())
			}()
			f()
		}()
	}
}
