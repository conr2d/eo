// Interface methods that implementations translate as coroutines: methods that lock a mutex or
// receive from a channel, called through the interface from goroutines, a caller that holds the
// mutex while a call through the interface waits for it, a type assertion to the interface, and a
// call through a nil interface.
package main

import (
	"errors"
	"fmt"
	"sync"
	"time"
)

type Store interface {
	Get(k string) (int, error)
	Put(k string, v int)
}

// lockedStore guards its map with a mutex, which its users can lock too.
type lockedStore struct {
	sync.Mutex
	m map[string]int
}

func (s *lockedStore) Get(k string) (int, error) {
	s.Lock()
	defer s.Unlock()
	v, ok := s.m[k]
	if !ok {
		return 0, errors.New("missing " + k)
	}
	return v, nil
}

func (s *lockedStore) Put(k string, v int) {
	s.Lock()
	s.m[k] = v
	s.Unlock()
}

// chanStore guards its map with a token in a channel.
type chanStore struct {
	tok chan struct{}
	m   map[string]int
}

func newChanStore() *chanStore {
	s := &chanStore{tok: make(chan struct{}, 1), m: map[string]int{}}
	s.tok <- struct{}{}
	return s
}

func (s *chanStore) Get(k string) (int, error) {
	<-s.tok
	v, ok := s.m[k]
	s.tok <- struct{}{}
	if !ok {
		return 0, errors.New("missing " + k)
	}
	return v, nil
}

func (s *chanStore) Put(k string, v int) {
	<-s.tok
	s.m[k] = v
	s.tok <- struct{}{}
}

func fill(s Store, prefix string, n int, wg *sync.WaitGroup) {
	defer wg.Done()
	for i := 0; i < n; i++ {
		s.Put(fmt.Sprint(prefix, i), i)
	}
}

func sum(s Store, prefix string, n int) int {
	t := 0
	for i := 0; i < n; i++ {
		v, err := s.Get(fmt.Sprint(prefix, i))
		if err != nil {
			fmt.Println(err)
			continue
		}
		t += v
	}
	return t
}

// callNil calls a method through s, which is nil, and recovers the panic.
func callNil(s Store) {
	defer func() {
		fmt.Println("recovered:", recover())
	}()
	s.Put("z", 1)
}

func main() {
	locked := new(lockedStore)
	locked.m = map[string]int{}
	stores := []Store{locked, newChanStore()}
	for _, s := range stores {
		var wg sync.WaitGroup
		for _, p := range []string{"a", "b", "c"} {
			wg.Add(1)
			go fill(s, p, 100, &wg)
		}
		wg.Wait()
		total := sum(s, "a", 100) + sum(s, "b", 100) + sum(s, "c", 100)
		fmt.Printf("%T %d %d\n", s, total, sum(s, "d", 1))
	}

	// The caller holds the mutex, so a call through the interface waits for it.
	ls := stores[0].(*lockedStore)
	ls.Lock()
	started := make(chan struct{})
	done := make(chan struct{})
	go func() {
		started <- struct{}{}
		stores[0].Put("a1", 7)
		done <- struct{}{}
	}()
	<-started
	time.Sleep(10 * time.Millisecond)
	ls.m["a1"] = 42
	ls.Unlock()
	<-done
	fmt.Println(ls.m["a1"])

	// A type assertion to the interface, and a call through a nil interface.
	var x any = stores[1]
	if s, ok := x.(Store); ok {
		v, err := s.Get("b7")
		fmt.Println(v, err)
	}
	var none Store
	callNil(none)
}
