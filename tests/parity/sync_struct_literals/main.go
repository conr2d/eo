// Literals &T{...} of structs that hold a sync.Mutex, embedded or as a field, or a sync.RWMutex:
// the literal's locks start unlocked, and goroutines then share the struct through its pointer.
package main

import (
	"fmt"
	"sync"
)

type counter struct {
	sync.Mutex
	n    int
	name string
}

type table struct {
	mu   sync.RWMutex
	rows map[string]int
}

type pair struct {
	a, b *counter
}

func main() {
	c := &counter{name: "c"}
	t := &table{rows: map[string]int{"a": 1}}
	p := &pair{a: &counter{name: "a"}, b: &counter{n: 10, name: "b"}}

	var wg sync.WaitGroup
	for i := 0; i < 4; i++ {
		wg.Add(1)
		go func() {
			defer wg.Done()
			for j := 0; j < 250; j++ {
				t.mu.RLock()
				v := t.rows["a"]
				t.mu.RUnlock()
				c.Lock()
				c.n += v
				c.Unlock()
				p.a.Lock()
				p.a.n++
				p.a.Unlock()
			}
		}()
	}
	wg.Wait()
	t.mu.Lock()
	t.rows["a"] = 2
	t.mu.Unlock()
	fmt.Println(c.name, c.n, t.rows, p.a.name, p.a.n, p.b.name, p.b.n)
	fmt.Println(c.TryLock(), c.TryLock(), t.mu.TryRLock(), t.mu.TryLock())
}
