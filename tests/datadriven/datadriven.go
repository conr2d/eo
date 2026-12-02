// Package datadriven reads the test files of github.com/cockroachdb/datadriven v1.0.2, whose format
// etcd raft's tests use. It keeps the parts of that package that read a file and parse its
// directives, without the testing.T that ties it to go test, so that a test program and its C++
// translation can run the same files and print what each directive gives.
package datadriven

import (
	"fmt"
	"os"
	"strconv"
	"strings"
	"unicode/utf8"
)

// TestData is a directive of a test file, as in datadriven.
type TestData struct {
	// Pos is the file name and line number of the directive.
	Pos string
	// Cmd is the name of the directive.
	Cmd string
	// CmdArgs are the arguments of the directive.
	CmdArgs []CmdArg
	// Input is the text between the directive and the separator, trimmed.
	Input string
	// Expected is the text after the separator.
	Expected string
}

// CmdArg is an argument of a directive: a key, and zero or more values.
type CmdArg struct {
	Key  string
	Vals []string
}

func (arg CmdArg) String() string {
	switch len(arg.Vals) {
	case 0:
		return arg.Key

	case 1:
		return fmt.Sprintf("%s=%s", arg.Key, arg.Vals[0])

	default:
		return fmt.Sprintf("%s=(%s)", arg.Key, strings.Join(arg.Vals, ", "))
	}
}

// Scan parses the i-th value of arg into dest, which is a *string, an *int, a *uint64, or a *bool,
// and panics if it cannot.
func (arg CmdArg) Scan(i int, dest any) {
	if err := arg.scanErr(i, dest); err != nil {
		panic(err.Error())
	}
}

func (arg CmdArg) scanErr(i int, dest any) error {
	if i < 0 || i >= len(arg.Vals) {
		return fmt.Errorf("cannot scan index %d of key %s", i, arg.Key)
	}
	val := arg.Vals[i]
	switch dest := dest.(type) {
	case *string:
		*dest = val
	case *int:
		n, err := strconv.ParseInt(val, 10, 64)
		if err != nil {
			return err
		}
		*dest = int(n)
	case *uint64:
		n, err := strconv.ParseUint(val, 10, 64)
		if err != nil {
			return err
		}
		*dest = n
	case *bool:
		b, err := strconv.ParseBool(val)
		if err != nil {
			return err
		}
		*dest = b
	default:
		return fmt.Errorf("unsupported type %T for destination #%d (might be easy to add it)", dest, i+1)
	}
	return nil
}

// ScanArgs scans the values of the argument key into dests, as datadriven's TestData.ScanArgs does,
// and panics where it calls t.Fatalf: when the argument is missing, when the number of values is not
// the number of destinations, or when a value cannot be scanned.
func (td *TestData) ScanArgs(key string, dests ...any) {
	var arg CmdArg
	for i := range td.CmdArgs {
		if td.CmdArgs[i].Key == key {
			arg = td.CmdArgs[i]
			break
		}
	}
	if arg.Key == "" {
		panic(fmt.Sprintf("%s: missing argument: %s", td.Pos, key))
	}
	if len(dests) != len(arg.Vals) {
		panic(fmt.Sprintf("%s: %s: got %d destinations, but %d values", td.Pos, arg.Key, len(dests), len(arg.Vals)))
	}

	for i := range dests {
		if err := arg.scanErr(i, dests[i]); err != nil {
			panic(fmt.Sprintf("%s: %s: failed to scan argument %d: %v", td.Pos, arg.Key, i, err))
		}
	}
}

// ParseLine parses a directive line into its name and arguments, as datadriven does.
func ParseLine(line string) (cmd string, cmdArgs []CmdArg, err error) {
	line = strings.TrimSpace(line)
	if line == "" {
		return "", nil, nil
	}
	origLine := line
	fail := func() (string, []CmdArg, error) {
		column := len(origLine) - len(line) + 1
		return "", nil, fmt.Errorf("cannot parse directive at column %d: %s", column, origLine)
	}

	// until removes the prefix of line up to the first of chars, and returns it.
	until := func(chars string) string {
		idx := strings.IndexAny(line, chars)
		if idx == -1 {
			idx = len(line)
		}
		res := line[:idx]
		line = line[idx:]
		return res
	}

	cmd = until(" ")
	if cmd == "" {
		return fail()
	}
	line = strings.TrimSpace(line)

	for line != "" {
		var arg CmdArg
		arg.Key = until(" =")
		if arg.Key == "" {
			return fail()
		}
		if line != "" && line[0] == '=' {
			// Skip the '='.
			line = line[1:]

			if line == "" || line[0] == ' ' {
				// Empty value.
				arg.Vals = []string{""}
			} else if line[0] != '(' {
				// Single value.
				val := until(" ")
				arg.Vals = []string{val}
			} else {
				// Skip the '('.
				pos := 1
				nestLevel := 1
				lastValStart := pos
				for nestLevel > 0 {
					if pos == len(line) {
						return fail()
					}
					r, runeSize := utf8.DecodeRuneInString(line[pos:])
					pos += runeSize
					switch r {
					case ',':
						if nestLevel == 1 {
							arg.Vals = append(arg.Vals, line[lastValStart:pos-1])
							// Skip any spaces after the comma.
							for pos < len(line) && line[pos] == ' ' {
								pos++
							}
							lastValStart = pos
						}
					case '(':
						nestLevel++
					case ')':
						nestLevel--
					}
				}
				arg.Vals = append(arg.Vals, line[lastValStart:pos-1])
				line = strings.TrimSpace(line[pos:])
			}
		}
		cmdArgs = append(cmdArgs, arg)
		line = strings.TrimSpace(line)
	}
	return cmd, cmdArgs, nil
}

