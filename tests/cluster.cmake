# Builds a harness, the cluster test, cluster/main.go, or the chaos test, chaos/main.go, and the Go
# node program, cluster/node, and runs the harness with the Go node and its C++ translation. It fails
# unless the test passes.
#
# -DGO=<go> -DTESTS_DIR=<dir> -DBINARY_DIR=<dir>: build the Go programs into BINARY_DIR.
# -DHARNESS=<cluster|chaos>: the harness, cluster by default.
# -DPROGRAM=<file>: the C++ node.
# -DARGS=<arg;...>: the arguments of the test, such as -seeds.
# -DTIMEOUT=<seconds>: run limit.

set(ENV{GOTOOLCHAIN} local)
if(NOT HARNESS)
  set(HARNESS cluster)
endif()
file(MAKE_DIRECTORY "${BINARY_DIR}")
foreach(target ${HARNESS} cluster/node)
  string(REPLACE "/" "-" output "${target}")
  execute_process(
    COMMAND "${GO}" build -o "${BINARY_DIR}/${output}-go" "./${target}"
    WORKING_DIRECTORY "${TESTS_DIR}"
    RESULT_VARIABLE build_result
    ERROR_VARIABLE build_error
    TIMEOUT 600)
  if(NOT build_result EQUAL 0)
    message(FATAL_ERROR "go build ./${target} failed (${build_result}):\n${build_error}")
  endif()
endforeach()

execute_process(
  COMMAND "${BINARY_DIR}/${HARNESS}-go" -go "${BINARY_DIR}/cluster-node-go" -cpp "${PROGRAM}" ${ARGS}
  RESULT_VARIABLE exitcode
  OUTPUT_VARIABLE stdout
  ERROR_VARIABLE stderr
  TIMEOUT ${TIMEOUT})
message("${stdout}")
if(NOT exitcode EQUAL 0)
  message(FATAL_ERROR "the ${HARNESS} test failed (${exitcode}):\n${stderr}")
endif()
