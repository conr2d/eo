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
raft_add_test(interaction TIMEOUT 300)
raft_add_test(testify)

# The cluster test: nodes of the Go program cluster/node and of its translation, in cluster/node/cpp,
# in one cluster, driven by cluster/main.go. See cluster.cmake.
file(MAKE_DIRECTORY ${RAFT_INCLUDE_DIR}/${RAFT_TEST_MODULE}/cluster)
file(CREATE_LINK ${CMAKE_CURRENT_SOURCE_DIR}/cluster/node/cpp ${RAFT_INCLUDE_DIR}/${RAFT_TEST_MODULE}/cluster/node
     SYMBOLIC)
file(GLOB cluster_node_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/cluster/node/cpp/*.cpp)
add_executable(raft_test_cluster_node ${cluster_node_sources})
target_link_libraries(raft_test_cluster_node PRIVATE raft eo::main)
foreach(size 3 5)
  string(REPEAT "g" ${size} all_go)
  string(REPEAT "c" ${size} all_cpp)
  if(size EQUAL 3)
    set(mixed gcg,cgc,ccg)
  else()
    set(mixed gcgcg,cgcgc,ggccc)
  endif()
  add_test(
    NAME cluster-${size}
    COMMAND
      ${CMAKE_COMMAND}
      -DGO=${RAFT_GO_EXECUTABLE}
      -DTESTS_DIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DBINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}/cluster-${size}
      -DPROGRAM=$<TARGET_FILE:raft_test_cluster_node>
      "-DARGS=-seeds;50;-steps;3000;-assignments;${all_go},${all_cpp},${mixed}"
      -DTIMEOUT=600
      -P
      ${CMAKE_CURRENT_SOURCE_DIR}/cluster.cmake)
  # The chaos test: the same nodes run concurrently in real time, on raft's randomized election
  # timeouts and a faulty network, so each run differs. See chaos/main.go.
  add_test(
    NAME chaos-${size}
    COMMAND
      ${CMAKE_COMMAND}
      -DGO=${RAFT_GO_EXECUTABLE}
      -DTESTS_DIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DBINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}/chaos-${size}
      -DHARNESS=chaos
      -DPROGRAM=$<TARGET_FILE:raft_test_cluster_node>
      "-DARGS=-duration;5s;-assignments;${all_go},${all_cpp},${mixed}"
      -DTIMEOUT=600
      -P
      ${CMAKE_CURRENT_SOURCE_DIR}/cluster.cmake)
endforeach()

# The packages built as go test builds package raft for its tests: with RAFT_TESTING, which declares
# the methods that raft's _test.go files add to its types. A program that is not a test does not
# have them, so the library raft is built without them.
add_library(raft_testing STATIC ${raft_sources} ${shim_sources})
target_compile_definitions(raft_testing PUBLIC RAFT_TESTING)
target_include_directories(raft_testing PUBLIC ${RAFT_INCLUDE_DIR} ${PROJECT_SOURCE_DIR}/shim)
target_link_libraries(raft_testing PUBLIC eo::eo)

# The unit tests of package raft: its _test.go files, translated in raft/*_test.cpp, with the test
# main of unit/cpp, against go test's binary of upstream/raft. See unit.cmake.
file(GLOB raft_unit_sources CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/raft/*_test.cpp)
add_executable(raft_unit ${raft_unit_sources} ${CMAKE_CURRENT_SOURCE_DIR}/unit/cpp/main.cpp)
target_link_libraries(raft_unit PRIVATE raft_testing eo::main)
add_test(
  NAME unit
  COMMAND
    ${CMAKE_COMMAND}
    -DGO=${RAFT_GO_EXECUTABLE}
    -DPACKAGE_DIR=${PROJECT_SOURCE_DIR}/upstream/raft
    -DGO_PROGRAM=${CMAKE_CURRENT_BINARY_DIR}/unit-go
    -DPROGRAM=$<TARGET_FILE:raft_unit>
    -DMAIN=${CMAKE_CURRENT_SOURCE_DIR}/unit/cpp/main.cpp
    -DNORMALIZE=${CMAKE_CURRENT_SOURCE_DIR}/unit/normalize.cmake
    -DTIMEOUT=600
    -P
    ${CMAKE_CURRENT_SOURCE_DIR}/unit.cmake)

# raft_add_unit_test(<package>)
#
# The unit tests of raft's package <package>, such as tracker: its _test.go files, translated in
# raft/<package>/*_test.cpp, with the test main of unit/<package>/cpp, against go test's binary of
# upstream/raft/<package>, as the test unit does for package raft. The test is unit-<package>. Only
# package raft declares methods for its tests, so the binary links the library raft.
function(raft_add_unit_test package)
  file(GLOB sources CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/raft/${package}/*_test.cpp)
  set(main ${CMAKE_CURRENT_SOURCE_DIR}/unit/${package}/cpp/main.cpp)
  add_executable(raft_unit_${package} ${sources} ${main})
  target_link_libraries(raft_unit_${package} PRIVATE raft eo::main)
  add_test(
    NAME unit-${package}
    COMMAND
      ${CMAKE_COMMAND}
      -DGO=${RAFT_GO_EXECUTABLE}
      -DPACKAGE_DIR=${PROJECT_SOURCE_DIR}/upstream/raft/${package}
      -DGO_PROGRAM=${CMAKE_CURRENT_BINARY_DIR}/unit-${package}-go
      -DPROGRAM=$<TARGET_FILE:raft_unit_${package}>
      -DMAIN=${main}
      -DNORMALIZE=${CMAKE_CURRENT_SOURCE_DIR}/unit/normalize.cmake
      -DTIMEOUT=600
      -P
      ${CMAKE_CURRENT_SOURCE_DIR}/unit.cmake)
endfunction()

raft_add_unit_test(tracker)
raft_add_unit_test(raftpb)
raft_add_unit_test(quorum)
raft_add_unit_test(confchange)
# rafttest's network.cpp and node.cpp are in the library raft, as every translated package is.
raft_add_unit_test(rafttest)
