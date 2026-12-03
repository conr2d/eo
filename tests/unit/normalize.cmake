# Rewrites what the translation cannot reproduce in the output of both sides: the source position
# that testing prefixes a log line with, which the translation writes as "???:1: ", testify's error
# trace, which is empty in the translation, and the durations of the tests.
string(REGEX REPLACE "[A-Za-z0-9_]+\\.go:[0-9]+: " "???:1: " stdout "${stdout}")
string(REGEX REPLACE "Error Trace:\t[^\n]*" "Error Trace:\t" stdout "${stdout}")
string(REGEX REPLACE "\\([0-9]+\\.[0-9][0-9]s\\)" "(0.00s)" stdout "${stdout}")

# TestNodeProposeAddDuplicateNode logs each Ready that its goroutine receives, and how the node
# batches entries into Readys depends on how the goroutines are scheduled, in Go as in the
# translation, so its log differs from run to run on either side. The log is dropped, and the
# test's result is still compared.
set(run_line "=== RUN   TestNodeProposeAddDuplicateNode\n")
string(FIND "${stdout}" "${run_line}" run_begin)
if(NOT run_begin EQUAL -1)
  string(LENGTH "${run_line}" run_length)
  math(EXPR log_begin "${run_begin} + ${run_length}")
  string(SUBSTRING "${stdout}" ${log_begin} -1 rest)
  string(FIND "${rest}" "--- " log_end)
  if(NOT log_end EQUAL -1)
    string(SUBSTRING "${stdout}" 0 ${log_begin} head)
    string(SUBSTRING "${rest}" ${log_end} -1 tail)
    set(stdout "${head}${tail}")
  endif()
endif()