// lineScanner yields the lines of a file, without their line terminators, and counts them.
type lineScanner struct {
	lines []string
	line  int
}

func newLineScanner(contents string) *lineScanner {
	lines := strings.Split(contents, "\n")
	if lines[len(lines)-1] == "" {
		lines = lines[:len(lines)-1]
	}
	for i, l := range lines {
		lines[i] = strings.TrimSuffix(l, "\r")
	}
	return &lineScanner{lines: lines}
}

func (l *lineScanner) Scan() bool {
	if l.line == len(l.lines) {
		return false
	}
	l.line++
	return true
}

func (l *lineScanner) Text() string {
	return l.lines[l.line-1]
}

// Parse returns the directives of a test file, as datadriven's testDataReader reads them. It
// panics on a directive that it cannot parse.
func Parse(sourceName, contents string) []*TestData {
	var all []*TestData
	scanner := newLineScanner(contents)
	for scanner.Scan() {
		d := &TestData{}
		line := scanner.Text()
		d.Pos = fmt.Sprintf("%s:%d", sourceName, scanner.line)

		line = strings.TrimSpace(line)
		if strings.HasPrefix(line, "#") {
			// Skip comment lines.
			continue
		}
		// Support wrapping directive lines using \, for example:
		//   build-scalar \
		//   vars(int)
		for strings.HasSuffix(line, `\`) && scanner.Scan() {
			nextLine := scanner.Text()
			line = strings.TrimSuffix(line, `\`) + " " + strings.TrimSpace(nextLine)
		}

		cmd, args, err := ParseLine(line)
		if err != nil {
			panic(fmt.Sprintf("%s: %v", d.Pos, err))
		}
		if cmd == "" {
			// Nothing to do here.
			continue
		}
		d.Cmd = cmd
		d.CmdArgs = args

		var buf strings.Builder
		var separator bool
		for scanner.Scan() {
			line := scanner.Text()
			if line == "----" {
				separator = true
				break
			}
			fmt.Fprintln(&buf, line)
		}
		d.Input = strings.TrimSpace(buf.String())
		if separator {
			d.Expected = readExpected(scanner)
		}
		all = append(all, d)
	}
	return all
}

// readExpected reads the expected output of a directive, after its separator. Output that has blank
// lines is between a second separator and a double one.
func readExpected(scanner *lineScanner) string {
	var buf strings.Builder
	var line string
	var allowBlankLines bool

	if scanner.Scan() {
		line = scanner.Text()
		if line == "----" {
			allowBlankLines = true
		}
	}

	if allowBlankLines {
		// Look for two successive lines of "----" before a blank line.
		for scanner.Scan() {
			line = scanner.Text()

			if line == "----" {
				if scanner.Scan() {
					line2 := scanner.Text()
					if line2 == "----" {
						// Read the following blank line.
						if scanner.Scan() && scanner.Text() != "" {
							panic("non-blank line after end of double ---- separator section")
						}
						break
					}

					fmt.Fprintln(&buf, line)
					fmt.Fprintln(&buf, line2)
					continue
				}
			}

			fmt.Fprintln(&buf, line)
		}
	} else {
		// Terminate on first blank line.
		for {
			if strings.TrimSpace(line) == "" {
				break
			}

			fmt.Fprintln(&buf, line)

			if !scanner.Scan() {
				break
			}

			line = scanner.Text()
		}
	}
	return buf.String()
}

// RunFile runs f on each directive of the file at path and prints, for each, its position, its
// directive line, and the output, which ends in a newline, as datadriven adds one. It also prints
// the position of each directive whose output is not the expected one, and returns how many there
// were.
func RunFile(path, sourceName string, f func(d *TestData) string) int {
	contents, err := os.ReadFile(path)
	if err != nil {
		panic(err.Error())
	}
	mismatches := 0
	for _, d := range Parse(sourceName, string(contents)) {
		actual := f(d)
		if !strings.HasSuffix(actual, "\n") {
			actual += "\n"
		}
		fmt.Printf("%s: %s", d.Pos, d.Cmd)
		for _, arg := range d.CmdArgs {
			fmt.Printf(" %s", arg)
		}
		fmt.Printf("\n%s", actual)
		if actual != d.Expected {
			mismatches++
			fmt.Printf("MISMATCH at %s, expected:\n%s", d.Pos, d.Expected)
		}
	}
	return mismatches
}
