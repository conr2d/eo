cmake_minimum_required(VERSION 3.25)

project(raft_eo LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Optimized by default: a translated goroutine runs on a thread with a fixed stack, and raft's
# protobuf messages nest as deep as Go's recursion limit of 10000, which an unoptimized build's
# frames do not fit.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

# The Eo checkout to build against. It is the repository that holds this port by default, so the port
# builds against the Eo of the same commit.
set(EO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../.. CACHE PATH "Eo source directory")
add_subdirectory(${EO_DIR} eo EXCLUDE_FROM_ALL)

include(CTest)

# Translations include a package header by its Go import path, for example
# "go.etcd.io/raft/v3/quorum/package.h". The include directory maps raft's module path to raft,
# whose tree mirrors upstream/raft.
set(RAFT_INCLUDE_DIR ${CMAKE_CURRENT_BINARY_DIR}/include)
set(RAFT_MODULE go.etcd.io/raft/v3)
cmake_path(GET RAFT_MODULE PARENT_PATH raft_module_parent)
file(MAKE_DIRECTORY ${RAFT_INCLUDE_DIR}/${raft_module_parent})
file(CREATE_LINK ${CMAKE_CURRENT_SOURCE_DIR}/raft ${RAFT_INCLUDE_DIR}/${RAFT_MODULE} SYMBOLIC)

# Every translated package, in one library. A package is a directory with package.h and one .cpp
# per Go file. A shim may have sources too.
file(GLOB_RECURSE raft_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/raft/*.cpp)
# The translations of test files, *_test.cpp, build only into the test binary (see tests).
list(FILTER raft_sources EXCLUDE REGEX "_test\\.cpp$")
file(GLOB_RECURSE shim_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shim/*.cpp)
add_library(raft STATIC ${raft_sources} ${shim_sources})
# shim holds the packages outside raft that are not translated but written over a C or C++ library,
# or by hand from their Go sources, under their import paths.
target_include_directories(raft PUBLIC ${RAFT_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/shim)
target_link_libraries(raft PUBLIC eo::eo)

if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
