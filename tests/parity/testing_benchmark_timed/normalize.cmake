# The GOMAXPROCS suffix of a benchmark's name, which is left out when it is 1, the padding that
# aligns the names, the iterations that fill the benchtime, a benchmark's ns/op, and the CPU's name
# depend on the machine and on timing.
string(REGEX REPLACE "(Benchmark[A-Za-z0-9_/#]*)-[0-9]+" "\\1" actual_stdout "${actual_stdout}")
string(REGEX REPLACE "(Benchmark[A-Za-z0-9_/#]*) +\t" "\\1\t" actual_stdout "${actual_stdout}")
string(REGEX REPLACE "(\n|\t) *[0-9]+\t *[0-9.]+ ns/op" "\\1N\tN ns/op" actual_stdout "${actual_stdout}")
string(REGEX REPLACE "cpu: [^\n]*" "cpu: CPU" actual_stdout "${actual_stdout}")
