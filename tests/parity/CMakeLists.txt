# Go/C++ behavioral parity cases. See README.md in this directory.

find_program(EO_GO_EXECUTABLE go)
if(EO_GO_EXECUTABLE)
  # Reject shims that cannot run and toolchains older than the go.mod version.
  # Run outside the module, so an old toolchain reports its version instead of
  # refusing go.mod.
  set(eo_go_local ${CMAKE_COMMAND} -E env GOTOOLCHAIN=local)
  execute_process(
    COMMAND ${eo_go_local} ${EO_GO_EXECUTABLE} env GOVERSION
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    RESULT_VARIABLE eo_go_result
    OUTPUT_VARIABLE eo_go_version ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
  set(eo_go_minor "")
  if(eo_go_version MATCHES "go([0-9]+\\.[0-9]+)")
    set(eo_go_minor ${CMAKE_MATCH_1})
  endif()
  if(NOT eo_go_result EQUAL 0)
    message(STATUS "Go at ${EO_GO_EXECUTABLE} does not run; skipping Go reference tests")
    set(EO_GO_EXECUTABLE "")
  elseif(NOT eo_go_minor OR eo_go_minor VERSION_LESS 1.22)
    message(
      STATUS "Go at ${EO_GO_EXECUTABLE} reports '${eo_go_version}', not go1.22 or newer; skipping Go reference tests")
    set(EO_GO_EXECUTABLE "")
  endif()
endif()
if(NOT EO_GO_EXECUTABLE)
  message(STATUS "Go not found: parity tests compare C++ against golden output only")
endif()

set(EO_PARITY_COMPARE ${CMAKE_CURRENT_SOURCE_DIR}/compare.cmake)

# The module path of go.mod, under which eo_add_parity_case() links the
# translation of each case of several files.
set(EO_PARITY_MODULE github.com/conr2d/eo/tests/parity)
set(EO_PARITY_INCLUDE_DIR ${CMAKE_CURRENT_BINARY_DIR}/include)
file(MAKE_DIRECTORY ${EO_PARITY_INCLUDE_DIR}/${EO_PARITY_MODULE})

# eo_add_parity_test(<test> <case> <marker> <timeout> <environment> [GO])
function(eo_add_parity_test test name known_gap timeout environment)
  set(case_dir ${CMAKE_CURRENT_SOURCE_DIR}/${name})
  if(ARGN STREQUAL "GO")
    set(side -DGO=${EO_GO_EXECUTABLE} -DCASE_NAME=${name} -DPARITY_DIR=${CMAKE_CURRENT_SOURCE_DIR}
        -DPROGRAM=${CMAKE_CURRENT_BINARY_DIR}/${test}-bin${CMAKE_EXECUTABLE_SUFFIX})
  else()
    set(side -DPROGRAM=$<TARGET_FILE:eo_parity_${name}> -DKNOWN_GAP=${case_dir}/${known_gap})
  endif()
  add_test(
    NAME ${test}
    COMMAND ${CMAKE_COMMAND} ${side} -DCASE_DIR=${case_dir} -DTIMEOUT=${timeout} -P ${EO_PARITY_COMPARE})
  if(environment)
    set_tests_properties(${test} PROPERTIES ENVIRONMENT "${environment}")
  endif()
endfunction()

# eo_add_parity_case(<name> [TIMEOUT <seconds>] [GO_VERSION <major.minor>]
#   [ENVIRONMENT <VAR=value>...])
#
# Registers parity.<name>.cpp and, with Go, parity.<name>.go. ENVIRONMENT
# applies to the C++ side. GO_VERSION registers the Go test only with that Go
# or newer, for a case whose main.go needs a newer language version than
# go.mod's. <name>/KNOWN_GAP marks a known C++ gap.
function(eo_add_parity_case name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "TIMEOUT;GO_VERSION" "ENVIRONMENT")
  if(NOT arg_TIMEOUT)
    set(arg_TIMEOUT 60)
  endif()

  set_property(GLOBAL APPEND PROPERTY EO_PARITY_CASES ${name})
  # A case of several files keeps its translation in <name>/cpp, which mirrors
  # the Go package tree, because go build rejects a package directory that
  # holds .cpp files. A translation includes a package header by its Go import
  # path, so the include directory maps the case's import path to <name>/cpp.
  set(case_dir ${CMAKE_CURRENT_SOURCE_DIR}/${name})
  if(IS_DIRECTORY ${case_dir}/cpp)
    file(GLOB_RECURSE case_sources CONFIGURE_DEPENDS ${case_dir}/cpp/*.cpp)
    file(CREATE_LINK ${case_dir}/cpp ${EO_PARITY_INCLUDE_DIR}/${EO_PARITY_MODULE}/${name} SYMBOLIC)
  else()
    set(case_sources ${case_dir}/main.cpp)
  endif()
  add_executable(eo_parity_${name} ${case_sources})
  target_include_directories(eo_parity_${name} PRIVATE ${EO_PARITY_INCLUDE_DIR})
  target_link_libraries(eo_parity_${name} PRIVATE eo::main)

  eo_add_parity_test(parity.${name}.cpp ${name} KNOWN_GAP ${arg_TIMEOUT} "${arg_ENVIRONMENT}")
  if(EO_GO_EXECUTABLE AND arg_GO_VERSION AND eo_go_minor VERSION_LESS arg_GO_VERSION)
    message(STATUS "Go reports '${eo_go_version}', not go${arg_GO_VERSION} or newer; skipping parity.${name}.go")
  elseif(EO_GO_EXECUTABLE)
    eo_add_parity_test(parity.${name}.go ${name} "" ${arg_TIMEOUT} "" GO)
  endif()
endfunction()

# eo_add_parity_variant(<name> <variant> [TIMEOUT <seconds>]
#   [GO_VERSION <major.minor>] [ENVIRONMENT <VAR=value>...]
#   [GO_ENVIRONMENT <VAR=value>...])
#
# Re-runs a case as parity.<name>.cpp.<variant> and parity.<name>.go.<variant>.
# GO_VERSION is the case's, as in eo_add_parity_case. <name>/KNOWN_GAP.<variant>
# marks a known C++ gap.
function(eo_add_parity_variant name variant)
  cmake_parse_arguments(PARSE_ARGV 2 arg "" "TIMEOUT;GO_VERSION" "ENVIRONMENT;GO_ENVIRONMENT")
  if(NOT arg_TIMEOUT)
    set(arg_TIMEOUT 60)
  endif()

  eo_add_parity_test(parity.${name}.cpp.${variant} ${name} KNOWN_GAP.${variant} ${arg_TIMEOUT} "${arg_ENVIRONMENT}")
  if(EO_GO_EXECUTABLE AND arg_GO_VERSION AND eo_go_minor VERSION_LESS arg_GO_VERSION)
    message(
      STATUS "Go reports '${eo_go_version}', not go${arg_GO_VERSION} or newer; skipping parity.${name}.go.${variant}")
  elseif(EO_GO_EXECUTABLE)
    eo_add_parity_test(parity.${name}.go.${variant} ${name} "" ${arg_TIMEOUT} "${arg_GO_ENVIRONMENT}" GO)
  endif()
endfunction()

eo_add_parity_case(block_scoped_address)
eo_add_parity_case(channel_buffered)
# asynctimerchan, which the case sets, is a setting of Go 1.23 and later.
eo_add_parity_case(channel_len GO_VERSION 1.23 ENVIRONMENT EOMAXPROCS=4)
eo_add_parity_variant(
  channel_len
  maxprocs1
  TIMEOUT
  10
  GO_VERSION
  1.23
  ENVIRONMENT
  EOMAXPROCS=1
  GO_ENVIRONMENT
  GOMAXPROCS=1)
eo_add_parity_case(channel_panics)
eo_add_parity_case(channel_range)
eo_add_parity_case(channel_range_boxed)
eo_add_parity_case(channel_recv_ok)
eo_add_parity_case(closure_capture_by_ref)
eo_add_parity_case(constants)
eo_add_parity_case(fmt_spread)
eo_add_parity_case(method_call_results)
eo_add_parity_case(coroutine_list_temporaries)
eo_add_parity_case(coroutine_short_circuit)
eo_add_parity_case(package_files)
eo_add_parity_case(package_imports)
eo_add_parity_case(package_vars)
eo_add_parity_case(init_panic)
eo_add_parity_case(defined_structs)
eo_add_parity_case(defined_types)
eo_add_parity_case(defer_args)
eo_add_parity_case(defer_coroutine ENVIRONMENT EOMAXPROCS=4)
eo_add_parity_variant(defer_coroutine maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(defer_in_loop)
eo_add_parity_case(escape_return_pointer)
eo_add_parity_case(error_values)
eo_add_parity_case(eval_order_calls)
eo_add_parity_case(eval_order_receives)
eo_add_parity_case(exit_from_goroutine)
eo_add_parity_case(field_address)
eo_add_parity_case(new_expression GO_VERSION 1.26)
eo_add_parity_case(builtin_min_max)
eo_add_parity_case(fmt_flags)
eo_add_parity_case(fmt_random)
eo_add_parity_case(fmt_formatter)
eo_add_parity_case(format_verbs)
eo_add_parity_case(func_coroutines)
eo_add_parity_case(func_values)
eo_add_parity_case(goroutine_panic)
eo_add_parity_case(integer_arithmetic)
eo_add_parity_case(integer_panic_recover)
eo_add_parity_case(interface_coroutine_methods ENVIRONMENT EOMAXPROCS=4)
eo_add_parity_variant(
  interface_coroutine_methods
  maxprocs1
  TIMEOUT
  10
  ENVIRONMENT
  EOMAXPROCS=1
  GO_ENVIRONMENT
  GOMAXPROCS=1)
eo_add_parity_case(interface_method_launch)
eo_add_parity_case(interface_printing)
eo_add_parity_case(interface_values)
eo_add_parity_case(labels)
eo_add_parity_case(local_defined_types)
eo_add_parity_case(local_interfaces)
eo_add_parity_case(log_fatal)
eo_add_parity_case(loop_variable_address)
eo_add_parity_case(loop_variable_defer)
eo_add_parity_case(loop_variable_goroutine ENVIRONMENT EOMAXPROCS=4)
eo_add_parity_variant(loop_variable_goroutine maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(main_returns_early TIMEOUT 10)
eo_add_parity_case(map_nil_panic)
eo_add_parity_case(map_println)
eo_add_parity_case(map_range_mutation)
eo_add_parity_case(map_values)
eo_add_parity_case(maps_package)
eo_add_parity_case(slices_package)
eo_add_parity_case(array_values)
eo_add_parity_case(array_slicing)
eo_add_parity_case(array_defined)
eo_add_parity_case(array_field_equality)
eo_add_parity_case(big_int)
eo_add_parity_case(big_int_random)
eo_add_parity_case(big_int_reflect)
eo_add_parity_case(strconv_package)
eo_add_parity_case(hex_package)
eo_add_parity_case(subtle_package)
eo_add_parity_case(crypto_ecdsa)
eo_add_parity_case(crypto_rand_int)
eo_add_parity_case(os_exec)
eo_add_parity_case(os_readfile)
eo_add_parity_case(os_stdin)
eo_add_parity_case(embed_files)
set(embed_files_dir ${CMAKE_CURRENT_SOURCE_DIR}/embed_files)
eo_embed(eo_parity_embed_files VARIABLE greeting BASE_DIR ${embed_files_dir} FILES hello.txt)
eo_embed(eo_parity_embed_files VARIABLE raw BASE_DIR ${embed_files_dir} FILES data/sub/b.bin)
eo_embed(
  eo_parity_embed_files
  VARIABLE
  files
  BASE_DIR
  ${embed_files_dir}
  FILES
  hello.txt
  data/a.txt
  data/empty.txt
  data/sub/b.bin)
eo_add_parity_case(sync_struct_literals ENVIRONMENT EOMAXPROCS=4)
eo_add_parity_variant(sync_struct_literals maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(time_package)
eo_embed(eo_parity_time_package VARIABLE tables BASE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/time_package FILES tables.txt)
eo_embed(
  eo_parity_time_package
  VARIABLE
  zoneinfo
  BASE_DIR
  ${CMAKE_CURRENT_SOURCE_DIR}/time_package
  FILES
  zoneinfo/Africa/Casablanca
  zoneinfo/America/New_York
  zoneinfo/America/Nuuk
  zoneinfo/America/Sao_Paulo
  zoneinfo/America/St_Johns
  zoneinfo/Antarctica/Troll
  zoneinfo/Asia/Kolkata
  zoneinfo/Asia/Tehran
  zoneinfo/Australia/Lord_Howe
  zoneinfo/Europe/Dublin
  zoneinfo/Europe/London
  zoneinfo/Europe/Moscow
  zoneinfo/Pacific/Chatham
  zoneinfo/Pacific/Kiritimati)
eo_add_parity_case(context_package ENVIRONMENT EOMAXPROCS=4)
eo_add_parity_variant(context_package maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
# asynctimerchan, which the case sets, is a setting of Go 1.23 and later.
eo_add_parity_case(time_timers GO_VERSION 1.23 ENVIRONMENT EOMAXPROCS=4)
eo_add_parity_variant(
  time_timers
  maxprocs1
  TIMEOUT
  10
  GO_VERSION
  1.23
  ENVIRONMENT
  EOMAXPROCS=1
  GO_ENVIRONMENT
  GOMAXPROCS=1)
eo_add_parity_case(unsafe_pointers)
eo_add_parity_case(unsafe_slices)
eo_add_parity_case(sql_driver)
eo_add_parity_case(binary_package)
eo_add_parity_case(base64_package)
eo_add_parity_case(math_package)
eo_add_parity_case(json_package)
eo_add_parity_case(sync_package)
eo_add_parity_case(atomic_package)
eo_add_parity_case(unicode_case)
eo_add_parity_case(strings_bytes_random)
eo_add_parity_case(strings_package)
eo_add_parity_case(bits_package)
eo_add_parity_case(math_rand_package)
eo_add_parity_case(math_rand_seeded)
eo_add_parity_case(io_package)
eo_add_parity_case(buffer_readers)
eo_add_parity_case(bufio_package)
eo_add_parity_case(reflect_package)
eo_add_parity_case(reflect_deep_equal)
eo_add_parity_case(testing_package)
eo_add_parity_case(testing_benchmark GO_VERSION 1.24)
eo_add_parity_case(testing_benchmark_verbose)
eo_add_parity_case(testing_benchmark_timed GO_VERSION 1.24)
eo_add_parity_case(testing_quick)
eo_add_parity_case(regexp_package)
eo_add_parity_variant(regexp_package maxprocs1 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(regexp_random TIMEOUT 300)
eo_add_parity_case(regexp_vectors TIMEOUT 300)
set(regexp_vectors_dir ${CMAKE_CURRENT_SOURCE_DIR}/regexp_vectors)
eo_embed(eo_parity_regexp_vectors VARIABLE re2Search BASE_DIR ${regexp_vectors_dir} FILES testdata/re2-search.txt)
eo_embed(
  eo_parity_regexp_vectors
  VARIABLE
  re2Exhaustive
  BASE_DIR
  ${regexp_vectors_dir}
  FILES
  testdata/re2-exhaustive-sample.txt)
eo_embed(eo_parity_regexp_vectors VARIABLE basicDat BASE_DIR ${regexp_vectors_dir} FILES testdata/basic.dat)
eo_embed(eo_parity_regexp_vectors VARIABLE nullsubexprDat BASE_DIR ${regexp_vectors_dir} FILES testdata/nullsubexpr.dat)
eo_embed(eo_parity_regexp_vectors VARIABLE repetitionDat BASE_DIR ${regexp_vectors_dir} FILES testdata/repetition.dat)
eo_add_parity_case(method_goroutine ENVIRONMENT EOMAXPROCS=4)
eo_add_parity_variant(method_goroutine maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(multi_value_declarations)
eo_add_parity_case(multi_value_defer ENVIRONMENT EOMAXPROCS=4)
eo_add_parity_variant(multi_value_defer maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(multi_value_results)
eo_add_parity_case(mutex_blocking_lock ENVIRONMENT EOMAXPROCS=4)
eo_add_parity_variant(mutex_blocking_lock maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(parallel_assignment)
# Pin the worker count so the base cases do not depend on the host's CPU count.
eo_add_parity_case(mutex_counter ENVIRONMENT EOMAXPROCS=4)
eo_add_parity_variant(mutex_counter maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(mutex_held_across_channel ENVIRONMENT EOMAXPROCS=4)
eo_add_parity_variant(
  mutex_held_across_channel
  maxprocs1
  TIMEOUT
  10
  ENVIRONMENT
  EOMAXPROCS=1
  GO_ENVIRONMENT
  GOMAXPROCS=1)
eo_add_parity_case(mutex_local_shared ENVIRONMENT EOMAXPROCS=4)
eo_add_parity_variant(mutex_local_shared maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(mutex_unlock_unlocked)
eo_add_parity_case(nil_pointer_panic)
eo_add_parity_case(nil_pointer_recover)
eo_add_parity_case(panic_exit)
eo_add_parity_case(panic_runs_defers)
eo_add_parity_case(plain_goroutine_panic)
eo_add_parity_case(println_before_exit)
eo_add_parity_case(println_operands)
eo_add_parity_case(pointer_chain_release)
eo_add_parity_case(range_loop)
eo_add_parity_case(range_variable_address)
eo_add_parity_variant(range_variable_address maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(recover_named_result)
eo_add_parity_case(recover_runtime_error)
eo_add_parity_case(recover_values)
eo_add_parity_case(redeclared_names)
eo_add_parity_variant(redeclared_names maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(repanic_in_defer)
eo_add_parity_case(goexit)
eo_add_parity_case(goexit_main)
eo_add_parity_case(rwmutex_readers)
eo_add_parity_variant(rwmutex_readers maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(select_default)
eo_add_parity_case(shared_variable)
eo_add_parity_case(slice_alias)
eo_add_parity_case(slice_element_address)
eo_add_parity_variant(slice_element_address maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(slice_index_recover)
eo_add_parity_case(slog_package)
eo_add_parity_variant(slog_package maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(slog_random TIMEOUT 120)
eo_add_parity_case(string_bytes)
eo_add_parity_case(string_index_panic)
eo_add_parity_case(string_index_recover)
eo_add_parity_case(struct_copy)
eo_add_parity_case(struct_embedding)
eo_add_parity_case(struct_literal)
eo_add_parity_case(anonymous_structs)
eo_add_parity_case(struct_names)
eo_add_parity_variant(struct_names maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)
eo_add_parity_case(switch_case_order)
eo_add_parity_case(switch_jumps)
eo_add_parity_case(switch_values)
eo_add_parity_case(type_assertion)
eo_add_parity_case(value_receiver_escape)
eo_add_parity_case(waitgroup_results ENVIRONMENT EOMAXPROCS=4)
eo_add_parity_variant(waitgroup_results maxprocs1 TIMEOUT 10 ENVIRONMENT EOMAXPROCS=1 GO_ENVIRONMENT GOMAXPROCS=1)

# A case directory missing from the list above gets a failing test, so CTest
# reports it without breaking the build.
file(GLOB eo_parity_sources RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*/main.go)
get_property(eo_parity_cases GLOBAL PROPERTY EO_PARITY_CASES)
foreach(source IN LISTS eo_parity_sources)
  get_filename_component(eo_parity_name ${source} DIRECTORY)
  if(NOT eo_parity_name IN_LIST eo_parity_cases)
    message(WARNING "tests/parity/${eo_parity_name} has no eo_add_parity_case() entry")
    add_test(NAME parity.${eo_parity_name}.unregistered COMMAND ${CMAKE_COMMAND} -E false)
  endif()
endforeach()
