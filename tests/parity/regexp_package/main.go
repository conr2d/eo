package main

import (
	"errors"
	"fmt"
	"regexp"
	"regexp/syntax"
	"strings"
	"sync"
	"unicode"
)

// The tables of Go 1.26's regexp/find_test.go, all_test.go, and regexp/syntax's parse_test.go,
// simplify_test.go, and prog_test.go, printed through the exported API.

type FindTest struct {
	pat     string
	text    string
	matches [][]int
}

// build constructs a [][]int by extracting n sequences from x.
func build(n int, x ...int) [][]int {
	ret := make([][]int, n)
	runLength := len(x) / n
	j := 0
	for i := range ret {
		ret[i] = make([]int, runLength)
		copy(ret[i], x[j:])
		j += runLength
		if j > len(x) {
			panic("invalid build entry")
		}
	}
	return ret
}

var findTests = []FindTest{
	{``, ``, build(1, 0, 0)},
	{`^abcdefg`, "abcdefg", build(1, 0, 7)},
	{`a+`, "baaab", build(1, 1, 4)},
	{"abcd..", "abcdef", build(1, 0, 6)},
	{`a`, "a", build(1, 0, 1)},
	{`x`, "y", nil},
	{`b`, "abc", build(1, 1, 2)},
	{`.`, "a", build(1, 0, 1)},
	{`.*`, "abcdef", build(1, 0, 6)},
	{`^`, "abcde", build(1, 0, 0)},
	{`$`, "abcde", build(1, 5, 5)},
	{`^abcd$`, "abcd", build(1, 0, 4)},
	{`^bcd'`, "abcdef", nil},
	{`^abcd$`, "abcde", nil},
	{`a+`, "baaab", build(1, 1, 4)},
	{`a*`, "baaab", build(3, 0, 0, 1, 4, 5, 5)},
	{`[a-z]+`, "abcd", build(1, 0, 4)},
	{`[^a-z]+`, "ab1234cd", build(1, 2, 6)},
	{`[a\-\]z]+`, "az]-bcz", build(2, 0, 4, 6, 7)},
	{`[^\n]+`, "abcd\n", build(1, 0, 4)},
	{`[日本語]+`, "日本語日本語", build(1, 0, 18)},
	{`日本語+`, "日本語", build(1, 0, 9)},
	{`日本語+`, "日本語語語語", build(1, 0, 18)},
	{`()`, "", build(1, 0, 0, 0, 0)},
	{`(a)`, "a", build(1, 0, 1, 0, 1)},
	{`(.)(.)`, "日a", build(1, 0, 4, 0, 3, 3, 4)},
	{`(.*)`, "", build(1, 0, 0, 0, 0)},
	{`(.*)`, "abcd", build(1, 0, 4, 0, 4)},
	{`(..)(..)`, "abcd", build(1, 0, 4, 0, 2, 2, 4)},
	{`(([^xyz]*)(d))`, "abcd", build(1, 0, 4, 0, 4, 0, 3, 3, 4)},
	{`((a|b|c)*(d))`, "abcd", build(1, 0, 4, 0, 4, 2, 3, 3, 4)},
	{`(((a|b|c)*)(d))`, "abcd", build(1, 0, 4, 0, 4, 0, 3, 2, 3, 3, 4)},
	{`\a\f\n\r\t\v`, "\a\f\n\r\t\v", build(1, 0, 6)},
	{`[\a\f\n\r\t\v]+`, "\a\f\n\r\t\v", build(1, 0, 6)},

	{`a*(|(b))c*`, "aacc", build(1, 0, 4, 2, 2, -1, -1)},
	{`(.*).*`, "ab", build(1, 0, 2, 0, 2)},
	{`[.]`, ".", build(1, 0, 1)},
	{`/$`, "/abc/", build(1, 4, 5)},
	{`/$`, "/abc", nil},

	// multiple matches
	{`.`, "abc", build(3, 0, 1, 1, 2, 2, 3)},
	{`(.)`, "abc", build(3, 0, 1, 0, 1, 1, 2, 1, 2, 2, 3, 2, 3)},
	{`.(.)`, "abcd", build(2, 0, 2, 1, 2, 2, 4, 3, 4)},
	{`ab*`, "abbaab", build(3, 0, 3, 3, 4, 4, 6)},
	{`a(b*)`, "abbaab", build(3, 0, 3, 1, 3, 3, 4, 4, 4, 4, 6, 5, 6)},

	// fixed bugs
	{`ab$`, "cab", build(1, 1, 3)},
	{`axxb$`, "axxcb", nil},
	{`data`, "daXY data", build(1, 5, 9)},
	{`da(.)a$`, "daXY data", build(1, 5, 9, 7, 8)},
	{`zx+`, "zzx", build(1, 1, 3)},
	{`ab$`, "abcab", build(1, 3, 5)},
	{`(aa)*$`, "a", build(1, 1, 1, -1, -1)},
	{`(?:.|(?:.a))`, "", nil},
	{`(?:A(?:A|a))`, "Aa", build(1, 0, 2)},
	{`(?:A|(?:A|a))`, "a", build(1, 0, 1)},
	{`(a){0}`, "", build(1, 0, 0, -1, -1)},
	{`(?-s)(?:(?:^).)`, "\n", nil},
	{`(?s)(?:(?:^).)`, "\n", build(1, 0, 1)},
	{`(?:(?:^).)`, "\n", nil},
	{`\b`, "x", build(2, 0, 0, 1, 1)},
	{`\b`, "xx", build(2, 0, 0, 2, 2)},
	{`\b`, "x y", build(4, 0, 0, 1, 1, 2, 2, 3, 3)},
	{`\b`, "xx yy", build(4, 0, 0, 2, 2, 3, 3, 5, 5)},
	{`\B`, "x", nil},
	{`\B`, "xx", build(1, 1, 1)},
	{`\B`, "x y", nil},
	{`\B`, "xx yy", build(2, 1, 1, 4, 4)},
	{`(|a)*`, "aa", build(3, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2)},
	{`0A|0[aA]`, "0a", build(1, 0, 2)},
	{`0[aA]|0A`, "0a", build(1, 0, 2)},

	// RE2 tests
	{`[^\S\s]`, "abcd", nil},
	{`[^\S[:space:]]`, "abcd", nil},
	{`[^\D\d]`, "abcd", nil},
	{`[^\D[:digit:]]`, "abcd", nil},
	{`(?i)\W`, "x", nil},
	{`(?i)\W`, "k", nil},
	{`(?i)\W`, "s", nil},

	// can backslash-escape any punctuation
	{`\!\"\#\$\%\&\'\(\)\*\+\,\-\.\/\:\;\<\=\>\?\@\[\\\]\^\_\{\|\}\~`,
		`!"#$%&'()*+,-./:;<=>?@[\]^_{|}~`, build(1, 0, 31)},
	{`[\!\"\#\$\%\&\'\(\)\*\+\,\-\.\/\:\;\<\=\>\?\@\[\\\]\^\_\{\|\}\~]+`,
		`!"#$%&'()*+,-./:;<=>?@[\]^_{|}~`, build(1, 0, 31)},
	{"\\`", "`", build(1, 0, 1)},
	{"[\\`]+", "`", build(1, 0, 1)},

	{"�", "\xff", build(1, 0, 1)},
	{"�", "hello\xffworld", build(1, 5, 6)},
	{`.*`, "hello\xffworld", build(1, 0, 11)},
	{`\x{fffd}`, "\xc2\x00", build(1, 0, 1)},
	{"[�]", "\xff", build(1, 0, 1)},
	{`[\x{fffd}]`, "\xc2\x00", build(1, 0, 1)},

	// long set of matches (longer than startSize)
	{
		".",
		"qwertyuiopasdfghjklzxcvbnm1234567890",
		build(36, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10,
			10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15, 16, 16, 17, 17, 18, 18, 19, 19, 20,
			20, 21, 21, 22, 22, 23, 23, 24, 24, 25, 25, 26, 26, 27, 27, 28, 28, 29, 29, 30,
			30, 31, 31, 32, 32, 33, 33, 34, 34, 35, 35, 36),
	},
}

func showB(b []byte) string {
	if b == nil {
		return "nil"
	}
	return fmt.Sprintf("%q", b)
}

// showF shows a match, which is a three-index slice of the input, so Go defines its capacity.
func showF(b []byte) string {
	if b == nil {
		return "nil"
	}
	return fmt.Sprintf("%q/%d", b, cap(b)-len(b))
}

func showBB(bs [][]byte) string {
	if bs == nil {
		return "nil"
	}
	var sb strings.Builder
	sb.WriteString("[")
	for _, b := range bs {
		sb.WriteString(showF(b))
		sb.WriteString(" ")
	}
	sb.WriteString("]")
	return sb.String()
}

func showBBB(bss [][][]byte) string {
	if bss == nil {
		return "nil"
	}
	var sb strings.Builder
	for _, bs := range bss {
		sb.WriteString(showBB(bs))
	}
	return sb.String()
}

func showS(s []string) string {
	if s == nil {
		return "nil"
	}
	return fmt.Sprintf("%q", s)
}

