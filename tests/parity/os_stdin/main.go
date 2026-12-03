package main

import (
	"bufio"
	"errors"
	"fmt"
	"io"
	"io/fs"
	"os"
	"strings"
)

func main() {
	fmt.Println(os.Stdin.Name())
	// A read of nothing reads nothing.
	n, err := os.Stdin.Read(nil)
	fmt.Println(n, err)
	// os.Stdin is not buffered, so the scanner below reads on from the fifth byte.
	buf := make([]byte, 4)
	n, err = io.ReadFull(os.Stdin, buf)
	fmt.Printf("%d %v %q\n", n, err, buf[:n])
	sc := bufio.NewScanner(os.Stdin)
	// A small buffer, which grows for the long line.
	sc.Buffer(make([]byte, 16), 1<<20)
	for sc.Scan() {
		f := strings.Fields(sc.Text())
		fmt.Println(len(f), f)
	}
	fmt.Println(sc.Err())
	// At the end of the input.
	n, err = os.Stdin.Read(buf)
	fmt.Println(n, err, err == io.EOF)
	var none *os.File
	_, err = none.Read(buf)
	fmt.Println(err, errors.Is(err, os.ErrInvalid))
	// The input is a file open only for reading, so even an empty write fails.
	n, err = os.Stdin.Write(nil)
	fmt.Println(n, err)
	n, err = os.Stdin.Write([]byte("x"))
	var pe *fs.PathError
	ok := errors.As(err, &pe)
	fmt.Println(n, err, ok, pe.Op, pe.Path)
	// The output is a pipe open only for writing.
	n, err = os.Stdout.Read(buf)
	ok = errors.As(err, &pe)
	fmt.Println(n, err, ok, pe.Op, pe.Path)
	r := io.Reader(os.Stdin)
	_, isWriter := r.(io.Writer)
	fmt.Println(isWriter)
}
