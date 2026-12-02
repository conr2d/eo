package main

import (
	"fmt"
	"regexp"
	"regexp/syntax"
	"strings"
)

// Differential fuzzing of regexp and regexp/syntax: random patterns, valid and invalid, over random
// inputs with Unicode and invalid UTF-8, through every API. The first patterns print every result,
// and the rest print a digest of every result.

// A linear congruential generator, so that both programs draw the same values. The high bits have
// the longer periods.
var seed uint64 = 20261127

func next() uint64 {
	seed = seed*6364136223846793005 + 1442695040888963407
	return seed
}

func pick(m int) int {
	return int((next() >> 32) % uint64(m))
}

var atoms = []string{
	"a", "b", "c", "A", "B", "k", "K", "s", "S", "\u212a", "\u017f", "é", "É", "日", "本", "ǅ", "σ", "Σ", "ς",
	"\n", " ", "_", "1", "x", "-",
	".", "^", "$", `\b`, `\B`, `\A`, `\z`, `\d`, `\w`, `\s`, `\D`, `\W`, `\S`,
	`\pL`, `\p{Greek}`, `\PN`, `\p{^Lu}`, `\pZ`, `\p{Han}`, `\p{Any}`, `\p{Lu}`, `\p{Latin}`, `\p{Nd}`, `\p{Cased_Letter}`,
	`[a-c]`, `[^a]`, `[^\n]`, `[[:alpha:]]`, `[[:^digit:]]`, `[\x{100}-\x{17f}]`, `[a-zA-Z_]`, `[\pL\d]`, `[^\PL]`,
	`[kK]`, `[Ss]`, `[aA][bB]`, `[^[:space:]]`, `[.]`, `[-a]`, `[a-]`, `[]a]`, `[\]]`,
	`\x41`, `\x{65e5}`, `\101`, `\n`, `\t`, `\.`, `\*`, `\Q.*\E`, `\Qa|b`, `\pS`, `\p{Sc}`,
	`(?i)`, `(?s)`, `(?m)`, `(?U)`, `(?-i)`, `(?i:k)`, `(?s:.)`, `(?m:^)`, `(?-m:$)`,
	`[!--]`, `[--/]`, `[+--]`, `[\x{1e900}-\x{1e943}]`, `\x{1e943}`, `(?i:\x{1e921})`, `[^\x{1e943}]`,
}