func showSS(ss [][]string) string {
	if ss == nil {
		return "nil"
	}
	return fmt.Sprintf("%q", ss)
}

func showI(a []int) string {
	if a == nil {
		return "nil"
	}
	return fmt.Sprint(a)
}

func showII(a [][]int) string {
	if a == nil {
		return "nil"
	}
	return fmt.Sprint(a)
}

func sameII(a, b [][]int) bool {
	if (a == nil) != (b == nil) || len(a) != len(b) {
		return false
	}
	for i := range a {
		if len(a[i]) != len(b[i]) {
			return false
		}
		for j := range a[i] {
			if a[i][j] != b[i][j] {
				return false
			}
		}
	}
	return true
}

func runFindTest(test FindTest) {
	re := regexp.MustCompile(test.pat)
	b := []byte(test.text)
	fmt.Printf("%#q %#q String=%v\n", test.pat, test.text, re.String() == test.pat)
	fmt.Println(" Find", showF(re.Find(b)), "FindString", fmt.Sprintf("%q", re.FindString(test.text)))
	fmt.Println(" FindIndex", showI(re.FindIndex(b)), showI(re.FindStringIndex(test.text)),
		showI(re.FindReaderIndex(strings.NewReader(test.text))))
	fmt.Println(" FindAll", showBB(re.FindAll(b, -1)), showS(re.FindAllString(test.text, -1)))
	fmt.Println(" FindAllIndex", showII(re.FindAllIndex(b, -1)), showII(re.FindAllStringIndex(test.text, -1)))
	fmt.Println(" FindSubmatch", showBB(re.FindSubmatch(b)), showS(re.FindStringSubmatch(test.text)))
	fmt.Println(" FindSubmatchIndex", showI(re.FindSubmatchIndex(b)), showI(re.FindStringSubmatchIndex(test.text)),
		showI(re.FindReaderSubmatchIndex(strings.NewReader(test.text))))
	fmt.Println(" FindAllSubmatch", showBBB(re.FindAllSubmatch(b, -1)), showSS(re.FindAllStringSubmatch(test.text, -1)))
	all := re.FindAllStringSubmatchIndex(test.text, -1)
	fmt.Println(" FindAllSubmatchIndex", showII(re.FindAllSubmatchIndex(b, -1)), showII(all), sameII(all, test.matches))
	fmt.Println(" FindAll 1", showBB(re.FindAll(b, 1)), showS(re.FindAllString(test.text, 2)), showII(re.FindAllStringIndex(test.text, 0)))
	m1, err := regexp.MatchString(test.pat, test.text)
	m2, err2 := regexp.Match(test.pat, b)
	m3, err3 := regexp.MatchReader(test.pat, strings.NewReader(test.text))
	fmt.Println(" Match", re.MatchString(test.text), re.Match(b), re.MatchReader(strings.NewReader(test.text)),
		re.Copy().MatchString(test.text), m1, err, m2, err2, m3, err3)
}

var goodRe = []string{
	``,
	`.`,
	`^.$`,
	`a`,
	`a*`,
	`a+`,
	`a?`,
	`a|b`,
	`a*|b*`,
	`(a*|b)(c*|d)`,
	`[a-z]`,
	`[a-abc-c\-\]\[]`,
	`[a-z]+`,
	`[abc]`,
	`[^1234]`,
	`[^\n]`,
	`\!\\`,
}

type stringError struct {
	re  string
	err string
}

