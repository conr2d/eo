// Interface methods that implementations translate as coroutines: methods that lock a mutex or
// receive from a channel, with pointer and value receivers, called through the interface from
// goroutines; a promoted Lock in an interface beside a plain Unlock, held while a call through the
// interface waits for it; a panic inside a method that holds the mutex; conversions and type
// assertions between interfaces; and a call through a nil interface.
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

type Getter interface {
	Get(k string) (int, error)
}

type Locker interface {
	Lock()
	Unlock()
}

// lockedStore guards its map with a mutex, which its users can lock too.
type lockedStore struct {
	sync.Mutex
	m map[string]int
}

func (s *lockedStore) Get(k string) (int, error) {
	s.Lock()
	defer s.Unlock()
	if k == "boom" {
		panic("boom")
	}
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

// chanStore guards its map with a token in a channel. Its methods have value receivers.
type chanStore struct {
	tok chan struct{}
	m   map[string]int
}

func newChanStore() *chanStore {
	s := &chanStore{tok: make(chan struct{}, 1), m: map[string]int{}}
	s.tok <- struct{}{}
	return s
}

func (s chanStore) Get(k string) (int, error) {
	<-s.tok
	v, ok := s.m[k]
	s.tok <- struct{}{}
	if !ok {
		return 0, errors.New("missing " + k)
	}
	return v, nil
}

func (s chanStore) Put(k string, v int) {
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

// getRecover calls s.Get and recovers a panic from it.
func getRecover(s Getter, k string) {
	defer func() {
		fmt.Println("recovered:", recover())
	}()
	fmt.Println(s.Get(k))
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
	var l Locker = ls
	l.Lock()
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
	l.Unlock()
	<-done
	fmt.Println(ls.m["a1"])

	// A panic inside Get, which holds the mutex: its deferred Unlock runs, so the mutex is free.
	getRecover(stores[0], "boom")
	stores[0].Put("a2", 8)
	fmt.Println(ls.TryLock(), ls.m["a2"])
	ls.Unlock()

	// A value receiver through a value, conversions and type assertions between interfaces, and a
	// call through a nil interface.
	var vs Store = *newChanStore()
	vs.Put("v", 3)
	fmt.Println(vs.Get("v"))
	var g Getter = stores[1]
	getRecover(g, "b7")
	var x any = stores[1]
	if s, ok := x.(Store); ok {
		v, err := s.Get("b7")
		fmt.Println(v, err)
	}
	if _, ok := g.(Store); ok {
		fmt.Println("a Getter that is a Store")
	}
	_, isStore := any(42).(Store)
	_, isLocker := x.(Locker)
	fmt.Println(isStore, isLocker)
	var none Store
	callNil(none)
}
