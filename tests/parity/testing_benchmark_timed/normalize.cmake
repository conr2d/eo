# The GOMAXPROCS suffix of a benchmark's name, the padding that aligns the names, the iterations
# that fill the benchtime, a benchmark's ns/op, and the CPU's name depend on the machine and on
# timing.
string(REGEX REPLACE "(Benchmark[A-Za-z0-9_/#]*)-[0-9]+ *\t" "\\1-N\t" actual_stdout "${actual_stdout}")
string(REGEX REPLACE "(\n|\t) *[0-9]+\t *[0-9.]+ ns/op" "\\1N\tN ns/op" actual_stdout "${actual_stdout}")
string(REGEX REPLACE "cpu: [^\n]*" "cpu: CPU" actual_stdout "${actual_stdout}")