var invalid = []string{
	"(", ")", "[", "*", "+", "?", "{2,1}", `\`, `\8`, `\xZ`, "(?P<", "\xff", "[z-a]", `\p{Foo}`, "(?z)",
	"a**", "x{1001}", "(?P<n>", "(?P<>a)", "[[:foo:]]", `\C`, "\xc3", "[\xff]", `\pX`, "(?i", "a{2}{3}",
}

var repeats = []string{"*", "+", "?", "{0,2}", "{2}", "{1,}", "{0}", "{1,3}", "*?", "+?", "??", "{2,}?"}

var groupID = 0

// gen draws a random piece of a pattern. Each call is a statement of its own, so the pieces come
// from the generator in one order.
func gen(depth int) string {
	k := pick(20)
	switch {
	case k == 0:
		n := pick(len(invalid))
		return invalid[n]
	case k < 9 || depth >= 3:
		n := pick(len(atoms))
		return atoms[n]
	case k < 12:
		x := gen(depth + 1)
		y := gen(depth + 1)
		return x + y
	case k < 14:
		x := gen(depth + 1)
		y := gen(depth + 1)
		return x + "|" + y
	case k < 16:
		x := gen(depth + 1)
		n := pick(len(repeats))
		return x + repeats[n]
	case k < 17:
		x := gen(depth + 1)
		return "(" + x + ")"
	case k < 18:
		x := gen(depth + 1)
		return "(?:" + x + ")"
	case k < 19:
		groupID++
		id := groupID % 3
		x := gen(depth + 1)
		return fmt.Sprintf("(?P<n%d>%s)", id, x)
	default:
		x := gen(depth + 1)
		y := gen(depth + 1)
		n := pick(len(repeats))
		return "(" + x + "|" + y + ")" + repeats[n]
	}
}

func genPattern() string {
	n := 1 + pick(4)
	var b strings.Builder
	for i := 0; i < n; i++ {
		b.WriteString(gen(0))
	}
	return b.String()
}

var alphabet = []string{"a", "b", "c", "A", "k", "K", "\u212a", "s", "S", "\u017f", "é", "É", "日", "ǅ", "ǆ", "σ", "ς", "Σ",
	"\n", " ", "_", "1", "x", "-", ".", "\xff", "\xc3", "\xe6\x97", "ab", "aa", "bc", "\U0001e921", "\U0001e943", "!", "+"}

func genInput() string {
	n := pick(9)
	var b strings.Builder
	for i := 0; i < n; i++ {
		n := pick(len(alphabet))
		b.WriteString(alphabet[n])
	}
	return b.String()
}

func upper(s string) string {
	return "<" + strings.ToUpper(s) + ">"
}

func bang(b []byte) []byte {
	return append([]byte("!"), b...)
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

func showB(b []byte) string {
	if b == nil {
		return "nil"
	}
	return fmt.Sprintf("%q", b)
}

func showBB(bs [][]byte) string {
	if bs == nil {
		return "nil"
	}
	var sb strings.Builder
	for _, b := range bs {
		sb.WriteString(showB(b))
		sb.WriteString(fmt.Sprint(cap(b) - len(b)))
		sb.WriteString(",")
	}
	return sb.String()
}

// search writes the results of every search of re over s to sb.
func search(sb *strings.Builder, re *regexp.Regexp, s string) {
	b := []byte(s)
	m1 := re.MatchString(s)
	m2 := re.Match(b)
	m3 := re.MatchReader(strings.NewReader(s))
	loc := re.FindStringSubmatchIndex(s)
	fmt.Fprintf(sb, " %q: %v %v %v %v\n", s, m1, m2, m3, loc)
	rloc := re.FindReaderSubmatchIndex(strings.NewReader(s))
	bloc := re.FindSubmatchIndex(b)
	str := re.FindString(s)
	sub := re.FindStringSubmatch(s)
	fmt.Fprintf(sb, "  %v %v %q %q\n", rloc, bloc, str, sub)
	all := re.FindAllStringSubmatchIndex(s, -1)
	ball := re.FindAllIndex(b, 2)
	sall := re.FindAllString(s, -1)
	bs := showBB(re.FindAll(b, -1))
	fmt.Fprintf(sb, "  %v %v %q %s\n", all, ball, sall, bs)
	f := showB(re.Find(b))
	fs := showBB(re.FindSubmatch(b))
	ss := re.FindAllStringSubmatch(s, 2)
	fmt.Fprintf(sb, "  %s %s %q\n", f, fs, ss)
	r1 := re.ReplaceAllString(s, "<$0|$1|${n1}|$$>")
	r2 := re.ReplaceAllLiteralString(s, "$1")
	r3 := re.ReplaceAllStringFunc(s, upper)
	split := re.Split(s, -1)
	split2 := re.Split(s, 2)
	fmt.Fprintf(sb, "  %q %q %q %q %q\n", r1, r2, r3, split, split2)
	b1 := showB(re.ReplaceAll(b, []byte("[$1]")))
	b2 := showB(re.ReplaceAllLiteral(b, nil))
	b3 := showB(re.ReplaceAllFunc(b, bang))
	fmt.Fprintf(sb, "  %s %s %s\n", b1, b2, b3)
	var dst []byte
	for _, m := range all {
		dst = re.ExpandString(dst, "$0:${1}:$n2;", s, m)
	}
	fmt.Fprintf(sb, "  %s\n", showB(dst))
}

func run(i int, verbose bool) {
	pattern := genPattern()
	var sb strings.Builder
	posix := pick(4) == 0
	fmt.Fprintf(&sb, "%d %q posix=%v\n", i, pattern, posix)
	var re *regexp.Regexp
	var err error
	if posix {
		re, err = regexp.CompilePOSIX(pattern)
	} else {
		re, err = regexp.Compile(pattern)
	}
	fmt.Fprintf(&sb, " %v %s\n", err, mustCompile(pattern, posix))
	flags := syntax.Perl
	if posix {
		flags = syntax.POSIX
	}
	tree, perr := syntax.Parse(pattern, flags)
	if perr == nil {
		simple := tree.Simplify()
		prog, cerr := syntax.Compile(simple)
		prefix, complete := prog.Prefix()
		fmt.Fprintf(&sb, " %q %q %d %q %v %v %d %d %d\n", tree.String(), simple.String(), tree.MaxCap(), tree.CapNames(),
			cerr, len(prog.Inst), prog.StartCond(), prog.NumCap, prog.Start)
		fmt.Fprintf(&sb, " %q %v\n", prefix, complete)
		if len(prog.Inst) <= 12 {
			sb.WriteString(prog.String())
		}
	}
	if err == nil {
		prefix, complete := re.LiteralPrefix()
		fmt.Fprintf(&sb, " %v %d %q %q %v %d\n", re, re.NumSubexp(), re.SubexpNames(), prefix, complete,
			re.SubexpIndex("n1"))
		longest := re.Copy()
		longest.Longest()
		for k := 0; k < 3; k++ {
			s := genInput()
			search(&sb, re, s)
			fmt.Fprintf(&sb, "  longest %v %v %q\n", longest.FindStringSubmatchIndex(s),
				longest.FindReaderSubmatchIndex(strings.NewReader(s)), longest.FindAllString(s, -1))
		}
		// A long input, for which the NFA runs where the backtracker would on a short one.
		longInput := strings.Repeat(genInput()+"z", 300)
		all := re.FindAllStringIndex(longInput, -1)
		fmt.Fprintf(&sb, " long %d %d %v %v", len(longInput), len(all), re.FindStringSubmatchIndex(longInput),
			longest.FindStringSubmatchIndex(longInput))
		if len(all) > 0 {
			fmt.Fprintf(&sb, " %v %v", all[0], all[len(all)-1])
		}
		sb.WriteString("\n")
	}
	if verbose {
		fmt.Print(sb.String())
		return
	}
	// FNV-1a of the results.
	out := sb.String()
	h := uint64(14695981039346656037)
	for j := 0; j < len(out); j++ {
		h ^= uint64(out[j])
		h *= 1099511628211
	}
	fmt.Printf("%d %q %016x\n", i, pattern, h)
}

func main() {
	for i := 0; i < 2000; i++ {
		run(i, i < 100)
	}
}
