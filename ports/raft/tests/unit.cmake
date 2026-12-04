# Builds the test binary of an upstream package with go test -c, runs the tests that its translation
# lists, runs the translation's test binary, and fails unless both write the same stdout, after
# <name>/normalize.cmake, and exit with the same code.
#
# -DGO=<go> -DPACKAGE_DIR=<dir>: the upstream package, whose directory both binaries run in.
# -DGO_PROGRAM=<file>: the Go test binary to build.
# -DPROGRAM=<file>: the C++ test binary.
# -DMAIN=<file>: the translated test main, whose InternalTest names select the Go tests.
# -DNORMALIZE=<file>: the normalization of both outputs.
# -DTIMEOUT=<seconds>: run limit of each side.

set(ENV{GOTOOLCHAIN} local)
execute_process(
  COMMAND "${GO}" test -c -o "${GO_PROGRAM}" .
  WORKING_DIRECTORY "${PACKAGE_DIR}"
  RESULT_VARIABLE build_result
  ERROR_VARIABLE build_error
  TIMEOUT 600)
if(NOT build_result EQUAL 0)
  message(FATAL_ERROR "go test -c failed (${build_result}):\n${build_error}")
endif()

file(READ "${MAIN}" main)
string(REGEX MATCHALL "InternalTest\\{\"([A-Za-z0-9_]+)\"" entries "${main}")
set(names "")
foreach(entry IN LISTS entries)
  string(REGEX REPLACE "InternalTest\\{\"([A-Za-z0-9_]+)\"" "\\1" name "${entry}")
  list(APPEND names "${name}")
endforeach()
list(JOIN names "|" run)

foreach(side go cpp)
  if(side STREQUAL "go")
    set(command "${GO_PROGRAM}" -test.v "-test.run=^(${run})$")
  else()
    set(command "${PROGRAM}" -test.v)
  endif()
  execute_process(
    COMMAND ${command}
    WORKING_DIRECTORY "${PACKAGE_DIR}"
    RESULT_VARIABLE ${side}_exitcode
    OUTPUT_VARIABLE ${side}_stdout
    ERROR_VARIABLE ${side}_stderr
    TIMEOUT ${TIMEOUT})
  set(stdout "${${side}_stdout}")
  include("${NORMALIZE}")
  set(${side}_stdout "${stdout}")
endforeach()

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
