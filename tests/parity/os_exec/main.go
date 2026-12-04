package main

import (
	"bytes"
	"errors"
	"fmt"
	"io"
	"os"
	"os/exec"
	"regexp"
	"strings"
)

// The names of temporary files hold random numbers, which are replaced.
var digits = regexp.MustCompile(`[0-9]+`)

func clean(s string) string {
	s = strings.ReplaceAll(s, os.TempDir()+"/", "$TMPDIR/")
	return digits.ReplaceAllString(s, "N")
}

func lookPath(file string) {
	p, err := exec.LookPath(file)
	fmt.Printf("LookPath(%q): %q %v %v %v\n", file, clean(p), err, errors.Is(err, exec.ErrNotFound), errors.Is(err, exec.ErrDot))
}

func report(name string, out []byte, err error) {
	fmt.Printf("%s: %q %v\n", name, out, err)
	if ee, ok := err.(*exec.ExitError); ok {
		fmt.Println("  exit:", ee.ExitCode(), ee.Exited(), ee.Success(), ee.String(), ee.Pid() > 0)
	}
	if err != nil {
		fmt.Printf("  %T %v\n", err, errors.Is(err, os.ErrPermission))
	}
}

// A writer that always fails.
type failWriter struct{}

func (failWriter) Write(p []byte) (int, error) {
	return 0, errors.New("write failed")
}

func mustTemp(pre, body string) string {
	f, err := os.CreateTemp("", pre)
	if err != nil {
		panic(err)
	}
	_, err = io.Copy(f, strings.NewReader(body))
	if err != nil {
		panic(err)
	}
	f.Close()
	return f.Name()
}

