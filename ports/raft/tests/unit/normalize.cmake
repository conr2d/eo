# Rewrites what the translation cannot reproduce in the output of both sides: the source position
# that testing prefixes a log line with, which the translation writes as "???:1: ", testify's error
# trace, which is empty in the translation, the durations of the tests, and the spacing of protobuf
# text.
string(REGEX REPLACE "[A-Za-z0-9_]+\\.go:[0-9]+: " "???:1: " stdout "${stdout}")
string(REGEX REPLACE "Error Trace:\t[^\n]*" "Error Trace:\t" stdout "${stdout}")
string(REGEX REPLACE "\\([0-9]+\\.[0-9][0-9]s\\)" "(0.00s)" stdout "${stdout}")
# Go's text format of a protobuf message writes a second space between fields when a hash of the
# program binary is odd, which the translation does not.
string(REGEX REPLACE "([0-9A-Za-z\"}])  ([A-Za-z_]+:)" "\\1 \\2" stdout "${stdout}")

# TestProposal and TestProposalByProxy log each peer without a log as they range over the network's
# map of peers, whose order Go picks at random, so the peer's ID is dropped from those lines.
string(REGEX REPLACE "(#[0-9]+: peer )[0-9]+( empty log)" "\\1N\\2" stdout "${stdout}")

# TestNodeProposeAddDuplicateNode and TestNodeProposeAddLearnerNode log each Ready that their
# goroutine receives. How the node batches entries into Readys depends on how the goroutines are
# scheduled, and whether TestNodeProposeAddLearnerNode's goroutine takes one more Ready before it
# stops depends on which ready case its select picks, in Go as in the translation, so their logs
# differ from run to run on either side. TestConfChangeQuick, of package confchange, logs its first
# runs, whose changes testing/quick generates from a source that it seeds with the time. The logs are
# dropped, and the tests' results are still compared.
foreach(test TestNodeProposeAddDuplicateNode TestNodeProposeAddLearnerNode TestConfChangeQuick)
  set(run_line "=== RUN   ${test}\n")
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
endforeach()

# TestRawNodeStep runs a subtest for each message type as it ranges over pb.MessageType_name, a map
# whose order Go picks at random, so the subtests' RUN lines and their PASS lines are each sorted by
# name.
foreach(pattern "=== RUN   TestRawNodeStep/[A-Za-z]+\n" "    --- PASS: TestRawNodeStep/[A-Za-z]+ \\(0\\.00s\\)\n")
  string(REGEX MATCH "(${pattern})+" block "${stdout}")
  if(block)
    string(REGEX MATCHALL "${pattern}" lines "${block}")
    list(SORT lines)
    list(JOIN lines "" sorted)
    string(REPLACE "${block}" "${sorted}" stdout "${stdout}")
  endif()
endforeach()
