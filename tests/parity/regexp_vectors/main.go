package main

import (
	_ "embed"
	"fmt"
	"regexp"
	"regexp/syntax"
	"strconv"
	"strings"
	"unicode/utf8"
)

// Go 1.26's regexp test vectors, driven as regexp/exec_test.go drives them: RE2's search and
// exhaustive logs (TestRE2Search, TestRE2Exhaustive) and Glenn Fowler's POSIX tests (TestFowler).
// The files in testdata are copied from Go's src/regexp/testdata; re2-exhaustive-sample.txt holds
// every stanza of re2-exhaustive.txt with all of its strings and every 128th regexp with its results.
// The program prints what the regexp package computes and whether it agrees with the files.

//go:embed testdata/re2-search.txt
var re2Search string

//go:embed testdata/re2-exhaustive-sample.txt
var re2Exhaustive string

//go:embed testdata/basic.dat
var basicDat string

//go:embed testdata/nullsubexpr.dat
var nullsubexprDat string

//go:embed testdata/repetition.dat
var repetitionDat string

// lines splits a file into lines as bufio.Scanner with ScanLines does: without the newline and a
// carriage return before it, and without an empty last line.
func lines(data string) []string {
	out := strings.Split(data, "\n")
	if len(out) > 0 && out[len(out)-1] == "" {
		out = out[:len(out)-1]
	}
	for i, line := range out {
		if len(line) > 0 && line[len(line)-1] == '\r' {
			out[i] = line[:len(line)-1]
		}
	}
	return out
}

// An FNV-1a hash of everything a run computes.
type digest struct {
	h uint64
}

func (d *digest) add(s string) {
	for i := 0; i < len(s); i++ {
		d.h ^= uint64(s[i])
		d.h *= 1099511628211
	}
	d.h ^= 0xff
	d.h *= 1099511628211
}

// formatResult writes a match as the RE2 logs do: - for no match, and otherwise its pairs separated
// by spaces, with - for an unmatched pair.
func formatResult(m []int) string {
	if m == nil {
		return "-"
	}
	var b strings.Builder
	for i := 0; i+1 < len(m); i += 2 {
		if i > 0 {
			b.WriteByte(' ')
		}
		if m[i] < 0 {
			b.WriteByte('-')
			continue
		}
		b.WriteString(strconv.Itoa(m[i]))
		b.WriteByte('-')
		b.WriteString(strconv.Itoa(m[i+1]))
	}
	return b.String()
}

func isSingleBytes(s string) bool {
	for _, c := range s {
		if c >= utf8.RuneSelf {
			return false
		}
	}
	return true
}

func tryCompile(s string) (re *regexp.Regexp, err error) {
	// Protect against panic during Compile.
	defer func() {
		if r := recover(); r != nil {
			err = fmt.Errorf("panic: %v", r)
		}
	}()
	return regexp.Compile(s)
}

func longest(re *regexp.Regexp) *regexp.Regexp {
	l := re.Copy()
	l.Longest()
	return l
}

// printStanza prints the counts and the digest so far after each stanza of a run that is not
// verbose.
func printStanza(file string, stanza, ncase, nfail, nskip int, h uint64, verbose bool) {
	if !verbose && stanza > 0 {
		fmt.Printf("%s stanza %d: cases %d fail %d skip %d digest %016x\n", file, stanza, ncase, nfail, nskip, h)
	}
}

