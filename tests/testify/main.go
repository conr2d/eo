// Command testify runs tests that call the assertions of testify's assert and require packages that
// raft's tests call, passing and failing, with go test's -test.v output. normalize.cmake rewrites the
// source positions and the error traces, which the translation does not have.
package main

import (
	"errors"
	"fmt"
	"os"
	"regexp"
	"testing"

	"github.com/stretchr/testify/assert"
	"github.com/stretchr/testify/require"
)

type entry struct {
	Term  uint64
	Index uint64
	Data  []byte
}

var errBase = errors.New("base")

func matchString(pat, str string) (bool, error) {
	re, err := regexp.Compile(pat)
	if err != nil {
		return false, err
	}
	return re.MatchString(str), nil
}

func TestPassing(t *testing.T) {
	fmt.Println(assert.Equal(t, 1, 1))
	fmt.Println(assert.Equal(t, []byte(nil), []byte(nil)))
	fmt.Println(assert.Equal(t, []byte{1, 2}, []byte{1, 2}))
	fmt.Println(assert.Equal(t, entry{Term: 1, Index: 2, Data: []byte("x")}, entry{Term: 1, Index: 2, Data: []byte("x")}))
	fmt.Println(assert.Equal(t, &entry{Term: 3}, &entry{Term: 3}))
	fmt.Println(assert.Equal(t, []*entry{{Index: 1}, {Index: 2}}, []*entry{{Index: 1}, {Index: 2}}))
	fmt.Println(assert.Equal(t, map[uint64]bool{1: true}, map[uint64]bool{1: true}))
	fmt.Println(assert.NotEqual(t, uint64(1), 1))
	fmt.Println(assert.NotEqual(t, entry{Term: 1}, entry{Term: 2}))
	fmt.Println(assert.True(t, true), assert.False(t, false))
	fmt.Println(assert.Len(t, []int{1, 2, 3}, 3), assert.Len(t, "ab", 2), assert.Len(t, map[int]int{1: 1}, 1))
	fmt.Println(assert.Empty(t, nil), assert.Empty(t, []int{}), assert.Empty(t, 0), assert.Empty(t, ""), assert.Empty(t, entry{}))
	var nilEntry *entry
	fmt.Println(assert.Empty(t, nilEntry), assert.Empty(t, &entry{}))
	fmt.Println(assert.NotEmpty(t, []int{1}), assert.NotEmpty(t, &entry{Term: 1}))
	fmt.Println(assert.Zero(t, 0), assert.Zero(t, entry{}), assert.Zero(t, nil), assert.NotZero(t, uint64(5)))
	fmt.Println(assert.Nil(t, nil), assert.Nil(t, nilEntry), assert.Nil(t, []byte(nil)), assert.NotNil(t, &entry{}))
	fmt.Println(assert.NoError(t, nil), assert.Error(t, errBase))
	fmt.Println(assert.ErrorIs(t, fmt.Errorf("wrapped: %w", errBase), errBase))
	fmt.Println(assert.LessOrEqual(t, 0.25, 0.3), assert.LessOrEqual(t, 2, 2), assert.GreaterOrEqual(t, uint64(3), uint64(2)))
	fmt.Println(assert.Panics(t, func() { panic("x") }))
	require.Equal(t, 1, 1)
	require.NotEqual(t, 1, 2)
	require.NoError(t, nil)
	require.Len(t, []int{1}, 1)
	require.True(t, true)
	require.False(t, false)
	require.Zero(t, 0)
	require.Empty(t, []int{})
	require.NotEmpty(t, []int{1})
	require.Nil(t, nil)
	require.Panics(t, func() { panic("y") })
	require.ErrorIs(t, errBase, errBase)
	fmt.Println("passing done")
}

func TestFailing(t *testing.T) {
	t.Run("Equal", func(t *testing.T) {
		fmt.Println(assert.Equal(t, 1, 2))
		fmt.Println(assert.Equal(t, uint(1), 1, "with %s", "args"))
		fmt.Println(assert.Equal(t, 1.5, 2.5, "one message"))
		fmt.Println(assert.NotEqual(t, 3, 3))
	})
	t.Run("Bool", func(t *testing.T) {
		fmt.Println(assert.True(t, false), assert.False(t, true, 42))
	})
	t.Run("Len", func(t *testing.T) {
		fmt.Println(assert.Len(t, []int{1, 2}, 3), assert.Len(t, 5, 1))
	})
	t.Run("Empty", func(t *testing.T) {
		fmt.Println(assert.Empty(t, []int{1}), assert.NotEmpty(t, 0), assert.Zero(t, 7), assert.NotZero(t, 0))
	})
	t.Run("Nil", func(t *testing.T) {
		fmt.Println(assert.Nil(t, 5), assert.NotNil(t, nil))
	})
	t.Run("Errors", func(t *testing.T) {
		fmt.Println(assert.NoError(t, errBase), assert.Error(t, nil))
		fmt.Println(assert.ErrorIs(t, fmt.Errorf("wrapped: %w", errors.New("other")), errBase))
		fmt.Println(assert.ErrorIs(t, nil, errBase))
	})
	t.Run("Compare", func(t *testing.T) {
		fmt.Println(assert.LessOrEqual(t, 0.5, 0.3), assert.LessOrEqual(t, 1, uint64(2)), assert.GreaterOrEqual(t, "a", "b"))
	})
	t.Run("Panics", func(t *testing.T) {
		fmt.Println(assert.Panics(t, nil) || true)
	})
	t.Run("require", func(t *testing.T) {
		defer fmt.Println("deferred in require")
		require.Equal(t, 1, 2, "stops here")
		fmt.Println("unreachable")
	})
	t.Run("require Len", func(t *testing.T) {
		require.Len(t, []int{}, 1)
		fmt.Println("unreachable")
	})
	t.Run("require NoError", func(t *testing.T) {
		require.NoError(t, errBase)
		fmt.Println("unreachable")
	})
}

func main() {
	os.Args = append(os.Args, "-test.v")
	testing.Main(matchString, []testing.InternalTest{
		{"TestPassing", TestPassing},
		{"TestFailing", TestFailing},
	}, nil, nil)
}