var badRe = []stringError{
	{`*`, "missing argument to repetition operator: `*`"},
	{`+`, "missing argument to repetition operator: `+`"},
	{`?`, "missing argument to repetition operator: `?`"},
	{`(abc`, "missing closing ): `(abc`"},
	{`abc)`, "unexpected ): `abc)`"},
	{`x[a-z`, "missing closing ]: `[a-z`"},
	{`[z-a]`, "invalid character class range: `z-a`"},
	{`abc\`, "trailing backslash at end of expression"},
	{`a**`, "invalid nested repetition operator: `**`"},
	{`a*+`, "invalid nested repetition operator: `*+`"},
	{`\x`, "invalid escape sequence: `\\x`"},
	{strings.Repeat(`\pL`, 27000), "expression too large"},
}

func compileTests() {
	for _, expr := range goodRe {
		re, err := regexp.Compile(expr)
		fmt.Println("good", fmt.Sprintf("%#q", expr), re, err)
	}
	for _, tc := range badRe {
		re, err := regexp.Compile(tc.re)
		msg := err.Error()
		if len(msg) > 120 {
			msg = msg[:120]
		}
		fmt.Println("bad", len(tc.re), re == nil, strings.Contains(err.Error(), tc.err), len(err.Error()), msg)
		var serr *syntax.Error
		if errors.As(err, &serr) {
			fmt.Println("  syntax.Error", serr.Code, len(serr.Expr), serr.Code == syntax.ErrLarge)
		}
		re2, err2 := regexp.CompilePOSIX(tc.re)
		fmt.Println("  posix", re2 == nil, err2 != nil)
	}
}

func mustCompile(expr string, posix bool) (msg string) {
	defer func() {
		if r := recover(); r != nil {
			msg = fmt.Sprint("panic: ", r)
		}
	}()
	if posix {
		return regexp.MustCompilePOSIX(expr).String()
	}
	return regexp.MustCompile(expr).String()
}

func mustCompileTests() {
	for _, expr := range []string{`a+b`, `(`, "x\x01`", "\xff", `a**`, `[[:foo:]]`, `\8`, "`(?P<n>"} {
		fmt.Println(mustCompile(expr, false))
		fmt.Println(mustCompile(expr, true))
	}
}

type ReplaceTest struct {
	pattern, replacement, input, output string
}

var replaceTests = []ReplaceTest{
	// Test empty input and/or replacement, with pattern that matches the empty string.
	{"", "", "", ""},
	{"", "x", "", "x"},
	{"", "", "abc", "abc"},
	{"", "x", "abc", "xaxbxcx"},

	// Test empty input and/or replacement, with pattern that does not match the empty string.
	{"b", "", "", ""},
	{"b", "x", "", ""},
	{"b", "", "abc", "ac"},
	{"b", "x", "abc", "axc"},
	{"y", "", "", ""},
	{"y", "x", "", ""},
	{"y", "", "abc", "abc"},
	{"y", "x", "abc", "abc"},

	// Multibyte characters -- verify that we don't try to match in the middle of a character.
	{"[a-c]*", "x", "日", "x日x"},
	{"[^日]", "x", "abc日def", "xxx日xxx"},

	// Start and end of a string.
	{"^[a-c]*", "x", "abcdabc", "xdabc"},
	{"[a-c]*$", "x", "abcdabc", "abcdx"},
	{"^[a-c]*$", "x", "abcdabc", "abcdabc"},
	{"^[a-c]*", "x", "abc", "x"},
	{"[a-c]*$", "x", "abc", "x"},
	{"^[a-c]*$", "x", "abc", "x"},
	{"^[a-c]*", "x", "dabce", "xdabce"},
	{"[a-c]*$", "x", "dabce", "dabcex"},
	{"^[a-c]*$", "x", "dabce", "dabce"},
	{"^[a-c]*", "x", "", "x"},
	{"[a-c]*$", "x", "", "x"},
	{"^[a-c]*$", "x", "", "x"},

	{"^[a-c]+", "x", "abcdabc", "xdabc"},
	{"[a-c]+$", "x", "abcdabc", "abcdx"},
	{"^[a-c]+$", "x", "abcdabc", "abcdabc"},
	{"^[a-c]+", "x", "abc", "x"},
	{"[a-c]+$", "x", "abc", "x"},
	{"^[a-c]+$", "x", "abc", "x"},
	{"^[a-c]+", "x", "dabce", "dabce"},
	{"[a-c]+$", "x", "dabce", "dabce"},
	{"^[a-c]+$", "x", "dabce", "dabce"},
	{"^[a-c]+", "x", "", ""},
	{"[a-c]+$", "x", "", ""},
	{"^[a-c]+$", "x", "", ""},

	// Other cases.
	{"abc", "def", "abcdefg", "defdefg"},
	{"bc", "BC", "abcbcdcdedef", "aBCBCdcdedef"},
	{"abc", "", "abcdabc", "d"},
	{"x", "xXx", "xxxXxxx", "xXxxXxxXxXxXxxXxxXx"},
	{"abc", "d", "", ""},
	{"abc", "d", "abc", "d"},
	{".+", "x", "abc", "x"},
	{"[a-c]*", "x", "def", "xdxexfx"},
	{"[a-c]+", "x", "abcbcdcdedef", "xdxdedef"},
	{"[a-c]*", "x", "abcbcdcdedef", "xdxdxexdxexfx"},

	// Substitutions
	{"a+", "($0)", "banana", "b(a)n(a)n(a)"},
	{"a+", "(${0})", "banana", "b(a)n(a)n(a)"},
	{"a+", "(${0})$0", "banana", "b(a)an(a)an(a)a"},
	{"a+", "(${0})$0", "banana", "b(a)an(a)an(a)a"},
	{"hello, (.+)", "goodbye, ${1}", "hello, world", "goodbye, world"},
	{"hello, (.+)", "goodbye, $1x", "hello, world", "goodbye, "},
	{"hello, (.+)", "goodbye, ${1}x", "hello, world", "goodbye, worldx"},
	{"hello, (.+)", "<$0><$1><$2><$3>", "hello, world", "<hello, world><world><><>"},
	{"hello, (?P<noun>.+)", "goodbye, $noun!", "hello, world", "goodbye, world!"},
	{"hello, (?P<noun>.+)", "goodbye, ${noun}", "hello, world", "goodbye, world"},
	{"(?P<x>hi)|(?P<x>bye)", "$x$x$x", "hi", "hihihi"},
	{"(?P<x>hi)|(?P<x>bye)", "$x$x$x", "bye", "byebyebye"},
	{"(?P<x>hi)|(?P<x>bye)", "$xyz", "hi", ""},
	{"(?P<x>hi)|(?P<x>bye)", "${x}yz", "hi", "hiyz"},
	{"(?P<x>hi)|(?P<x>bye)", "hello $$x", "hi", "hello $x"},
	{"a+", "${oops", "aaa", "${oops"},
	{"a+", "$$", "aaa", "$"},
	{"a+", "$", "aaa", "$"},

	// Substitution when subexpression isn't found
	{"(x)?", "$1", "123", "123"},
	{"abc", "$1", "123", "123"},

	// Substitutions involving a (x){0}
	{"(a)(b){0}(c)", ".$1|$3.", "xacxacx", "x.a|c.x.a|c.x"},
	{"(a)(((b))){0}c", ".$1.", "xacxacx", "x.a.x.a.x"},
	{"((a(b){0}){3}){5}(h)", "y caramb$2", "say aaaaaaaaaaaaaaaah", "say ay caramba"},
	{"((a(b){0}){3}){5}h", "y caramb$2", "say aaaaaaaaaaaaaaaah", "say ay caramba"},
}

var replaceLiteralTests = []ReplaceTest{
	// Substitutions
	{"a+", "($0)", "banana", "b($0)n($0)n($0)"},
	{"a+", "(${0})", "banana", "b(${0})n(${0})n(${0})"},
	{"a+", "(${0})$0", "banana", "b(${0})$0n(${0})$0n(${0})$0"},
	{"a+", "(${0})$0", "banana", "b(${0})$0n(${0})$0n(${0})$0"},
	{"hello, (.+)", "goodbye, ${1}", "hello, world", "goodbye, ${1}"},
	{"hello, (?P<noun>.+)", "goodbye, $noun!", "hello, world", "goodbye, $noun!"},
	{"hello, (?P<noun>.+)", "goodbye, ${noun}", "hello, world", "goodbye, ${noun}"},
	{"(?P<x>hi)|(?P<x>bye)", "$x$x$x", "hi", "$x$x$x"},
	{"(?P<x>hi)|(?P<x>bye)", "$x$x$x", "bye", "$x$x$x"},
	{"(?P<x>hi)|(?P<x>bye)", "$xyz", "hi", "$xyz"},
	{"(?P<x>hi)|(?P<x>bye)", "${x}yz", "hi", "${x}yz"},
	{"(?P<x>hi)|(?P<x>bye)", "hello $$x", "hi", "hello $$x"},
	{"a+", "${oops", "aaa", "${oops"},
	{"a+", "$$", "aaa", "$$"},
	{"a+", "$", "aaa", "$"},
}

type ReplaceFuncTest struct {
	pattern       string
	replacement   func(string) string
	input, output string
}

func wrap(s string) string {
	return "x" + s + "y"
}

var replaceFuncTests = []ReplaceFuncTest{
	{"[a-c]", wrap, "defabcdef", "defxayxbyxcydef"},
	{"[a-c]+", wrap, "defabcdef", "defxabcydef"},
	{"[a-c]*", wrap, "defabcdef", "xydxyexyfxabcydxyexyfxy"},
}

func wrapBytes(s []byte) []byte {
	return []byte(wrap(string(s)))
}

func replaceTestsRun() {
	for _, tc := range replaceTests {
		re := regexp.MustCompile(tc.pattern)
		actual := re.ReplaceAllString(tc.input, tc.replacement)
		bytesActual := re.ReplaceAll([]byte(tc.input), []byte(tc.replacement))
		literal := re.ReplaceAllLiteralString(tc.input, tc.replacement)
		bytesLiteral := re.ReplaceAllLiteral([]byte(tc.input), []byte(tc.replacement))
		fmt.Printf("replace %q %q %q: %q %v %s %q %s\n", tc.pattern, tc.replacement, tc.input, actual,
			actual == tc.output, showB(bytesActual), literal, showB(bytesLiteral))
	}
	for _, tc := range replaceLiteralTests {
		re := regexp.MustCompile(tc.pattern)
		actual := re.ReplaceAllLiteralString(tc.input, tc.replacement)
		bytesActual := re.ReplaceAllLiteral([]byte(tc.input), []byte(tc.replacement))
		fmt.Printf("literal %q %q %q: %q %v %s\n", tc.pattern, tc.replacement, tc.input, actual, actual == tc.output,
			showB(bytesActual))
	}
	for _, tc := range replaceFuncTests {
		re := regexp.MustCompile(tc.pattern)
		actual := re.ReplaceAllStringFunc(tc.input, tc.replacement)
		bytesActual := re.ReplaceAllFunc([]byte(tc.input), wrapBytes)
		fmt.Printf("func %q %q: %q %v %s\n", tc.pattern, tc.input, actual, actual == tc.output, showB(bytesActual))
	}
	// ReplaceAll of nil and empty inputs, and a replacement function that changes its argument.
	re := regexp.MustCompile(`a*`)
	fmt.Println(showB(re.ReplaceAll(nil, nil)), showB(re.ReplaceAll([]byte{}, nil)),
		showB(regexp.MustCompile(`b`).ReplaceAll(nil, []byte("x"))), showB(regexp.MustCompile(`b`).ReplaceAllLiteral([]byte{}, nil)))
	src := []byte("xaxaax")
	out := re.ReplaceAllFunc(src, func(m []byte) []byte {
		if len(m) > 0 {
			m[0] = 'A'
		}
		return append(m, '!')
	})
	fmt.Println(showB(out), showB(src))
}

type MetaTest struct {
	pattern, output, literal string
	isLiteral                bool
}

var metaTests = []MetaTest{
	{``, ``, ``, true},
	{`foo`, `foo`, `foo`, true},
	{`日本語+`, `日本語\+`, `日本語`, false},
	{`foo\.\$`, `foo\\\.\\\$`, `foo.$`, true}, // has meta but no operator
	{`foo.\$`, `foo\.\\\$`, `foo`, false},     // has escaped operators and real operators
	{`!@#$%^&*()_+-=[{]}\|,<.>/?~`, `!@#\$%\^&\*\(\)_\+-=\[\{\]\}\\\|,<\.>/\?~`, `!@#`, false},
}

var literalPrefixTests = []MetaTest{
	// See golang.org/issue/11175.
	// output is unused.
	{`^0^0$`, ``, `0`, false},
	{`^0^`, ``, ``, false},
	{`^0$`, ``, `0`, true},
	{`$0^`, ``, ``, false},
	{`$0$`, ``, ``, false},
	{`^^0$$`, ``, ``, false},
	{`^$^$`, ``, ``, false},
	{`$$0^^`, ``, ``, false},
	{`a\x{fffd}b`, ``, `a`, false},
	{`\x{fffd}b`, ``, ``, false},
	{"�", ``, ``, false},
}

func metaTestsRun() {
	for _, tc := range metaTests {
		quoted := regexp.QuoteMeta(tc.pattern)
		replaced := ""
		if tc.pattern != "" {
			re := regexp.MustCompile(quoted)
			replaced = re.ReplaceAllString("abc"+tc.pattern+"def", "xyz")
		}
		fmt.Printf("meta %#q %#q %v %q\n", tc.pattern, quoted, quoted == tc.output, replaced)
	}
	for _, tc := range append(metaTests, literalPrefixTests...) {
		re := regexp.MustCompile(tc.pattern)
		str, complete := re.LiteralPrefix()
		posix := regexp.MustCompilePOSIX(regexp.QuoteMeta(tc.pattern))
		pstr, pcomplete := posix.LiteralPrefix()
		fmt.Printf("prefix %#q %q %v %v %q %v\n", tc.pattern, str, complete, str == tc.literal && complete == tc.isLiteral,
			pstr, pcomplete)
	}
}

type subexpIndex struct {
	name  string
	index int
}

type subexpCase struct {
	input   string
	num     int
	names   []string
	indices []subexpIndex
}

var emptySubexpIndices = []subexpIndex{{"", -1}, {"missing", -1}}

var subexpCases = []subexpCase{
	{``, 0, nil, emptySubexpIndices},
	{`.*`, 0, nil, emptySubexpIndices},
	{`abba`, 0, nil, emptySubexpIndices},
	{`ab(b)a`, 1, []string{"", ""}, emptySubexpIndices},
	{`ab(.*)a`, 1, []string{"", ""}, emptySubexpIndices},
	{`(.*)ab(.*)a`, 2, []string{"", "", ""}, emptySubexpIndices},
	{`(.*)(ab)(.*)a`, 3, []string{"", "", "", ""}, emptySubexpIndices},
	{`(.*)((a)b)(.*)a`, 4, []string{"", "", "", "", ""}, emptySubexpIndices},
	{`(.*)(\(ab)(.*)a`, 3, []string{"", "", "", ""}, emptySubexpIndices},
	{`(.*)(\(a\)b)(.*)a`, 3, []string{"", "", "", ""}, emptySubexpIndices},
	{`(?P<foo>.*)(?P<bar>(a)b)(?P<foo>.*)a`, 4, []string{"", "foo", "bar", "", "foo"}, []subexpIndex{{"", -1}, {"missing", -1}, {"foo", 1}, {"bar", 2}}},
}

func subexpRun() {
	for _, c := range subexpCases {
		re := regexp.MustCompile(c.input)
		fmt.Printf("subexp %#q %d %v %q", c.input, re.NumSubexp(), re.NumSubexp() == c.num, re.SubexpNames())
		for _, subexp := range c.indices {
			index := re.SubexpIndex(subexp.name)
			fmt.Printf(" %q=%d/%v", subexp.name, index, index == subexp.index)
		}
		fmt.Println()
	}
}

type splitTest struct {
	s   string
	r   string
	n   int
	out []string
}

var splitTests = []splitTest{
	{"foo:and:bar", ":", -1, []string{"foo", "and", "bar"}},
	{"foo:and:bar", ":", 1, []string{"foo:and:bar"}},
	{"foo:and:bar", ":", 2, []string{"foo", "and:bar"}},
	{"foo:and:bar", "foo", -1, []string{"", ":and:bar"}},
	{"foo:and:bar", "bar", -1, []string{"foo:and:", ""}},
	{"foo:and:bar", "baz", -1, []string{"foo:and:bar"}},
	{"baabaab", "a", -1, []string{"b", "", "b", "", "b"}},
	{"baabaab", "a*", -1, []string{"b", "b", "b"}},
	{"baabaab", "ba*", -1, []string{"", "", "", ""}},
	{"foobar", "f*b*", -1, []string{"", "o", "o", "a", "r"}},
	{"foobar", "f+.*b+", -1, []string{"", "ar"}},
	{"foobooboar", "o{2}", -1, []string{"f", "b", "boar"}},
	{"a,b,c,d,e,f", ",", 3, []string{"a", "b", "c,d,e,f"}},
	{"a,b,c,d,e,f", ",", 0, nil},
	{",", ",", -1, []string{"", ""}},
	{",,,", ",", -1, []string{"", "", "", ""}},
	{"", ",", -1, []string{""}},
	{"", ".*", -1, []string{""}},
	{"", ".+", -1, []string{""}},
	{"", "", -1, []string{}},
	{"foobar", "", -1, []string{"f", "o", "o", "b", "a", "r"}},
	{"abaabaccadaaae", "a*", 5, []string{"", "b", "b", "c", "cadaaae"}},
	{":x:y:z:", ":", -1, []string{"", "x", "y", "z", ""}},
}

func splitRun() {
	for i, test := range splitTests {
		re := regexp.MustCompile(test.r)
		split := re.Split(test.s, test.n)
		same := len(split) == len(test.out) && (split == nil) == (test.out == nil)
		for k := 0; same && k < len(split); k++ {
			same = split[k] == test.out[k]
		}
		fmt.Printf("split %d %q %q %d: %s %v\n", i, test.s, test.r, test.n, showS(split), same)
	}
}

// Expand and ExpandString, from example_test.go.
func expandRun() {
	content := []byte(`
	# comment line
	option1: value1
	option2: value2

	# another comment line
	option3: value3
`)
	pattern := regexp.MustCompile(`(?m)(?P<key>\w+):\s+(?P<value>\w+)$`)
	tmpl := []byte("$key=$value\n")
	var result []byte
	for _, submatches := range pattern.FindAllSubmatchIndex(content, -1) {
		result = pattern.Expand(result, tmpl, content, submatches)
	}
	fmt.Print(string(result))
	var sresult []byte
	scontent := string(content)
	for _, submatches := range pattern.FindAllStringSubmatchIndex(scontent, -1) {
		sresult = pattern.ExpandString(sresult, "${key}=${value};$1$$$9${", scontent, submatches)
	}
	fmt.Println(string(sresult))
	fmt.Println(showB(pattern.ExpandString(nil, "", "", nil)), showB(pattern.ExpandString([]byte{}, "x$0", "", nil)))
}

func miscRun() {
	// fmt prints a *Regexp by its String method.
	re := regexp.MustCompile(`a(b|c)*d`)
	fmt.Println(re)
	fmt.Printf("%v %s %q %T\n", re, re, re, re)

	// TestLongest
	re = regexp.MustCompile(`a(|b)`)
	fmt.Println(re.FindString("ab"))
	re.Longest()
	fmt.Println(re.FindString("ab"))

	// Copy keeps the setting of Longest apart.
	re2 := regexp.MustCompile(`a+?`)
	re3 := re2.Copy()
	re3.Longest()
	fmt.Println(re2.FindString("aaa"), re3.FindString("aaa"), re2.String() == re3.String())

	// TestParseAndCompile
	for _, flags := range []syntax.Flags{syntax.Perl | syntax.OneLine, syntax.Perl &^ syntax.OneLine} {
		parsed, err := syntax.Parse("a$", flags)
		fmt.Println(parsed, err)
		re, err := regexp.Compile(parsed.String())
		fmt.Println(re, err, re.MatchString("a\nb"))
	}

	// TestSwitchBacktrack: the NFA and then the backtracker on one machine.
	re = regexp.MustCompile(`a|b`)
	longText := make([]byte, 256*1024+1)
	fmt.Println(re.Match(longText), re.Match(longText[:1]))
	longText[len(longText)-1] = 'b'
	fmt.Println(re.FindIndex(longText), re.FindIndex(longText[:1]))

	// TestProgramTooLongForBacktrack
	longRegex := regexp.MustCompile(`(one|two|three|four|five|six|seven|eight|nine|ten|eleven|twelve|thirteen|fourteen|fifteen|sixteen|seventeen|eighteen|nineteen|twenty|twentyone|twentytwo|twentythree|twentyfour|twentyfive|twentysix|twentyseven|twentyeight|twentynine|thirty|thirtyone|thirtytwo|thirtythree|thirtyfour|thirtyfive|thirtysix|thirtyseven|thirtyeight|thirtynine|forty|fortyone|fortytwo|fortythree|fortyfour|fortyfive|fortysix|fortyseven|fortyeight|fortynine|fifty|fiftyone|fiftytwo|fiftythree|fiftyfour|fiftyfive|fiftysix|fiftyseven|fiftyeight|fiftynine|sixty|sixtyone|sixtytwo|sixtythree|sixtyfour|sixtyfive|sixtysix|sixtyseven|sixtyeight|sixtynine|seventy|seventyone|seventytwo|seventythree|seventyfour|seventyfive|seventysix|seventyseven|seventyeight|seventynine|eighty|eightyone|eightytwo|eightythree|eightyfour|eightyfive|eightysix|eightyseven|eightyeight|eightynine|ninety|ninetyone|ninetytwo|ninetythree|ninetyfour|ninetyfive|ninetysix|ninetyseven|ninetyeight|ninetynine|onehundred)`)
	fmt.Println(longRegex.MatchString("two"), longRegex.MatchString("xxx"), longRegex.FindStringSubmatchIndex("a ninetynine"))

	// TestUnmarshalText
	unmarshaled := new(regexp.Regexp)
	for _, expr := range goodRe {
		re := regexp.MustCompile(expr)
		marshaled, err := re.MarshalText()
		err2 := unmarshaled.UnmarshalText(marshaled)
		buf := make([]byte, 4, 32)
		marshalAppend, err3 := re.AppendText(buf)
		fmt.Printf("marshal %q %v %v %q %v %q\n", marshaled, err, err2, unmarshaled.String(), err3, marshalAppend[4:])
	}
	err := unmarshaled.UnmarshalText([]byte(`\`))
	fmt.Println(err, unmarshaled)

	// Onepass, backtracking, and the NFA on anchored and unanchored patterns.
	for _, expr := range []string{`^abc`, `^(?:a|b)c$`, `^x(\d+)y$`, `^.bc(d|e)*$`, `.bc(d|e)*$`, `(?i)^ǅ+$`, `^(?:(a)|b)*$`} {
		re := regexp.MustCompile(expr)
		for _, s := range []string{"abc", "bc", "x123y", "abcddeed", "zbcdde", "ǄǅǆDž", "abab"} {
			fmt.Print(re.FindStringSubmatchIndex(s), re.FindReaderSubmatchIndex(strings.NewReader(s)), " ")
		}
		fmt.Println()
	}
}

// Concurrent use of one Regexp, whose machines come from shared pools.
func concurrentRun() {
	re := regexp.MustCompile(`(\w+)@(\w+)\.com`)
	results := make([]int, 8)
	var wg sync.WaitGroup
	for g := 0; g < 8; g++ {
		wg.Add(1)
		go func() {
			defer wg.Done()
			n := 0
			for i := 0; i < 300; i++ {
				s := fmt.Sprintf("x%d@y%d.com and z@w.org %d", i, g, i*g)
				n += len(re.FindAllStringSubmatchIndex(s, -1)) + len(re.FindStringSubmatch(s))
			}
			results[g] = n
		}()
	}
	wg.Wait()
	fmt.Println("concurrent", results)
}

// syntax: parse_test.go

type parseTest struct {
	Regexp string
	Dump   string
}

var parseTests = []parseTest{
	// Base cases
	{`a`, `lit{a}`},
	{`a.`, `cat{lit{a}dot{}}`},
	{`a.b`, `cat{lit{a}dot{}lit{b}}`},
	{`ab`, `str{ab}`},
	{`a.b.c`, `cat{lit{a}dot{}lit{b}dot{}lit{c}}`},
	{`abc`, `str{abc}`},
	{`a|^`, `alt{lit{a}bol{}}`},
	{`a|b`, `cc{0x61-0x62}`},
	{`(a)`, `cap{lit{a}}`},
	{`(a)|b`, `alt{cap{lit{a}}lit{b}}`},
	{`a*`, `star{lit{a}}`},
	{`a+`, `plus{lit{a}}`},
	{`a?`, `que{lit{a}}`},
	{`a{2}`, `rep{2,2 lit{a}}`},
	{`a{2,3}`, `rep{2,3 lit{a}}`},
	{`a{2,}`, `rep{2,-1 lit{a}}`},
	{`a*?`, `nstar{lit{a}}`},
	{`a+?`, `nplus{lit{a}}`},
	{`a??`, `nque{lit{a}}`},
	{`a{2}?`, `nrep{2,2 lit{a}}`},
	{`a{2,3}?`, `nrep{2,3 lit{a}}`},
	{`a{2,}?`, `nrep{2,-1 lit{a}}`},
	// Malformed { } are treated as literals.
	{`x{1001`, `str{x{1001}`},
	{`x{9876543210`, `str{x{9876543210}`},
	{`x{9876543210,`, `str{x{9876543210,}`},
	{`x{2,1`, `str{x{2,1}`},
	{`x{1,9876543210`, `str{x{1,9876543210}`},
	{``, `emp{}`},
	{`|`, `emp{}`}, // alt{emp{}emp{}} but got factored
	{`|x|`, `alt{emp{}lit{x}emp{}}`},
	{`.`, `dot{}`},
	{`^`, `bol{}`},
	{`$`, `eol{}`},
	{`\|`, `lit{|}`},
	{`\(`, `lit{(}`},
	{`\)`, `lit{)}`},
	{`\*`, `lit{*}`},
	{`\+`, `lit{+}`},
	{`\?`, `lit{?}`},
	{`{`, `lit{{}`},
	{`}`, `lit{}}`},
	{`\.`, `lit{.}`},
	{`\^`, `lit{^}`},
	{`\$`, `lit{$}`},
	{`\\`, `lit{\}`},
	{`[ace]`, `cc{0x61 0x63 0x65}`},
	{`[abc]`, `cc{0x61-0x63}`},
	{`[a-z]`, `cc{0x61-0x7a}`},
	{`[a]`, `lit{a}`},
	{`\-`, `lit{-}`},
	{`-`, `lit{-}`},
	{`\_`, `lit{_}`},
	{`abc`, `str{abc}`},
	{`abc|def`, `alt{str{abc}str{def}}`},
	{`abc|def|ghi`, `alt{str{abc}str{def}str{ghi}}`},

	// Posix and Perl extensions
	{`[[:lower:]]`, `cc{0x61-0x7a}`},
	{`[a-z]`, `cc{0x61-0x7a}`},
	{`[^[:lower:]]`, `cc{0x0-0x60 0x7b-0x10ffff}`},
	{`[[:^lower:]]`, `cc{0x0-0x60 0x7b-0x10ffff}`},
	{`(?i)[[:lower:]]`, `cc{0x41-0x5a 0x61-0x7a 0x17f 0x212a}`},
	{`(?i)[a-z]`, `cc{0x41-0x5a 0x61-0x7a 0x17f 0x212a}`},
	{`(?i)[^[:lower:]]`, `cc{0x0-0x40 0x5b-0x60 0x7b-0x17e 0x180-0x2129 0x212b-0x10ffff}`},
	{`(?i)[[:^lower:]]`, `cc{0x0-0x40 0x5b-0x60 0x7b-0x17e 0x180-0x2129 0x212b-0x10ffff}`},
	{`\d`, `cc{0x30-0x39}`},
	{`\D`, `cc{0x0-0x2f 0x3a-0x10ffff}`},
	{`\s`, `cc{0x9-0xa 0xc-0xd 0x20}`},
	{`\S`, `cc{0x0-0x8 0xb 0xe-0x1f 0x21-0x10ffff}`},
	{`\w`, `cc{0x30-0x39 0x41-0x5a 0x5f 0x61-0x7a}`},
	{`\W`, `cc{0x0-0x2f 0x3a-0x40 0x5b-0x5e 0x60 0x7b-0x10ffff}`},
	{`(?i)\w`, `cc{0x30-0x39 0x41-0x5a 0x5f 0x61-0x7a 0x17f 0x212a}`},
	{`(?i)\W`, `cc{0x0-0x2f 0x3a-0x40 0x5b-0x5e 0x60 0x7b-0x17e 0x180-0x2129 0x212b-0x10ffff}`},
	{`[^\\]`, `cc{0x0-0x5b 0x5d-0x10ffff}`},

	// Unicode, negatives, and a double negative.
	{`\p{Braille}`, `cc{0x2800-0x28ff}`},
	{`\P{Braille}`, `cc{0x0-0x27ff 0x2900-0x10ffff}`},
	{`\p{^Braille}`, `cc{0x0-0x27ff 0x2900-0x10ffff}`},
	{`\P{^Braille}`, `cc{0x2800-0x28ff}`},
	{`\pZ`, `cc{0x20 0xa0 0x1680 0x2000-0x200a 0x2028-0x2029 0x202f 0x205f 0x3000}`},
	{`[\p{Braille}]`, `cc{0x2800-0x28ff}`},
	{`[\P{Braille}]`, `cc{0x0-0x27ff 0x2900-0x10ffff}`},
	{`[\p{^Braille}]`, `cc{0x0-0x27ff 0x2900-0x10ffff}`},
	{`[\P{^Braille}]`, `cc{0x2800-0x28ff}`},
	{`[\pZ]`, `cc{0x20 0xa0 0x1680 0x2000-0x200a 0x2028-0x2029 0x202f 0x205f 0x3000}`},
	{`\p{Lu}`, mkCharClass(unicode.IsUpper)},
	{`\p{Uppercase_Letter}`, mkCharClass(unicode.IsUpper)},
	{`\p{upper case-let ter}`, mkCharClass(unicode.IsUpper)},
	{`\p{__upper case-let ter}`, mkCharClass(unicode.IsUpper)},
	{`[\p{Lu}]`, mkCharClass(unicode.IsUpper)},
	{`(?i)[\p{Lu}]`, mkCharClass(isUpperFold)},
	{`\p{Any}`, `dot{}`},
	{`\p{^Any}`, `cc{}`},
	{`(?i)\p{ascii}`, `cc{0x0-0x7f 0x17f 0x212a}`},
	{`\p{Assigned}`, ``},
	{`\p{^Assigned}`, ``},

	// Hex, octal.
	{`[\012-\234]\141`, `cat{cc{0xa-0x9c}lit{a}}`},
	{`[\x{41}-\x7a]\x61`, `cat{cc{0x41-0x7a}lit{a}}`},

	// More interesting regular expressions.
	{`a{,2}`, `str{a{,2}}`},
	{`\.\^\$\\`, `str{.^$\}`},
	{`[a-zABC]`, `cc{0x41-0x43 0x61-0x7a}`},
	{`[^a]`, `cc{0x0-0x60 0x62-0x10ffff}`},
	{`[α-ε☺]`, `cc{0x3b1-0x3b5 0x263a}`}, // utf-8
	{`a*{`, `cat{star{lit{a}}lit{{}}`},

	// Test precedences
	{`(?:ab)*`, `star{str{ab}}`},
	{`(ab)*`, `star{cap{str{ab}}}`},
	{`ab|cd`, `alt{str{ab}str{cd}}`},
	{`a(b|c)d`, `cat{lit{a}cap{cc{0x62-0x63}}lit{d}}`},

	// Test flattening.
	{`(?:a)`, `lit{a}`},
	{`(?:ab)(?:cd)`, `str{abcd}`},
	{`(?:a+b+)(?:c+d+)`, `cat{plus{lit{a}}plus{lit{b}}plus{lit{c}}plus{lit{d}}}`},
	{`(?:a+|b+)|(?:c+|d+)`, `alt{plus{lit{a}}plus{lit{b}}plus{lit{c}}plus{lit{d}}}`},
	{`(?:a|b)|(?:c|d)`, `cc{0x61-0x64}`},
	{`a|.`, `dot{}`},
	{`.|a`, `dot{}`},
	{`(?:[abc]|A|Z|hello|world)`, `alt{cc{0x41 0x5a 0x61-0x63}str{hello}str{world}}`},
	{`(?:[abc]|A|Z)`, `cc{0x41 0x5a 0x61-0x63}`},

	// Test Perl quoted literals
	{`\Q+|*?{[\E`, `str{+|*?{[}`},
	{`\Q+\E+`, `plus{lit{+}}`},
	{`\Qab\E+`, `cat{lit{a}plus{lit{b}}}`},
	{`\Q\\E`, `lit{\}`},
	{`\Q\\\E`, `str{\\}`},

	// Test Perl \A and \z
	{`(?m)^`, `bol{}`},
	{`(?m)$`, `eol{}`},
	{`(?-m)^`, `bot{}`},
	{`(?-m)$`, `eot{}`},
	{`(?m)\A`, `bot{}`},
	{`(?m)\z`, `eot{\z}`},
	{`(?-m)\A`, `bot{}`},
	{`(?-m)\z`, `eot{\z}`},

	// Test named captures
	{`(?P<name>a)`, `cap{name:lit{a}}`},
	{`(?<name>a)`, `cap{name:lit{a}}`},

	// Case-folded literals
	{`[Aa]`, `litfold{A}`},
	{`[\x{100}\x{101}]`, `litfold{Ā}`},
	{`[Δδ]`, `litfold{Δ}`},

	// Strings
	{`abcde`, `str{abcde}`},
	{`[Aa][Bb]cd`, `cat{strfold{AB}str{cd}}`},

	// Factoring.
	{`abc|abd|aef|bcx|bcy`, `alt{cat{lit{a}alt{cat{lit{b}cc{0x63-0x64}}str{ef}}}cat{str{bc}cc{0x78-0x79}}}`},
	{`ax+y|ax+z|ay+w`, `cat{lit{a}alt{cat{plus{lit{x}}lit{y}}cat{plus{lit{x}}lit{z}}cat{plus{lit{y}}lit{w}}}}`},

	// Bug fixes.
	{`(?:.)`, `dot{}`},
	{`(?:x|(?:xa))`, `cat{lit{x}alt{emp{}lit{a}}}`},
	{`(?:.|(?:.a))`, `cat{dot{}alt{emp{}lit{a}}}`},
	{`(?:A(?:A|a))`, `cat{lit{A}litfold{A}}`},
	{`(?:A|a)`, `litfold{A}`},
	{`A|(?:A|a)`, `litfold{A}`},
	{`(?s).`, `dot{}`},
	{`(?-s).`, `dnl{}`},
	{`(?:(?:^).)`, `cat{bol{}dot{}}`},
	{`(?-s)(?:(?:^).)`, `cat{bol{}dnl{}}`},
	{`[\s\S]a`, `cat{cc{0x0-0x10ffff}lit{a}}`},

	// RE2 prefix_tests
	{`abc|abd`, `cat{str{ab}cc{0x63-0x64}}`},
	{`a(?:b)c|abd`, `cat{str{ab}cc{0x63-0x64}}`},
	{`abc|abd|aef|bcx|bcy`,
		`alt{cat{lit{a}alt{cat{lit{b}cc{0x63-0x64}}str{ef}}}` +
			`cat{str{bc}cc{0x78-0x79}}}`},
	{`abc|x|abd`, `alt{str{abc}lit{x}str{abd}}`},
	{`(?i)abc|ABD`, `cat{strfold{AB}cc{0x43-0x44 0x63-0x64}}`},
	{`[ab]c|[ab]d`, `cat{cc{0x61-0x62}cc{0x63-0x64}}`},
	{`.c|.d`, `cat{dot{}cc{0x63-0x64}}`},
	{`x{2}|x{2}[0-9]`,
		`cat{rep{2,2 lit{x}}alt{emp{}cc{0x30-0x39}}}`},
	{`x{2}y|x{2}[0-9]y`,
		`cat{rep{2,2 lit{x}}alt{lit{y}cat{cc{0x30-0x39}lit{y}}}}`},
	{`a.*?c|a.*?b`,
		`cat{lit{a}alt{cat{nstar{dot{}}lit{c}}cat{nstar{dot{}}lit{b}}}}`},

	// Valid repetitions.
	{`((((((((((x{2}){2}){2}){2}){2}){2}){2}){2}){2}))`, ``},
	{`((((((((((x{1}){2}){2}){2}){2}){2}){2}){2}){2}){2})`, ``},

	// Valid nesting.
	{strings.Repeat("(", 999) + strings.Repeat(")", 999), ``},
	{strings.Repeat("(?:", 999) + strings.Repeat(")*", 999), ``},
	{"(" + strings.Repeat("|", 12345) + ")", ``}, // not nested at all
}

const testFlags = syntax.MatchNL | syntax.PerlX | syntax.UnicodeGroups

var foldcaseTests = []parseTest{
	{`AbCdE`, `strfold{ABCDE}`},
	{`[Aa]`, `litfold{A}`},
	{`a`, `litfold{A}`},
	{`A[F-g]`, `cat{litfold{A}cc{0x41-0x7a 0x17f 0x212a}}`}, // [Aa][A-z...]
	{`[[:upper:]]`, `cc{0x41-0x5a 0x61-0x7a 0x17f 0x212a}`},
	{`[[:lower:]]`, `cc{0x41-0x5a 0x61-0x7a 0x17f 0x212a}`},
}

var literalTests = []parseTest{
	{"(|)^$.[*+?]{5,10},\\", "str{(|)^$.[*+?]{5,10},\\}"},
}

var matchnlTests = []parseTest{
	{`.`, `dot{}`},
	{"\n", "lit{\n}"},
	{`[^a]`, `cc{0x0-0x60 0x62-0x10ffff}`},
	{`[a\n]`, `cc{0xa 0x61}`},
}

var nomatchnlTests = []parseTest{
	{`.`, `dnl{}`},
	{"\n", "lit{\n}"},
	{`[^a]`, `cc{0x0-0x9 0xb-0x60 0x62-0x10ffff}`},
	{`[a\n]`, `cc{0xa 0x61}`},
}

// dump prints a string representation of the regexp showing the structure explicitly.
func dump(re *syntax.Regexp) string {
	var b strings.Builder
	dumpRegexp(&b, re)
	return b.String()
}

var opNames = []string{
	syntax.OpNoMatch:        "no",
	syntax.OpEmptyMatch:     "emp",
	syntax.OpLiteral:        "lit",
	syntax.OpCharClass:      "cc",
	syntax.OpAnyCharNotNL:   "dnl",
	syntax.OpAnyChar:        "dot",
	syntax.OpBeginLine:      "bol",
	syntax.OpEndLine:        "eol",
	syntax.OpBeginText:      "bot",
	syntax.OpEndText:        "eot",
	syntax.OpWordBoundary:   "wb",
	syntax.OpNoWordBoundary: "nwb",
	syntax.OpCapture:        "cap",
	syntax.OpStar:           "star",
	syntax.OpPlus:           "plus",
	syntax.OpQuest:          "que",
	syntax.OpRepeat:         "rep",
	syntax.OpConcat:         "cat",
	syntax.OpAlternate:      "alt",
}

// dumpRegexp writes an encoding of the syntax tree for the regexp re to b.
func dumpRegexp(b *strings.Builder, re *syntax.Regexp) {
	if int(re.Op) >= len(opNames) || opNames[re.Op] == "" {
		b.WriteString(fmt.Sprintf("op%d", re.Op))
	} else {
		switch re.Op {
		default:
			b.WriteString(opNames[re.Op])
		case syntax.OpStar, syntax.OpPlus, syntax.OpQuest, syntax.OpRepeat:
			if re.Flags&syntax.NonGreedy != 0 {
				b.WriteByte('n')
			}
			b.WriteString(opNames[re.Op])
		case syntax.OpLiteral:
			if len(re.Rune) > 1 {
				b.WriteString("str")
			} else {
				b.WriteString("lit")
			}
			if re.Flags&syntax.FoldCase != 0 {
				for _, r := range re.Rune {
					if unicode.SimpleFold(r) != r {
						b.WriteString("fold")
						break
					}
				}
			}
		}
	}
	b.WriteByte('{')
	switch re.Op {
	case syntax.OpEndText:
		if re.Flags&syntax.WasDollar == 0 {
			b.WriteString(`\z`)
		}
	case syntax.OpLiteral:
		for _, r := range re.Rune {
			b.WriteRune(r)
		}
	case syntax.OpConcat, syntax.OpAlternate:
		for _, sub := range re.Sub {
			dumpRegexp(b, sub)
		}
	case syntax.OpStar, syntax.OpPlus, syntax.OpQuest:
		dumpRegexp(b, re.Sub[0])
	case syntax.OpRepeat:
		b.WriteString(fmt.Sprintf("%d,%d ", re.Min, re.Max))
		dumpRegexp(b, re.Sub[0])
	case syntax.OpCapture:
		if re.Name != "" {
			b.WriteString(re.Name)
			b.WriteByte(':')
		}
		dumpRegexp(b, re.Sub[0])
	case syntax.OpCharClass:
		sep := ""
		for i := 0; i < len(re.Rune); i += 2 {
			b.WriteString(sep)
			sep = " "
			lo := re.Rune[i]
			hi := re.Rune[i+1]
			if lo == hi {
				b.WriteString(fmt.Sprintf("%#x", lo))
			} else {
				b.WriteString(fmt.Sprintf("%#x-%#x", lo, hi))
			}
		}
	}
	b.WriteByte('}')
}

func mkCharClass(f func(rune) bool) string {
	re := &syntax.Regexp{Op: syntax.OpCharClass}
	lo := rune(-1)
	for i := rune(0); i <= unicode.MaxRune; i++ {
		if f(i) {
			if lo < 0 {
				lo = i
			}
		} else {
			if lo >= 0 {
				re.Rune = append(re.Rune, lo, i-1)
				lo = -1
			}
		}
	}
	if lo >= 0 {
		re.Rune = append(re.Rune, lo, unicode.MaxRune)
	}
	return dump(re)
}

func isUpperFold(r rune) bool {
	if unicode.IsUpper(r) {
		return true
	}
	c := unicode.SimpleFold(r)
	for c != r {
		if unicode.IsUpper(c) {
			return true
		}
		c = unicode.SimpleFold(c)
	}
	return false
}

func testParseDump(name string, tests []parseTest, flags syntax.Flags) {
	for _, tt := range tests {
		re, err := syntax.Parse(tt.Regexp, flags)
		if err != nil {
			fmt.Printf("%s %#q: %v\n", name, tt.Regexp, err)
			continue
		}
		d := dump(re)
		if len(tt.Regexp) > 100 {
			fmt.Printf("%s len %d: %d %v %d %d\n", name, len(tt.Regexp), len(d), d == tt.Dump || tt.Dump == "",
				re.MaxCap(), len(re.CapNames()))
			continue
		}
		s := re.String()
		nre, err := syntax.Parse(s, flags)
		same := err == nil && dump(nre) == d && nre.String() == s && nre.Equal(re)
		fmt.Printf("%s %#q: %s %v %#q %v %v\n", name, tt.Regexp, d, d == tt.Dump || tt.Dump == "", s, same,
			re.Simplify().String())
	}
}

var invalidRegexps = []string{
	`(`,
	`)`,
	`(a`,
	`a)`,
	`(a))`,
	`(a|b|`,
	`a|b|)`,
	`(a|b|))`,
	`(a|b`,
	`a|b)`,
	`(a|b))`,
	`[a-z`,
	`([a-z)`,
	`[a-z)`,
	`([a-z]))`,
	`x{1001}`,
	`x{9876543210}`,
	`x{2,1}`,
	`x{1,9876543210}`,
	`x{0,1001}`,    // added: a maximum above 1000 with a valid minimum
	`x{1000,1001}`, // added
	"\xff",         // Invalid UTF-8
	"[\xff]",
	"[\\\xff]",
	"\\\xff",
	`(?P<name>a`,
	`(?P<name>`,
	`(?P<name`,
	`(?P<x y>a)`,
	`(?P<>a)`,
	`(?<name>a`,
	`(?<name>`,
	`(?<name`,
	`(?<x y>a)`,
	`(?<>a)`,
	`[a-Z]`,
	`(?i)[a-Z]`,
	`\Q\E*`,
	`a{100000}`,  // too much repetition
	`a{100000,}`, // too much repetition
	"((((((((((x{2}){2}){2}){2}){2}){2}){2}){2}){2}){2})",    // too much repetition
	strings.Repeat("(", 1000) + strings.Repeat(")", 1000),    // too deep
	strings.Repeat("(?:", 1000) + strings.Repeat(")*", 1000), // too deep
	"(" + strings.Repeat("(xx?)", 1000) + "){1000}",          // too long
	strings.Repeat("(xx?){1000}", 1000),                      // too long
	strings.Repeat(`\pL`, 27000),                             // too many runes
}

var onlyPerl = []string{
	`[a-b-c]`,
	`\Qabc\E`,
	`\Q*+?{[\E`,
	`\Q\\E`,
	`\Q\\\E`,
	`\Q\\\\E`,
	`\Q\\\\\E`,
	`(?:a)`,
	`(?P<name>a)`,
}

var onlyPOSIX = []string{
	"a++",
	"a**",
	"a?*",
	"a+*",
	"a{1}*",
	".{1}{2}.{3}",
}

func showErr(err error) string {
	if err == nil {
		return "<nil>"
	}
	var serr *syntax.Error
	if !errors.As(err, &serr) {
		return "not a *syntax.Error"
	}
	expr := serr.Expr
	if len(expr) > 40 {
		expr = fmt.Sprintf("%s...(%d)", expr[:40], len(expr))
	}
	return fmt.Sprintf("%q %q", serr.Code.String(), expr)
}

func parseInvalidRun() {
	for _, regexp := range invalidRegexps {
		_, err := syntax.Parse(regexp, syntax.Perl)
		_, err2 := syntax.Parse(regexp, syntax.POSIX)
		fmt.Println("invalid", showErr(err), showErr(err2))
	}
	for _, regexp := range onlyPerl {
		_, err := syntax.Parse(regexp, syntax.Perl)
		_, err2 := syntax.Parse(regexp, syntax.POSIX)
		fmt.Println("onlyPerl", showErr(err), showErr(err2))
	}
	for _, regexp := range onlyPOSIX {
		_, err := syntax.Parse(regexp, syntax.Perl)
		_, err2 := syntax.Parse(regexp, syntax.POSIX)
		fmt.Println("onlyPOSIX", showErr(err), showErr(err2))
	}
}

type stringTest struct {
	re  string
	out string
}

var stringTests = []stringTest{
	{`x(?i:ab*c|d?e)1`, `x(?i:AB*C|D?E)1`},
	{`x(?i:ab*cd?e)1`, `x(?i:AB*CD?E)1`},
	{`0(?i:ab*c|d?e)1`, `(?i:0(?:AB*C|D?E)1)`},
	{`0(?i:ab*cd?e)1`, `(?i:0AB*CD?E1)`},
	{`x(?i:ab*c|d?e)`, `x(?i:AB*C|D?E)`},
	{`x(?i:ab*cd?e)`, `x(?i:AB*CD?E)`},
	{`0(?i:ab*c|d?e)`, `(?i:0(?:AB*C|D?E))`},
	{`0(?i:ab*cd?e)`, `(?i:0AB*CD?E)`},
	{`(?i:ab*c|d?e)1`, `(?i:(?:AB*C|D?E)1)`},
	{`(?i:ab*cd?e)1`, `(?i:AB*CD?E1)`},
	{`(?i:ab)[123](?i:cd)`, `(?i:AB[1-3]CD)`},
	{`(?i:ab*c|d?e)`, `(?i:AB*C|D?E)`},
	{`[Aa][Bb]`, `(?i:AB)`},
	{`[Aa][Bb]*[Cc]`, `(?i:AB*C)`},
	{`A(?:[Bb][Cc]|[Dd])[Zz]`, `A(?i:(?:BC|D)Z)`},
	{`[Aa](?:[Bb][Cc]|[Dd])Z`, `(?i:A(?:BC|D))Z`},
}

type simplifyTest struct {
	Regexp string
	Simple string
}

var simplifyTests = []simplifyTest{
	// Already-simple constructs
	{`a`, `a`},
	{`ab`, `ab`},
	{`a|b`, `[ab]`},
	{`ab|cd`, `ab|cd`},
	{`(ab)*`, `(ab)*`},
	{`(ab)+`, `(ab)+`},
	{`(ab)?`, `(ab)?`},
	{`.`, `(?s:.)`},
	{`^`, `(?m:^)`},
	{`$`, `(?m:$)`},
	{`[ac]`, `[ac]`},
	{`[^ac]`, `[^ac]`},

	// Posix character classes
	{`[[:alnum:]]`, `[0-9A-Za-z]`},
	{`[[:alpha:]]`, `[A-Za-z]`},
	{`[[:blank:]]`, `[\t ]`},
	{`[[:cntrl:]]`, `[\x00-\x1f\x7f]`},
	{`[[:digit:]]`, `[0-9]`},
	{`[[:graph:]]`, `[!-~]`},
	{`[[:lower:]]`, `[a-z]`},
	{`[[:print:]]`, `[ -~]`},
	{`[[:punct:]]`, "[!-/:-@\\[-`\\{-~]"},
	{`[[:space:]]`, `[\t-\r ]`},
	{`[[:upper:]]`, `[A-Z]`},
	{`[[:xdigit:]]`, `[0-9A-Fa-f]`},

	// Perl character classes
	{`\d`, `[0-9]`},
	{`\s`, `[\t\n\f\r ]`},
	{`\w`, `[0-9A-Z_a-z]`},
	{`\D`, `[^0-9]`},
	{`\S`, `[^\t\n\f\r ]`},
	{`\W`, `[^0-9A-Z_a-z]`},
	{`[\d]`, `[0-9]`},
	{`[\s]`, `[\t\n\f\r ]`},
	{`[\w]`, `[0-9A-Z_a-z]`},
	{`[\D]`, `[^0-9]`},
	{`[\S]`, `[^\t\n\f\r ]`},
	{`[\W]`, `[^0-9A-Z_a-z]`},

	// Posix repetitions
	{`a{1}`, `a`},
	{`a{2}`, `aa`},
	{`a{5}`, `aaaaa`},
	{`a{0,1}`, `a?`},
	{`(a){0,2}`, `(?:(a)(a)?)?`},
	{`(a){0,4}`, `(?:(a)(?:(a)(?:(a)(a)?)?)?)?`},
	{`(a){2,6}`, `(a)(a)(?:(a)(?:(a)(?:(a)(a)?)?)?)?`},
	{`a{0,2}`, `(?:aa?)?`},
	{`a{0,4}`, `(?:a(?:a(?:aa?)?)?)?`},
	{`a{2,6}`, `aa(?:a(?:a(?:aa?)?)?)?`},
	{`a{0,}`, `a*`},
	{`a{1,}`, `a+`},
	{`a{2,}`, `aa+`},
	{`a{5,}`, `aaaaa+`},

	// Test that operators simplify their arguments.
	{`(?:a{1,}){1,}`, `a+`},
	{`(a{1,}b{1,})`, `(a+b+)`},
	{`a{1,}|b{1,}`, `a+|b+`},
	{`(?:a{1,})*`, `(?:a+)*`},
	{`(?:a{1,})+`, `a+`},
	{`(?:a{1,})?`, `(?:a+)?`},
	{``, `(?:)`},
	{`a{0}`, `(?:)`},

	// Character class simplification
	{`[ab]`, `[ab]`},
	{`[abc]`, `[a-c]`},
	{`[a-za-za-z]`, `[a-z]`},
	{`[A-Za-zA-Za-z]`, `[A-Za-z]`},
	{`[ABCDEFGH]`, `[A-H]`},
	{`[AB-CD-EF-GH]`, `[A-H]`},
	{`[W-ZP-XE-R]`, `[E-Z]`},
	{`[a-ee-gg-m]`, `[a-m]`},
	{`[a-ea-ha-m]`, `[a-m]`},
	{`[a-ma-ha-e]`, `[a-m]`},
	{`[a-zA-Z0-9 -~]`, `[ -~]`},

	// Empty character classes
	{`[^[:cntrl:][:^cntrl:]]`, `[^\x00-\x{10FFFF}]`},

	// Full character classes
	{`[[:cntrl:][:^cntrl:]]`, `(?s:.)`},

	// Unicode case folding.
	{`(?i)A`, `(?i:A)`},
	{`(?i)a`, `(?i:A)`},
	{`(?i)[A]`, `(?i:A)`},
	{`(?i)[a]`, `(?i:A)`},
	{`(?i)K`, `(?i:K)`},
	{`(?i)k`, `(?i:K)`},
	{`(?i)\x{212a}`, "(?i:K)"},
	{`(?i)[K]`, "[KkK]"},
	{`(?i)[k]`, "[KkK]"},
	{`(?i)[\x{212a}]`, "[KkK]"},
	{`(?i)[a-z]`, "[A-Za-zſK]"},
	{`(?i)[\x00-\x{FFFD}]`, "[\\x00-�]"},
	{`(?i)[\x00-\x{10FFFF}]`, `(?s:.)`},

	// Empty string as a regular expression.
	{`(a|b|c|)`, `([a-c]|(?:))`},
	{`(a|b|)`, `([ab]|(?:))`},
	{`(|)`, `()`},
	{`a()`, `a()`},
	{`(()|())`, `(()|())`},
	{`(a|)`, `(a|(?:))`},
	{`ab()cd()`, `ab()cd()`},
	{`()`, `()`},
	{`()*`, `()*`},
	{`()+`, `()+`},
	{`()?`, `()?`},
	{`(){0}`, `(?:)`},
	{`(){1}`, `()`},
	{`(){1,}`, `()+`},
	{`(){0,2}`, `(?:()()?)?`},
}

var progTests = []string{"a", "[A-M][n-z]", "", "a?", "a??", "a+", "a+?", "a*", "a*?", "a+b+", "(a+)(b+)", "a+|b+",
	"A[Aa]", "(?:(?:^).)", "(?:|a)+", "(?:|a)*", `(?i)k\x{212a}ſ`, `\bx\B$`, "[^a]日+", `(?s).`}

func syntaxRun() {
	testParseDump("parse", parseTests, testFlags)
	testParseDump("foldcase", foldcaseTests, syntax.FoldCase)
	testParseDump("literal", literalTests, syntax.Literal)
	testParseDump("matchnl", matchnlTests, syntax.MatchNL)
	testParseDump("nomatchnl", nomatchnlTests, 0)
	parseInvalidRun()
	for _, tt := range stringTests {
		re, err := syntax.Parse(tt.re, syntax.Perl)
		out := re.String()
		fmt.Printf("string %#q %#q %v %v\n", tt.re, out, out == tt.out, err)
	}
	// String escapes a - at either end of a range, and folding reaches the last code point that folds.
	for _, expr := range []string{`[!--]`, `[--/]`, `[+--]`, `[-]`, `[^-]`, `[^!--]`, `[^--/]`, `[a-]`, `(?i)[\x{1e943}]`, `(?i)\x{1e921}`} {
		re, err := syntax.Parse(expr, syntax.Perl)
		fmt.Printf("class %#q %#q %v %s\n", expr, re.String(), err, dump(re))
	}
	for _, tt := range simplifyTests {
		re, err := syntax.Parse(tt.Regexp, syntax.MatchNL|syntax.Perl&^syntax.OneLine)
		s := re.Simplify().String()
		fmt.Printf("simplify %#q %#q %v %v\n", tt.Regexp, s, s == tt.Simple, err)
	}
	for _, expr := range progTests {
		re, _ := syntax.Parse(expr, syntax.Perl)
		p, err := syntax.Compile(re.Simplify())
		prefix, complete := p.Prefix()
		fmt.Printf("prog %#q %v %q %v %d %d\n%s", expr, err, prefix, complete, p.StartCond(), p.NumCap, p.String())
		for i := range p.Inst {
			inst := &p.Inst[i]
			if inst.Op == syntax.InstRune || inst.Op == syntax.InstRune1 {
				fmt.Print(" ", inst.String(), ":", inst.MatchRune('a'), inst.MatchRunePos('k'), inst.MatchRunePos('K'),
					inst.MatchRune('日'))
			}
			if inst.Op == syntax.InstEmptyWidth {
				fmt.Print(" ", inst, ":", inst.MatchEmptyWidth(-1, 'x'), inst.MatchEmptyWidth('x', ' '),
					inst.MatchEmptyWidth('x', 'y'), inst.MatchEmptyWidth('\n', -1))
			}
		}
		fmt.Println()
	}
	for op := syntax.Op(0); op <= 20; op++ {
		fmt.Print(op, " ")
	}
	fmt.Println(syntax.Op(128), syntax.Op(200))
	for op := syntax.InstOp(0); op <= 11; op++ {
		fmt.Printf("%v|%s|%d ", op, op.String(), op)
	}
	fmt.Println()
	runes := []rune{-1, 'a', 'Z', '0', '_', ' ', '\n', 'é', '日'}
	for _, r1 := range runes {
		for _, r2 := range runes {
			fmt.Print(syntax.EmptyOpContext(r1, r2), " ")
		}
		fmt.Println(syntax.IsWordChar(r1))
	}
	re, _ := syntax.Parse(`(a)(?P<x>b(c))|(?P<y>d)`, syntax.Perl)
	re2, _ := syntax.Parse(`(a)(?P<x>b(c))|(?P<y>d)`, syntax.Perl)
	re3, _ := syntax.Parse(`(a)(?P<x>b(c))|(?P<z>d)`, syntax.Perl)
	fmt.Printf("%q %d %v %v %v\n", re.CapNames(), re.MaxCap(), re.Equal(re2), re.Equal(re3), re.Equal(nil))
	fmt.Println(re, re.Op, re.Flags, len(re.Sub), re.Sub[0].Op, re.Sub[0].Sub[1].Name, re.Sub[0].Sub[1].Cap)
	_, err := syntax.Parse(`a{2,1}`, syntax.Perl)
	fmt.Println(err)
	fmt.Println(syntax.ErrMissingBracket, syntax.ErrLarge.String(), syntax.Perl, syntax.POSIX, syntax.MatchNL)
}

func main() {
	for _, test := range findTests {
		runFindTest(test)
	}
	compileTests()
	mustCompileTests()
	replaceTestsRun()
	metaTestsRun()
	subexpRun()
	splitRun()
	expandRun()
	miscRun()
	concurrentRun()
	syntaxRun()
}
