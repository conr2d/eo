# A translated program has no source positions, so a log line starts with "???:1: " where Go writes
# the file and line of the call. The GOMAXPROCS suffix of a benchmark's name, which is left out when
# it is 1, the padding that aligns the names, a benchmark's ns/op, and the CPU's name depend on the
# machine and on timing.
string(REGEX REPLACE "(\n *)[A-Za-z0-9_]+\\.go:[0-9]+: " "\\1???:1: " actual_stdout "${actual_stdout}")
string(REGEX REPLACE "(Benchmark[A-Za-z0-9_/#]*)-[0-9]+" "\\1" actual_stdout "${actual_stdout}")
string(REGEX REPLACE "(Benchmark[A-Za-z0-9_/#]*) +\t" "\\1\t" actual_stdout "${actual_stdout}")
string(REGEX REPLACE "\t *[0-9.]+ ns/op" "\tN ns/op" actual_stdout "${actual_stdout}")
string(REGEX REPLACE "cpu: [^\n]*" "cpu: CPU" actual_stdout "${actual_stdout}")
