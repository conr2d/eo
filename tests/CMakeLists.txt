# Tests that run a Go program against the upstream packages and its C++ translation against the
# ported ones, and compare their output. See README.md in this directory.

find_program(RAFT_GO_EXECUTABLE go REQUIRED)

set(RAFT_TEST_MODULE github.com/conr2d/raft/tests)
file(MAKE_DIRECTORY ${RAFT_INCLUDE_DIR}/${RAFT_TEST_MODULE})

# The translation of the datadriven package that the tests share, in datadriven/cpp.
file(CREATE_LINK ${CMAKE_CURRENT_SOURCE_DIR}/datadriven/cpp ${RAFT_INCLUDE_DIR}/${RAFT_TEST_MODULE}/datadriven SYMBOLIC)
file(GLOB datadriven_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/datadriven/cpp/*.cpp)
add_library(raft_test_datadriven STATIC ${datadriven_sources})
target_link_libraries(raft_test_datadriven PUBLIC raft)

# raft_add_test(<name> [TIMEOUT <seconds>] [VARIANT <variant>] [SOURCES <file>...]
#             [DEFINITIONS <definition>...])
#
# <name>/main.go is the Go program. Its translation is in <name>/cpp, which mirrors the Go package
# tree, because go build rejects .cpp files in a package directory. A VARIANT is another build of the
# same test, the target raft_test_<name>-<variant> and the test <name>-<variant>, which also compiles
# SOURCES with DEFINITIONS.
function(raft_add_test name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "TIMEOUT;VARIANT" "SOURCES;DEFINITIONS")
  if(NOT arg_TIMEOUT)
    set(arg_TIMEOUT 60)
  endif()
  set(test ${name})
  if(arg_VARIANT)
    string(APPEND test -${arg_VARIANT})
  endif()

  set(case_dir ${CMAKE_CURRENT_SOURCE_DIR}/${name})
  file(GLOB_RECURSE case_sources CONFIGURE_DEPENDS ${case_dir}/cpp/*.cpp)
  file(CREATE_LINK ${case_dir}/cpp ${RAFT_INCLUDE_DIR}/${RAFT_TEST_MODULE}/${name} SYMBOLIC)
  add_executable(raft_test_${test} ${case_sources} ${arg_SOURCES})
  target_link_libraries(raft_test_${test} PRIVATE raft raft_test_datadriven eo::main)
  target_compile_definitions(raft_test_${test} PRIVATE ${arg_DEFINITIONS})

  add_test(
    NAME ${test}
    COMMAND
      ${CMAKE_COMMAND}
      -DGO=${RAFT_GO_EXECUTABLE}
      -DTESTS_DIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DCASE_NAME=${name}
      -DGO_PROGRAM=${CMAKE_CURRENT_BINARY_DIR}/${test}-go
      -DPROGRAM=$<TARGET_FILE:raft_test_${test}>
      -DTIMEOUT=${arg_TIMEOUT}
      -P
      ${CMAKE_CURRENT_SOURCE_DIR}/compare.cmake)
endfunction()

raft_add_test(quorum)
raft_add_test(raftpb TIMEOUT 120)
raft_add_test(tracker TIMEOUT 120)
raft_add_test(confchange TIMEOUT 120)
