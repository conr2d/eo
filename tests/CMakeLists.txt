# Compiles each header as the first and only include of a translation unit, so that every header
# includes what it uses whatever the order in which a program includes them.
file(GLOB_RECURSE eo_headers RELATIVE ${PROJECT_SOURCE_DIR}/src CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/src/eo/*.h)
set(eo_header_sources)
foreach(header IN LISTS eo_headers)
  string(MAKE_C_IDENTIFIER ${header} name)
  set(source ${CMAKE_CURRENT_BINARY_DIR}/headers/${name}.cpp)
  file(CONFIGURE OUTPUT ${source} CONTENT "#include <${header}>\n")
  list(APPEND eo_header_sources ${source})
endforeach()
add_library(eo_headers OBJECT ${eo_header_sources})
target_link_libraries(eo_headers PRIVATE eo::eo)

add_executable(eo_smoke smoke.cpp)
target_link_libraries(eo_smoke PRIVATE eo::eo)

add_test(NAME eo.smoke COMMAND eo_smoke)

add_executable(eo_channel channel.cpp)
target_link_libraries(eo_channel PRIVATE eo::eo)

add_test(NAME eo.channel COMMAND eo_channel)

add_executable(eo_channel_status channel_status.cpp)
target_link_libraries(eo_channel_status PRIVATE eo::eo)

add_test(NAME eo.channel_status COMMAND eo_channel_status)

add_executable(eo_integer integer.cpp)
target_link_libraries(eo_integer PRIVATE eo::eo)

add_test(NAME eo.integer COMMAND eo_integer)

add_executable(eo_defined defined.cpp)
target_link_libraries(eo_defined PRIVATE eo::eo)

add_test(NAME eo.defined COMMAND eo_defined)

add_executable(eo_interface interface.cpp)
target_link_libraries(eo_interface PRIVATE eo::eo)

add_test(NAME eo.interface COMMAND eo_interface)

add_executable(eo_fn fn.cpp)
target_link_libraries(eo_fn PRIVATE eo::eo)

add_test(NAME eo.fn COMMAND eo_fn)

add_executable(eo_map map.cpp)
target_link_libraries(eo_map PRIVATE eo::eo)

add_test(NAME eo.map COMMAND eo_map)

add_executable(eo_select select.cpp)
target_link_libraries(eo_select PRIVATE eo::eo)

add_test(NAME eo.select COMMAND eo_select)

add_executable(eo_select_canonical select_canonical.cpp)
target_link_libraries(eo_select_canonical PRIVATE eo::eo)

add_test(NAME eo.select_canonical COMMAND eo_select_canonical)

add_executable(eo_select_exactly_one select_exactly_one.cpp)
target_link_libraries(eo_select_exactly_one PRIVATE eo::eo)

add_test(NAME eo.select_exactly_one COMMAND eo_select_exactly_one)

add_executable(eo_defer defer.cpp)
target_link_libraries(eo_defer PRIVATE eo::eo)

add_test(NAME eo.defer COMMAND eo_defer)

add_executable(eo_goroutine goroutine.cpp)
target_link_libraries(eo_goroutine PRIVATE eo::eo)

add_test(NAME eo.goroutine COMMAND eo_goroutine)
add_test(NAME eo.goroutine_one_worker COMMAND eo_goroutine)
set_tests_properties(eo.goroutine_one_worker PROPERTIES ENVIRONMENT "EOMAXPROCS=1")

add_executable(eo_context context.cpp)
target_link_libraries(eo_context PRIVATE eo::eo)

add_test(NAME eo.context COMMAND eo_context)
set_tests_properties(eo.context PROPERTIES TIMEOUT 10)
add_test(NAME eo.context_one_worker COMMAND eo_context)
set_tests_properties(eo.context_one_worker PROPERTIES ENVIRONMENT "EOMAXPROCS=1" TIMEOUT 10)

add_executable(eo_exit_blocked_reader exit_blocked_reader.cpp)
target_link_libraries(eo_exit_blocked_reader PRIVATE eo::eo)

add_test(NAME eo.exit_blocked_reader COMMAND eo_exit_blocked_reader)
set_tests_properties(eo.exit_blocked_reader PROPERTIES TIMEOUT 10)

add_executable(eo_exit_blocked_writer exit_blocked_writer.cpp)
target_link_libraries(eo_exit_blocked_writer PRIVATE eo::eo)

add_test(NAME eo.exit_blocked_writer COMMAND eo_exit_blocked_writer)
set_tests_properties(eo.exit_blocked_writer PROPERTIES TIMEOUT 10)

add_executable(eo_main_returns_during_panic main_returns_during_panic.cpp)
target_link_libraries(eo_main_returns_during_panic PRIVATE eo::main)

# Passes only on exit status 2: WILL_FAIL would also accept a crash.
add_test(
  NAME eo.main_returns_during_panic
  COMMAND sh -c "\"$0\"; test $? -eq 2" $<TARGET_FILE:eo_main_returns_during_panic>)
# Two workers, so eo_main can resume while the panic is in progress.
set_tests_properties(eo.main_returns_during_panic PROPERTIES ENVIRONMENT "EOMAXPROCS=2" TIMEOUT 10)

add_executable(eo_panic panic.cpp)
target_link_libraries(eo_panic PRIVATE eo::eo)

add_test(NAME eo.panic COMMAND eo_panic)
set_tests_properties(eo.panic PROPERTIES TIMEOUT 10)

add_executable(eo_main_returns_during_panic_defers main_returns_during_panic_defers.cpp)
target_link_libraries(eo_main_returns_during_panic_defers PRIVATE eo::main)

# Passes only on exit status 2. Two workers, so eo_main can return while the deferred call runs.
add_test(
  NAME eo.main_returns_during_panic_defers
  COMMAND sh -c "\"$0\"; test $? -eq 2" $<TARGET_FILE:eo_main_returns_during_panic_defers>)
set_tests_properties(eo.main_returns_during_panic_defers PROPERTIES ENVIRONMENT "EOMAXPROCS=2" TIMEOUT 10)

add_executable(eo_errors errors.cpp)
target_link_libraries(eo_errors PRIVATE eo::eo)

add_test(NAME eo.errors COMMAND eo_errors)

add_executable(eo_invoke invoke.cpp)
target_link_libraries(eo_invoke PRIVATE eo::eo)

add_test(NAME eo.invoke COMMAND eo_invoke)

add_executable(eo_os os.cpp)
target_link_libraries(eo_os PRIVATE eo::eo)

add_test(NAME eo.os COMMAND eo_os)

add_executable(eo_math_rand math_rand.cpp)
target_link_libraries(eo_math_rand PRIVATE eo::eo)

add_test(NAME eo.math_rand COMMAND eo_math_rand)

add_executable(eo_fmt fmt.cpp)
target_link_libraries(eo_fmt PRIVATE eo::eo)

add_test(NAME eo.fmt COMMAND eo_fmt)

add_executable(eo_ptr ptr.cpp)
target_link_libraries(eo_ptr PRIVATE eo::eo)

add_test(NAME eo.ptr COMMAND eo_ptr)

add_executable(eo_string string.cpp)
target_link_libraries(eo_string PRIVATE eo::eo)

add_test(NAME eo.string COMMAND eo_string)

# Builds a file that must fail to compile with an ambiguity error (see string_collision.cpp).
add_executable(eo_string_collision EXCLUDE_FROM_ALL string_collision.cpp)
target_link_libraries(eo_string_collision PRIVATE eo::eo)

add_test(
  NAME eo.string.collision
  COMMAND
    ${CMAKE_COMMAND} -DBUILD_DIR=${CMAKE_BINARY_DIR} -DTARGET=eo_string_collision
    "-DNAMES=len;at;substr;string_from_rune;cap;subslice;append;append_slice;copy;clear;bytes_from_string;string_from_bytes;runes_from_string;string_from_runes"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_ambiguous.cmake)

add_executable(eo_slice slice.cpp)
target_link_libraries(eo_slice PRIVATE eo::eo)

add_test(NAME eo.slice COMMAND eo_slice)

add_executable(eo_range range.cpp)
target_link_libraries(eo_range PRIVATE eo::eo)

add_test(NAME eo.range COMMAND eo_range)

add_executable(eo_waitgroup waitgroup.cpp)
target_link_libraries(eo_waitgroup PRIVATE eo::eo)

add_test(NAME eo.waitgroup COMMAND eo_waitgroup)
set_tests_properties(eo.waitgroup PROPERTIES TIMEOUT 10)
add_test(NAME eo.waitgroup_one_worker COMMAND eo_waitgroup)
set_tests_properties(eo.waitgroup_one_worker PROPERTIES ENVIRONMENT "EOMAXPROCS=1" TIMEOUT 10)

add_executable(eo_mutex mutex.cpp)
target_link_libraries(eo_mutex PRIVATE eo::eo)

add_test(NAME eo.mutex COMMAND eo_mutex)
set_tests_properties(eo.mutex PROPERTIES TIMEOUT 10)
add_test(NAME eo.mutex_one_worker COMMAND eo_mutex)
set_tests_properties(eo.mutex_one_worker PROPERTIES ENVIRONMENT "EOMAXPROCS=1" TIMEOUT 10)

add_executable(eo_mutex_fatal mutex_fatal.cpp)
target_link_libraries(eo_mutex_fatal PRIVATE eo::eo)

# Passes only on exit status 2 with exactly "fatal error: <message>" on stderr and nothing on stdout.
function(eo_add_mutex_fatal_test which message)
  add_test(
    NAME eo.mutex_fatal.${which}
    COMMAND
      sh -c
      "out=$(\"$0\" \"$1\" 2>&1 >/dev/null); status=$?; test $status -eq 2 && test \"$out\" = \"fatal error: $2\" && test -z \"$(\"$0\" \"$1\" 2>/dev/null)\""
      $<TARGET_FILE:eo_mutex_fatal> ${which} ${message})
  set_tests_properties(eo.mutex_fatal.${which} PROPERTIES TIMEOUT 10)
endfunction()

eo_add_mutex_fatal_test(mutex "sync: unlock of unlocked mutex")
eo_add_mutex_fatal_test(rwmutex "sync: Unlock of unlocked RWMutex")
eo_add_mutex_fatal_test(rwmutex_reader "sync: RUnlock of unlocked RWMutex")
eo_add_mutex_fatal_test(rwmutex_writer_while_reader "sync: Unlock of unlocked RWMutex")
eo_add_mutex_fatal_test(rwmutex_reader_while_writer "sync: RUnlock of unlocked RWMutex")
eo_add_mutex_fatal_test(move_with_waiter "sync: move of a mutex with waiters")
eo_add_mutex_fatal_test(move_with_goroutine_waiter "sync: move of a mutex with waiters")
eo_add_mutex_fatal_test(rwmutex_move_with_writer "sync: move of an RWMutex with waiters")
eo_add_mutex_fatal_test(rwmutex_move_with_reader "sync: move of an RWMutex with waiters")

add_executable(eo_timer timer.cpp)
target_link_libraries(eo_timer PRIVATE eo::eo)

add_test(NAME eo.timer COMMAND eo_timer)
add_test(NAME eo.timer_one_worker COMMAND eo_timer)
set_tests_properties(eo.timer_one_worker PROPERTIES ENVIRONMENT "EOMAXPROCS=1")

add_executable(eo_runtime runtime.cpp)
target_link_libraries(eo_runtime PRIVATE eo::eo)

add_test(NAME eo.runtime COMMAND eo_runtime)
add_test(NAME eo.runtime_two_workers COMMAND eo_runtime)
set_tests_properties(eo.runtime_two_workers PROPERTIES ENVIRONMENT "EOMAXPROCS=2")
add_test(NAME eo.runtime_zero_workers COMMAND eo_runtime)
set_tests_properties(eo.runtime_zero_workers PROPERTIES ENVIRONMENT "EOMAXPROCS=0")
add_test(NAME eo.runtime_invalid_workers COMMAND eo_runtime)
set_tests_properties(eo.runtime_invalid_workers PROPERTIES ENVIRONMENT "EOMAXPROCS=invalid")
add_subdirectory(parity)