// testRE2 runs the four searches of exec_test.go's run and match tables: full, partial, full
// longest, and partial longest. A verbose run prints each result line, and the other prints a digest
// per stanza.
func testRE2(file string, data string, verbose bool) {
	var (
		str       []string
		input     []string
		inStrings bool
		re        *regexp.Regexp
		refull    *regexp.Regexp
		relong    *regexp.Regexp
		refullong *regexp.Regexp
		nfail     int
		ncase     int
		nskip     int
		stanza    int
		d         digest
	)
	for i, line := range lines(data) {
		lineno := i + 1
		switch {
		case line == "":
			fmt.Printf("%s:%d: unexpected blank line\n", file, lineno)
			return
		case line[0] == '#':
			continue
		case 'A' <= line[0] && line[0] <= 'Z':
			// Test name.
			if verbose {
				fmt.Println(line)
			}
			continue
		case line == "strings":
			printStanza(file, stanza, ncase, nfail, nskip, d.h, verbose)
			stanza++
			str = str[:0]
			inStrings = true
		case line == "regexps":
			inStrings = false
		case line[0] == '"':
			q, err := strconv.Unquote(line)
			if err != nil {
				fmt.Printf("%s:%d: unquote %s: %v\n", file, lineno, line, err)
				return
			}
			if inStrings {
				str = append(str, q)
				continue
			}
			// Is a regexp.
			if len(input) != 0 {
				fmt.Printf("%s:%d: out of sync: have %d strings left before %#q\n", file, lineno, len(input), q)
				return
			}
			re, err = tryCompile(q)
			if err != nil {
				d.add(err.Error())
				if err.Error() == "error parsing regexp: invalid escape sequence: `\\C`" {
					// We don't and likely never will support \C; keep going.
					continue
				}
				fmt.Printf("%s:%d: compile %#q: %v\n", file, lineno, q, err)
				nfail++
				continue
			}
			full := `\A(?:` + q + `)\z`
			refull, err = tryCompile(full)
			if err != nil {
				fmt.Printf("%s:%d: compile full %#q: %v\n", file, lineno, full, err)
				return
			}
			relong = longest(re)
			refullong = longest(refull)
			input = str
		case line[0] == '-' || '0' <= line[0] && line[0] <= '9':
			// A sequence of match results.
			ncase++
			if re == nil {
				// Failed to compile: skip results.
				continue
			}
			if len(input) == 0 {
				fmt.Printf("%s:%d: out of sync: no input remaining\n", file, lineno)
				return
			}
			var text string
			text, input = input[0], input[1:]
			if !isSingleBytes(text) && strings.Contains(re.String(), `\B`) {
				// RE2's \B considers every byte position, so it sees 'not word boundary' in the middle of
				// UTF-8 sequences. This package only considers the positions between runes, so it
				// disagrees. Skip those cases.
				nskip++
				continue
			}
			have := formatResult(refull.FindStringSubmatchIndex(text)) + ";" +
				formatResult(re.FindStringSubmatchIndex(text)) + ";" +
				formatResult(refullong.FindStringSubmatchIndex(text)) + ";" +
				formatResult(relong.FindStringSubmatchIndex(text))
			// A RuneReader always runs the NFA, where a string may run the one-pass matcher or the
			// backtracker.
			rhave := formatResult(refull.FindReaderSubmatchIndex(strings.NewReader(text))) + ";" +
				formatResult(re.FindReaderSubmatchIndex(strings.NewReader(text))) + ";" +
				formatResult(refullong.FindReaderSubmatchIndex(strings.NewReader(text))) + ";" +
				formatResult(relong.FindReaderSubmatchIndex(strings.NewReader(text)))
			want := strings.Split(line, ";")
			matches := []bool{refull.MatchString(text), re.MatchString(text), refullong.MatchString(text), relong.MatchString(text)}
			ok := have == line && rhave == line
			for k, m := range matches {
				if m != (want[k] != "-") {
					ok = false
				}
			}
			d.add(have)
			d.add(rhave)
			d.add(fmt.Sprint(matches))
			if !ok {
				nfail++
				fmt.Printf("%s:%d: %#q %#q: have %s %s %v, want %s\n", file, lineno, re, text, have, rhave, matches, line)
			} else if verbose {
				fmt.Printf("%d %#q %#q %s\n", lineno, re, text, have)
			}
		default:
			fmt.Printf("%s:%d: out of sync: %s\n", file, lineno, line)
			return
		}
	}
	if len(input) != 0 {
		fmt.Printf("%s: out of sync: have %d strings left at EOF\n", file, len(input))
	}
	printStanza(file, stanza, ncase, nfail, nskip, d.h, verbose)
	fmt.Printf("%s: %d cases tested, %d failed, %d skipped, digest %016x\n", file, ncase, nfail, nskip, d.h)
}

var notab = regexp.MustCompilePOSIX(`[^\t]+`)

// compileFowler compiles pattern with the flags syn, as exec_test.go's call of the unexported
// compile(pattern, syn, true) does: the regexp/syntax tree, printed in Perl syntax, compiled with
// leftmost-longest matching.
func compileFowler(pattern string, syn syntax.Flags) (*regexp.Regexp, error) {
	parsed, err := syntax.Parse(pattern, syn)
	if err != nil {
		return nil, err
	}
	re, err := regexp.Compile(parsed.String())
	if err != nil {
		return nil, err
	}
	re.Longest()
	return re, nil
}

