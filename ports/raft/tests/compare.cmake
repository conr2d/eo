# Builds and runs the Go program of a test, runs its C++ translation, and fails unless both write
# the same stdout and exit with the same code.
#
# -DGO=<go> -DTESTS_DIR=<dir> -DCASE_NAME=<name> -DGO_PROGRAM=<file>: build the Go side.
# -DPROGRAM=<file>: the C++ executable.
# -DTIMEOUT=<seconds>: run limit of each side.

set(ENV{GOTOOLCHAIN} local)
execute_process(
  COMMAND "${GO}" build -o "${GO_PROGRAM}" "./${CASE_NAME}"
  WORKING_DIRECTORY "${TESTS_DIR}"
  RESULT_VARIABLE build_result
  ERROR_VARIABLE build_error
  TIMEOUT 600)
if(NOT build_result EQUAL 0)
  message(FATAL_ERROR "go build failed (${build_result}):\n${build_error}")
endif()

foreach(side go cpp)
  if(side STREQUAL "go")
    set(program "${GO_PROGRAM}")
  else()
    set(program "${PROGRAM}")
  endif()
  execute_process(
    COMMAND "${program}"
    WORKING_DIRECTORY "${TESTS_DIR}/${CASE_NAME}"
    RESULT_VARIABLE ${side}_exitcode
    OUTPUT_VARIABLE ${side}_stdout
    ERROR_VARIABLE ${side}_stderr
    TIMEOUT ${TIMEOUT})
endforeach()

# A test may rewrite the stdout of both sides with <name>/normalize.cmake, which reads and sets the
# variable stdout.
if(EXISTS "${TESTS_DIR}/${CASE_NAME}/normalize.cmake")
  foreach(side go cpp)
    set(stdout "${${side}_stdout}")
    include("${TESTS_DIR}/${CASE_NAME}/normalize.cmake")
    set(${side}_stdout "${stdout}")
  endforeach()
endif()

set(details "")
if(NOT go_exitcode STREQUAL cpp_exitcode)
  string(APPEND details "exit code: Go ${go_exitcode}, C++ ${cpp_exitcode}\n")
endif()
if(NOT go_stdout STREQUAL cpp_stdout)
  string(APPEND details "stdout differs\n--- Go\n${go_stdout}--- C++\n${cpp_stdout}---\n")
endif()
if(NOT details STREQUAL "")
  message(FATAL_ERROR "${details}--- Go stderr\n${go_stderr}--- C++ stderr\n${cpp_stderr}")
endif()
