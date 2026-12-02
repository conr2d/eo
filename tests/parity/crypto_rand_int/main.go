package main

import (
	"bytes"
	"crypto/rand"
	"fmt"
	"math/big"
)

func intOf(r []byte, max int64) {
	defer func() {
		if p := recover(); p != nil {
			fmt.Println("recovered:", p)
		}
	}()
	rd := bytes.NewReader(r)
	n, err := rand.Int(rd, big.NewInt(max))
	fmt.Println(n, err, rd.Len())
}

func main() {
	// Int reads the reader it is given, and rejects candidates that are not below max.
	intOf([]byte{0xff, 0x05}, 6)
	// The bits above max-1 in the first byte are cleared before the comparison.
	intOf([]byte{0x0d}, 6)
	intOf([]byte{0xfe, 0x2b}, 300)
	intOf([]byte{0x07, 0x06, 0x02}, 6)
	intOf([]byte{0x01, 0x2c, 0x01, 0x2b}, 300)
	intOf([]byte{0xff, 0xff}, 256)
	intOf([]byte{0x80}, 129)
	intOf([]byte{0x80, 0x00, 0x00, 0x7f}, 129)
	// A max of 1 reads nothing.
	intOf([]byte{0x01}, 1)
	// A short read returns nil and the error.
	intOf(nil, 6)
	intOf([]byte{0x01}, 300)
	// A max that is not positive panics.
	intOf(nil, 0)
	intOf(nil, -5)

	// The default reader gives values in range.
	max := new(big.Int).Lsh(big.NewInt(1), 130)
	max.Sub(max, big.NewInt(3))
	ok := true
	for i := 0; i < 200; i++ {
		n, err := rand.Int(rand.Reader, max)
		if err != nil || n.Sign() < 0 || n.Cmp(max) >= 0 {
			ok = false
		}
	}
	fmt.Println(ok)
}