func testFowler(file string, data string) {
	lastRegexp := ""
	npass := 0
	nfail := 0
	for i, line := range lines(data) {
		lineno := i + 1
		// A line may be blank, a comment beginning with #, or a test specification of five fields
		// separated by one or more tabs. NULL denotes the empty string and NIL denotes the 0 pointer.
		if line == "" || line[0] == '#' {
			continue
		}
		field := notab.FindAllString(line, -1)
		skip := false
		for j, f := range field {
			if f == "NULL" {
				field[j] = ""
			}
			if f == "NIL" {
				skip = true
				break
			}
		}
		if skip || len(field) == 0 {
			fmt.Printf("%s:%d: skip: %s\n", file, lineno, line)
			continue
		}

		// Field 1: the regex(3) flags to apply, one character per REG_feature flag.
		flag := field[0]
		switch flag[0] {
		case '?', '&', '|', ';', '{', '}':
			// Ignore all the control operators. Just run everything.
			flag = flag[1:]
			if flag == "" {
				continue
			}
		case ':':
			var ok bool
			if _, flag, ok = strings.Cut(flag[1:], ":"); !ok {
				fmt.Printf("%s:%d: skip: %s\n", file, lineno, line)
				continue
			}
		case 'C', 'N', 'T', '0', '1', '2', '3', '4', '5', '6', '7', '8', '9':
			fmt.Printf("%s:%d: skip: %s\n", file, lineno, line)
			continue
		}

		// Can check field count now that we've handled the myriad comment formats.
		if len(field) < 4 {
			fmt.Printf("%s:%d: too few fields: %s\n", file, lineno, line)
			continue
		}

		// Expand C escapes (a.k.a. Go escapes).
		if strings.Contains(flag, "$") {
			f := `"` + field[1] + `"`
			u1, err := strconv.Unquote(f)
			if err != nil {
				fmt.Printf("%s:%d: cannot unquote %s\n", file, lineno, f)
			}
			field[1] = u1
			f = `"` + field[2] + `"`
			u2, err2 := strconv.Unquote(f)
			if err2 != nil {
				fmt.Printf("%s:%d: cannot unquote %s\n", file, lineno, f)
			}
			field[2] = u2
		}

		// Field 2: the regular expression pattern; SAME uses the pattern from the previous
		// specification.
		if field[1] == "SAME" {
			field[1] = lastRegexp
		}
		lastRegexp = field[1]

		// Field 3: the string to match.
		text := field[2]

		// Field 4: the test outcome...
		ok, shouldCompile, shouldMatch, pos := parseFowlerResult(field[3])
		if !ok {
			fmt.Printf("%s:%d: cannot parse result %#q\n", file, lineno, field[3])
			continue
		}

		// Run test once for each specified capital letter mode that we support.
		for _, c := range flag {
			pattern := field[1]
			syn := syntax.POSIX | syntax.ClassNL
			if c != 'E' && c != 'L' {
				continue
			}
			if c == 'L' {
				// literal
				pattern = regexp.QuoteMeta(pattern)
			}
			for _, c2 := range flag {
				if c2 == 'i' {
					syn |= syntax.FoldCase
				}
			}

			re, err := compileFowler(pattern, syn)
			// CompilePOSIX is the exported form of the mode without ClassNL and FoldCase.
			posix, perr := regexp.CompilePOSIX(pattern)
			if err != nil {
				fmt.Printf("%s:%d: %c %#q: %v %v %v\n", file, lineno, c, pattern, err, shouldCompile, perr != nil)
				if shouldCompile {
					nfail++
				} else {
					npass++
				}
				continue
			}
			if !shouldCompile {
				fmt.Printf("%s:%d: %c %#q should not compile\n", file, lineno, c, pattern)
				nfail++
				continue
			}
			match := re.MatchString(text)
			have := re.FindStringSubmatchIndex(text)
			rhave := re.FindReaderSubmatchIndex(strings.NewReader(text))
			var phave []int
			if perr == nil {
				phave = posix.FindStringSubmatchIndex(text)
			}
			fmt.Printf("%s:%d: %c %#q %#q: %v %v %v %v", file, lineno, c, pattern, text, match, have, rhave, phave)
			if match != shouldMatch || (len(have) > 0) != match || fmt.Sprint(rhave) != fmt.Sprint(have) {
				fmt.Printf(" FAIL match, want %v\n", shouldMatch)
				nfail++
				continue
			}
			if len(have) > len(pos) {
				have = have[:len(pos)]
			}
			same := len(have) == len(pos)
			for k := 0; same && k < len(have); k++ {
				same = have[k] == pos[k]
			}
			if !same {
				fmt.Printf(" FAIL want %v\n", pos)
				nfail++
				continue
			}
			fmt.Println(" ok")
			npass++
		}
	}
	fmt.Printf("%s: %d passed, %d failed\n", file, npass, nfail)
}

func parseFowlerResult(s string) (ok, compiled, matched bool, pos []int) {
	// Field 4: the test outcome. This is either one of the posix error codes (with REG_ omitted) or
	// the match array, a list of (m,n) entries with m and n being first and last+1 positions in the
	// field 3 string, or NULL if REG_NOSUB is in effect and success is expected.
	switch {
	case s == "":
		// Match with no position information.
		ok = true
		compiled = true
		matched = true
		return
	case s == "NOMATCH":
		// Match failure.
		ok = true
		compiled = true
		matched = false
		return
	case 'A' <= s[0] && s[0] <= 'Z':
		// All the other error codes are compile errors.
		ok = true
		compiled = false
		return
	}
	compiled = true

	var x []int
	for s != "" {
		var end byte = ')'
		if len(x)%2 == 0 {
			if s[0] != '(' {
				ok = false
				return
			}
			s = s[1:]
			end = ','
		}
		i := 0
		for i < len(s) && s[i] != end {
			i++
		}
		if i == 0 || i == len(s) {
			ok = false
			return
		}
		var v = -1
		var err error
		if s[:i] != "?" {
			v, err = strconv.Atoi(s[:i])
			if err != nil {
				ok = false
				return
			}
		}
		x = append(x, v)
		s = s[i+1:]
	}
	if len(x)%2 != 0 {
		ok = false
		return
	}
	ok = true
	matched = true
	pos = x
	return
}

func main() {
	testRE2("re2-search.txt", re2Search, true)
	testRE2("re2-exhaustive-sample.txt", re2Exhaustive, false)
	testFowler("basic.dat", basicDat)
	testFowler("nullsubexpr.dat", nullsubexprDat)
	testFowler("repetition.dat", repetitionDat)
}