func main() {
	// LookPath and its errors.
	_, err := exec.LookPath("sh")
	fmt.Println("LookPath(sh):", err)
	lookPath("no-such-command-eo")
	lookPath("")
	lookPath(".")
	lookPath("./missing")
	lookPath("/")
	lookPath("testdata/plain.txt")
	lookPath("testdata/tool.sh")
	path := os.Getenv("PATH")
	os.Setenv("PATH", "testdata:/no/such/dir")
	lookPath("tool.sh")
	os.Setenv("PATH", "/no/such/dir::./testdata/../testdata")
	lookPath("tool.sh")
	os.Setenv("PATH", "/no/such/dir:/usr//bin/")
	lookPath("sh")
	os.Setenv("PATH", "")
	lookPath("sh")
	os.Setenv("PATH", path)

	// Command and String.
	c := exec.Command("no-such-command-eo", "a", "b")
	fmt.Println(c.String(), "|", c.Path, "|", c.Args, "|", c.Err)
	c = exec.Command("sh", "-c", "x")
	fmt.Println(strings.HasSuffix(c.String(), "/sh -c x"), c.Args, c.Err)
	c = exec.Command("testdata/tool.sh", "y")
	fmt.Println(c.String(), c.Path, c.Err)

	// CombinedOutput and the exit status.
	out, err := exec.Command("sh", "-c", "echo out; echo err >&2; echo out2; exit 3").CombinedOutput()
	report("exit 3", out, err)
	out, err = exec.Command("sh", "-c", "kill -9 $$").CombinedOutput()
	report("killed", out, err)
	out, err = exec.Command("sh", "-c", "kill -TERM $$").CombinedOutput()
	report("terminated", out, err)
	out, err = exec.Command("testdata/tool.sh", "a", "b c").CombinedOutput()
	report("tool", out, err)
	out, err = exec.Command("sh", "-c", "cat; echo done").CombinedOutput()
	report("stdin", out, err)
	out, err = exec.Command("no-such-command-eo").CombinedOutput()
	report("not found", out, err)
	fmt.Println("  ", out == nil, errors.Is(err, exec.ErrNotFound))
	out, err = exec.Command("").CombinedOutput()
	report("empty", out, err)
	out, err = exec.Command("./testdata/plain.txt").CombinedOutput()
	report("not executable", out, err)
	out, err = exec.Command("./testdata").CombinedOutput()
	report("directory", out, err)
	os.Setenv("EO_EXEC_TEST", "value")
	out, err = exec.Command("sh", "-c", "echo $EO_EXEC_TEST").CombinedOutput()
	report("environment", out, err)

	// Run with writers of each kind.
	c = exec.Command("sh", "-c", "echo to stdout; echo to stderr >&2")
	c.Stdout = os.Stdout
	fmt.Println("Run to os.Stdout:", c.Run(), c.ProcessState.String(), c.ProcessState.ExitCode())
	fmt.Println("again:", c.Run())
	c = exec.Command("sh", "-c", "echo out; echo err >&2")
	c.Stdout = os.Stdout
	c.Stderr = os.Stdout
	fmt.Println("both to os.Stdout:", c.Run())
	// The child's descriptors 1 and 2 swapped: its standard error is ours.
	c = exec.Command("sh", "-c", "echo swapped out; echo swapped err >&2")
	c.Stdout = os.Stderr
	c.Stderr = os.Stdout
	fmt.Println("swapped:", c.Run())
	// A failed copy is the error only when the child exits with status 0.
	c = exec.Command("sh", "-c", "echo x")
	c.Stdout = failWriter{}
	fmt.Println("copy failed:", c.Run())
	c = exec.Command("sh", "-c", "echo x; exit 2")
	c.Stdout = failWriter{}
	fmt.Println("copy failed, exit 2:", c.Run())
	var so strings.Builder
	var se bytes.Buffer
	c = exec.Command("sh", "-c", "head -c 300000 /dev/zero; head -c 200000 /dev/zero >&2; echo x >&2")
	c.Stdout = &so
	c.Stderr = &se
	fmt.Println("separate:", c.Run(), so.Len(), se.Len())
	var both bytes.Buffer
	c = exec.Command("sh", "-c", "echo 1; echo 2 >&2; echo 3")
	c.Stdout = &both
	c.Stderr = &both
	fmt.Printf("shared: %v %q\n", c.Run(), both.String())
	c = exec.Command("sh", "-c", "echo hidden; exit 1")
	err = c.Run()
	fmt.Println("discarded:", err, c.ProcessState.Success())
	c = exec.Command("true")
	c.Stdout = &both
	_, err = c.CombinedOutput()
	fmt.Println("Stdout set:", err)
	c = exec.Command("true")
	c.Stderr = &both
	_, err = c.CombinedOutput()
	fmt.Println("Stderr set:", err)
	var nilState *os.ProcessState
	fmt.Println("nil state:", nilState.String(), nilState.ExitCode())

	// Temporary files.
	tmp := os.TempDir()
	f, err := os.CreateTemp("", "base")
	fmt.Println("CreateTemp:", err, strings.HasPrefix(f.Name(), tmp+"/base"), clean(f.Name()))
	n, err := io.Copy(f, strings.NewReader("line 1\nline 2\n"))
	fmt.Println("Copy:", n, err)
	fmt.Println("Close:", f.Close())
	err = f.Close()
	fmt.Println("Close again:", clean(err.Error()), errors.Is(err, os.ErrClosed))
	_, err = f.Write([]byte("x"))
	fmt.Println("Write:", clean(err.Error()), errors.Is(err, os.ErrClosed))
	_, err = f.Read(make([]byte, 1))
	fmt.Println("Read:", clean(err.Error()), errors.Is(err, os.ErrClosed))
	b, err := os.ReadFile(f.Name())
	fmt.Printf("ReadFile: %q %v\n", b, err)
	fmt.Println("Remove:", os.Remove(f.Name()))
	err = os.Remove(f.Name())
	fmt.Println("Remove again:", clean(err.Error()), errors.Is(err, os.ErrNotExist))
	f, err = os.CreateTemp("testdata", "x*.txt")
	fmt.Println("pattern:", err, clean(f.Name()))
	f.Close()
	os.Remove(f.Name())
	f, err = os.CreateTemp("testdata", "a*b*.txt")
	fmt.Println("stars:", err, clean(f.Name()))
	f.Close()
	os.Remove(f.Name())
	f, err = os.CreateTemp("testdata/", "*")
	fmt.Println("star:", err, clean(f.Name()))
	f.Close()
	os.Remove(f.Name())
	_, err = os.CreateTemp("", "a/b")
	fmt.Printf("separator: %v %T\n", err, err)
	_, err = os.CreateTemp("/no/such/dir", "x")
	fmt.Println("missing dir:", clean(err.Error()), errors.Is(err, os.ErrNotExist))
	os.Setenv("TMPDIR", "testdata")
	fmt.Println("TempDir:", os.TempDir())
	f, err = os.CreateTemp("", "t")
	fmt.Println("TMPDIR:", err, clean(f.Name()))
	f.Close()
	os.Remove(f.Name())
	os.Unsetenv("TMPDIR")
	fmt.Println("TempDir:", os.TempDir())
	fmt.Println("Remove dir:", os.Remove("testdata"))
	fmt.Println("Remove under file:", os.Remove("main.go/x"))
	fmt.Println("Remove empty:", os.Remove(""))
	var nilFile *os.File
	fmt.Println("nil Close:", nilFile.Close())

	// raft's diffu.
	a, z := mustTemp("base", "a\nb\nc\n"), mustTemp("other", "a\nB\nc\n")
	out, err = exec.Command("diff", "-u", a, z).CombinedOutput()
	os.Remove(a)
	os.Remove(z)
	_, isExit := err.(*exec.ExitError)
	fmt.Println("diff:", err, isExit)
	for _, line := range strings.Split(string(out), "\n") {
		if strings.HasPrefix(line, "---") || strings.HasPrefix(line, "+++") {
			line = line[:3]
		}
		fmt.Println(" ", line)
	}
}
