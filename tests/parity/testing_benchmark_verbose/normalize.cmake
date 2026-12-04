# A translated program has no source positions, so a log line starts with "???:1: " where Go writes
# the file and line of the call. The GOMAXPROCS suffix of a benchmark's name, which is left out when
# it is 1, the padding that aligns the names, a test's duration, and the CPU's name depend on the
# machine and on timing. The memory that a benchmark allocates depends on the implementation, so a
# count is kept only when it is 0, and a benchmark that allocates must report it.
string(REGEX REPLACE "( *)[A-Za-z0-9_]+\\.go:[0-9]+: " "\\1???:1: " actual_stdout "${actual_stdout}")
string(REGEX REPLACE "(Benchmark[A-Za-z0-9_/#]*)-[0-9]+" "\\1" actual_stdout "${actual_stdout}")
string(REGEX REPLACE "(Benchmark[A-Za-z0-9_/#]*) +\t" "\\1\t" actual_stdout "${actual_stdout}")
string(REGEX REPLACE "\t *[1-9][0-9]* B/op\t *[1-9][0-9]* allocs/op" "\tN B/op\tN allocs/op" actual_stdout
       "${actual_stdout}")
string(REGEX REPLACE "\\([0-9]+\\.[0-9][0-9]s\\)" "(0.00s)" actual_stdout "${actual_stdout}")
string(REGEX REPLACE "cpu: [^\n]*" "cpu: CPU" actual_stdout "${actual_stdout}")
