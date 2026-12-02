package main

import (
	"errors"
	"fmt"
	"io/fs"
	"os"
)

func show(name string, grown bool) {
	b, err := os.ReadFile(name)
	sum := 0
	for _, c := range b {
		sum = sum*31 + int(c)
		sum %= 1000003
	}
	if err == nil && grown {
		// A buffer that grew has a capacity rounded to an allocation size class, which Eo leaves out.
		fmt.Println(name, len(b), cap(b) > len(b), sum)
	} else if err == nil {
		fmt.Println(name, len(b), cap(b), sum)
	} else {
		// The size of a directory, and so the capacity, depends on the file system.
		fmt.Println(name, len(b), b == nil, err)
		fmt.Printf("%T %v\n", err, errors.Is(err, fs.ErrNotExist))
	}
}

func main() {
	show("testdata/empty.txt", false)
	show("testdata/small.txt", false)
	show("testdata/511.txt", false)
	show("testdata/1000.txt", false)
	// A file whose size fstat reports as 0.
	show("/proc/sys/kernel/ostype", true)
	// Errors of open and of read.
	show("testdata/missing.txt", false)
	show("testdata", false)
	show("", false)
	// A name with a NUL byte fails to open, where C's open would read testdata/small.txt.
	b, err := os.ReadFile("testdata/small.txt\x00.bak")
	fmt.Printf("%d %v %q\n", len(b), b == nil, err.Error())
}
