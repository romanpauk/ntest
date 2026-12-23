cmake_minimum_required(VERSION 3.16)
project(ntest VERSION 0.1.0 LANGUAGES CXX)

include(${PROJECT_SOURCE_DIR}/cmake/ntest.cmake)

# The tests' library (include/ntest), linked to a program of tests.
# ntest::ntest is it, of the form the options choose: header-only
# (NTEST_HEADER_ONLY, the default) or a library, static or, with
# BUILD_SHARED_LIBS, shared; hosted or freestanding (NTEST_FREESTANDING). It
# carries what a program compiled for it is compiled with (NTEST_LINKED,
# NTEST_SHARED, NTEST_FREESTANDING and -ffreestanding). ntest::main gives a
# program of tests its main.
#
# Used by another project (add_subdirectory, FetchContent) ntest is its
# tests' library only: it installs nothing (NTEST_INSTALL), builds none of
# its own tests (NTEST_BUILD_TESTS), and its libraries build only when a
# target links them. It sets no variable of the project's, nor CMAKE_*
# flags; its targets and cache entries are ntest_ and NTEST_ names.
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
  set(ntest_top ON)
else()
  set(ntest_top OFF)
endif()

option(NTEST_HEADER_ONLY "ntest header-only, not a library" ON)
if(NTEST_HEADER_ONLY)
  set(ntest_form header)
elseif(BUILD_SHARED_LIBS)
  set(ntest_form shared)
else()
  set(ntest_form static)
endif()

# NTEST_FREESTANDING: ntest without the C library, one thread
# (include/ntest/platform.hpp says what the program supplies then);
# header-only or a static library, as a freestanding program links no shared
# one.
option(NTEST_FREESTANDING "ntest freestanding: no C library" OFF)
if(NTEST_FREESTANDING AND ntest_form STREQUAL "shared")
  message(FATAL_ERROR "ntest: NTEST_FREESTANDING is of a header-only or "
    "static ntest, not a shared one: NTEST_HEADER_ONLY=ON, or "
    "BUILD_SHARED_LIBS=OFF")
endif()
if(MSVC AND NTEST_FREESTANDING)
  message(FATAL_ERROR "ntest: NTEST_FREESTANDING is supported with GCC and "
    "Clang only (Windows MSVC is hosted)")
endif()

# The compilers' flags for a library without exceptions or RTTI, and for
# the tests' warnings.
if(MSVC)
  set(ntest_no_exceptions /EHs-c- /GR-)
  set(ntest_warnings /W4 /WX /wd4127 /wd4702 /utf-8 /Zc:preprocessor)
else()
  set(ntest_no_exceptions -fno-exceptions -fno-rtti)
  set(ntest_warnings -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror)
endif()

option(NTEST_BUILD_TESTS "Build the example and ntest's own tests"
  ${ntest_top})
option(NTEST_INSTALL "Install ntest and its package" ${ntest_top})

# Not in the project's `all` when it is another's, and not installed: built
# when a target links them.
set(ntest_exclude)
if(NOT ntest_top AND NOT NTEST_INSTALL)
  set(ntest_exclude EXCLUDE_FROM_ALL)
endif()

# ntest::ntest, of the form the options choose. A library is compiled from
# src/ntest.cpp, without exceptions or RTTI, of which it has none; a
# freestanding one without the stack protector, whose __stack_chk_fail the
# program does not supply; a shared one exports what the headers declare
# NTEST_API, and no more, and links no C++ library, which it does not call.
if(ntest_form STREQUAL "header")
  add_library(ntest_ntest INTERFACE)
  set(ntest_scope INTERFACE)
else()
  string(TOUPPER ${ntest_form} ntest_type)
  add_library(ntest_ntest ${ntest_type} ${ntest_exclude} src/ntest.cpp)
  set(ntest_scope PUBLIC)
  set_target_properties(ntest_ntest PROPERTIES OUTPUT_NAME ntest)
  target_compile_definitions(ntest_ntest PUBLIC NTEST_LINKED)
  target_compile_options(ntest_ntest PRIVATE ${ntest_no_exceptions})
endif()
set_target_properties(ntest_ntest PROPERTIES EXPORT_NAME ntest)
if(NTEST_INSTALL)
  include(GNUInstallDirs)
  target_include_directories(ntest_ntest ${ntest_scope}
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
else()
  target_include_directories(ntest_ntest ${ntest_scope}
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>)
endif()
target_compile_features(ntest_ntest ${ntest_scope} cxx_std_17)
if(ntest_form STREQUAL "shared")
  target_compile_definitions(ntest_ntest PUBLIC NTEST_SHARED)
  if(MSVC)
    # __declspec(dllexport/dllimport), in platform.hpp.
  else()
    set_target_properties(ntest_ntest PROPERTIES CXX_VISIBILITY_PRESET hidden
      VISIBILITY_INLINES_HIDDEN ON)
    include(CheckCXXSourceCompiles)
    set(CMAKE_REQUIRED_LINK_OPTIONS -nostdlib++)
    check_cxx_source_compiles("int main() { return 0; }" NTEST_HAVE_NOSTDLIBXX)
    unset(CMAKE_REQUIRED_LINK_OPTIONS)
    if(NTEST_HAVE_NOSTDLIBXX)
      target_link_options(ntest_ntest PRIVATE -nostdlib++)
    endif()
  endif()
endif()
if(NTEST_FREESTANDING)
  target_compile_definitions(ntest_ntest ${ntest_scope} NTEST_FREESTANDING)
  target_compile_options(ntest_ntest ${ntest_scope} -ffreestanding)
  if(NOT ntest_form STREQUAL "header")
    target_compile_options(ntest_ntest PRIVATE -fno-stack-protector)
  endif()
endif()
add_library(ntest::ntest ALIAS ntest_ntest)

# ntest::main: main (NTEST_MAIN), for a program of tests without one.
add_library(ntest_main STATIC ${ntest_exclude} src/main.cpp)
target_link_libraries(ntest_main PUBLIC ntest_ntest)
target_compile_options(ntest_main PRIVATE ${ntest_no_exceptions})
if(NTEST_FREESTANDING)
  target_compile_options(ntest_main PRIVATE -fno-stack-protector)
endif()
set_target_properties(ntest_main PROPERTIES EXPORT_NAME main)
add_library(ntest::main ALIAS ntest_main)

# find_package(ntest): ntest::ntest of the form built, and ntest::main.
if(NTEST_INSTALL)
  include(CMakePackageConfigHelpers)
  install(DIRECTORY include/ntest DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
  install(TARGETS ntest_ntest ntest_main EXPORT ntest-targets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  set(ntest_cmake ${CMAKE_INSTALL_LIBDIR}/cmake/ntest)
  install(EXPORT ntest-targets NAMESPACE ntest:: FILE ntest-targets.cmake
    DESTINATION ${ntest_cmake})
  configure_file(cmake/ntest-config.cmake.in ntest-config.cmake @ONLY)
  set(ntest_arch_independent)
  if(ntest_form STREQUAL "header")
    set(ntest_arch_independent ARCH_INDEPENDENT)
  endif()
  write_basic_package_version_file(ntest-config-version.cmake
    COMPATIBILITY SameMinorVersion ${ntest_arch_independent})
  install(FILES ${CMAKE_CURRENT_BINARY_DIR}/ntest-config.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/ntest-config-version.cmake
    ${PROJECT_SOURCE_DIR}/cmake/ntest.cmake
    ${PROJECT_SOURCE_DIR}/cmake/ntest-discover-tests.cmake
    DESTINATION ${ntest_cmake})
endif()

if(NTEST_BUILD_TESTS)
  enable_testing()
  set(gnu_strict -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic
    -Wconversion -Wshadow -Werror)
  if(MSVC)
    set(strict ${ntest_no_exceptions} ${ntest_warnings})
  else()
    set(strict ${gnu_strict})
  endif()
  set(expect ${CMAKE_COMMAND} -P ${PROJECT_SOURCE_DIR}/tests/expect.cmake)
  set(symbols ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DOBJDUMP=${CMAKE_OBJDUMP}
    -P ${PROJECT_SOURCE_DIR}/tests/symbols.cmake)

  # The tests check the form this tree builds, and no other: CI builds a
  # tree of each (.github/workflows/ci.yml). Hosted, the example, ntest's
  # tests of itself and programs that fail on purpose; freestanding,
  # tests/freestanding*.cpp with ntest's tests of itself.
  if(NOT ntest_form STREQUAL "header")
    target_compile_options(ntest_ntest PRIVATE ${strict})
  endif()
  target_compile_options(ntest_main PRIVATE ${strict})
  set(library)
  if(NOT ntest_form STREQUAL "header")
    set(library $<TARGET_FILE:ntest_ntest>)
  endif()

  # A program of tests: strict, and, with GCC or Clang, linked without the
  # C++ library, which proves ntest needs none of it.
  function(ntest_program name)
    add_executable(${name} ${ARGN})
    target_compile_options(${name} PRIVATE ${strict})
    if(NOT MSVC)
      target_link_options(${name} PRIVATE -nostdlib++)
    endif()
  endfunction()

  if(NOT NTEST_FREESTANDING)
    find_package(Threads REQUIRED)
    ntest_program(ntest_example examples/minimal/test.cpp)
    ntest_program(ntest_self tests/self.cpp)
    ntest_program(ntest_main_tests tests/no_main.cpp)
    ntest_program(ntest_same_line tests/same_line.cpp)
    ntest_program(ntest_failing tests/failing.cpp)
    ntest_program(ntest_duplicate tests/duplicate.cpp)
    ntest_program(ntest_discover tests/discover.cpp)
    if(UNIX)
      ntest_program(ntest_death tests/death.cpp)
      ntest_program(ntest_death_failing tests/death_failing.cpp)
    endif()
    target_link_libraries(ntest_example PRIVATE ntest::ntest)
    target_link_libraries(ntest_self PRIVATE ntest::main Threads::Threads)
    target_link_libraries(ntest_main_tests PRIVATE ntest::main)
    target_link_libraries(ntest_same_line PRIVATE ntest::main)
    target_link_libraries(ntest_failing PRIVATE ntest::ntest Threads::Threads)
    target_link_libraries(ntest_duplicate PRIVATE ntest::ntest)
    target_link_libraries(ntest_discover PRIVATE ntest::main)
    ntest_discover_tests(ntest_discover PROPERTIES LABELS discover)
    add_test(NAME discover_selftest COMMAND ${CMAKE_COMMAND}
      -DCTEST=${CMAKE_CTEST_COMMAND} -DBUILD_DIR=${CMAKE_BINARY_DIR}
      -P ${PROJECT_SOURCE_DIR}/tests/discover_check.cmake)
    if(UNIX)
      target_link_libraries(ntest_death PRIVATE ntest::main)
      target_link_libraries(ntest_death_failing PRIVATE ntest::main)
      add_test(NAME death COMMAND ntest_death)
      add_test(NAME failing_death COMMAND ${expect} EXIT 1
        OUT "death test: child exited with code 0 \\[test fail/death\\]\nFAILED fail/death\n1 test, 0 passed, 1 failed"
        -- $<TARGET_FILE:ntest_death_failing> fail/death)
      # the message cut where its buffer of 1024 ends: 967 of the child's x
      string(REPEAT x 967 cut)
      add_test(NAME failing_death_output COMMAND ${expect} EXIT 1
        OUT "death test: child stderr did not match \"never\"; stderr: ${cut} \\[test fail/long_stderr\\]\nFAILED fail/long_stderr\n1 test, 0 passed, 1 failed"
        -- $<TARGET_FILE:ntest_death_failing> fail/long_stderr)
    endif()
    # with exceptions, and the C++ runtime they need
    add_executable(ntest_exceptions tests/exceptions.cpp)
    target_link_libraries(ntest_exceptions PRIVATE ntest::ntest)
    if(MSVC)
      target_compile_options(ntest_exceptions PRIVATE /EHsc ${ntest_warnings})
    else()
      target_compile_options(ntest_exceptions PRIVATE -fexceptions -Wall
        -Wextra -Wpedantic -Wconversion -Wshadow -Werror)
    endif()

    add_test(NAME example COMMAND ntest_example)
    add_test(NAME self COMMAND ntest_self)
    add_test(NAME valued_list COMMAND ${expect}
      OUT "^valued/values<1>\nvalued/values<2>\nvalued/values<3>\nvalued/bool<false>\nvalued/bool<true>\nvalued/fixture<10>\nvalued/fixture<20>\n$"
      -- $<TARGET_FILE:ntest_self> --list valued/)
    add_test(NAME main COMMAND ${expect} OUT "^1 test, 1 passed, 0 failed"
      -- $<TARGET_FILE:ntest_main_tests>)
    # tests on one line of two headers of one unit
    add_test(NAME same_line COMMAND ${expect}
      OUT "^20 tests, 20 passed, 0 failed"
      -- $<TARGET_FILE:ntest_same_line>)
    # the example's undefined symbols and the library's
    if(NOT MSVC)
      add_test(NAME symbols COMMAND ${symbols} $<TARGET_FILE:ntest_example>
        ${library})
    endif()
    if(MSVC)
      # tests/windows.cpp after <windows.h> too, _WIN32 its declarations.
      foreach(name before after)
        add_library(ntest_windows_${name} OBJECT tests/windows.cpp)
        target_include_directories(ntest_windows_${name} PRIVATE
          ${PROJECT_SOURCE_DIR}/include)
        target_compile_features(ntest_windows_${name} PRIVATE cxx_std_17)
        target_compile_options(ntest_windows_${name} PRIVATE ${strict})
      endforeach()
      target_compile_options(ntest_windows_after PRIVATE /FIwindows.h)
    endif()

    # Failures, one line each, as test.hpp specifies them.
    set(failing -- $<TARGET_FILE:ntest_failing>)
    set(at "[^\n]*tests[/\\\\]failing.cpp:[0-9]+: error: ")
    if(WIN32)
      set(failing_summary "27 tests, 8 passed, 16 failed, 3 skipped")
    else()
      set(failing_summary "28 tests, 8 passed, 17 failed, 3 skipped")
    endif()
    add_test(NAME failing_all COMMAND ${expect} EXIT 1
      OUT "\n${failing_summary}, [0-9]+ checks, [0-9.]+ ms\n$"
      OUT "FAILED fail/check\n" NOT "PASSED"
      ${failing})
    add_test(NAME failing_check COMMAND ${expect} EXIT 1
      OUT "^${at}NTEST_CHECK\\(1 \\+ 1 == 3\\) failed \\[test fail/check\\]\nFAILED fail/check\n1 test, 0 passed, 1 failed, 0 skipped, 1 check, "
      ${failing} fail/check)
    add_test(NAME failing_eq COMMAND ${expect} EXIT 1
      OUT "${at}NTEST_CHECK_EQ\\(a, b\\) failed: 1 vs 2 \\[test fail/eq\\]\n"
      ${failing} fail/eq)
    add_test(NAME failing_compare COMMAND ${expect} EXIT 1
      OUT "NTEST_CHECK_NE\\(0.5, 0.5\\) failed: 0.5 vs 0.5 \\[test fail/compare\\]"
      OUT "NTEST_CHECK_LT\\('b', 'a'\\) failed: 'b' vs 'a' "
      OUT "NTEST_CHECK_LE\\(Color::green, Color::red\\) failed: 2 vs 1 "
      OUT "NTEST_CHECK_GT\\(static_cast<int \\*>\\(nullptr\\), static_cast<int \\*>\\(nullptr\\)\\) failed: nullptr vs nullptr "
      OUT "NTEST_CHECK_GE\\(-1, 0\\) failed: -1 vs 0 "
      OUT "NTEST_CHECK_EQ\\(\\(Point{1, 2}\\), \\(Point{3, 4}\\)\\) failed: {1, 2} vs {3, 4} "
      OUT "NTEST_CHECK_NE\\(Opaque{1}, Opaque{1}\\) failed: {\\?} vs {\\?} "
      OUT "NTEST_CHECK_EQ\\(true, false\\) failed: true vs false "
      OUT "NTEST_CHECK_EQ\\(0.1f, 0.2f\\) failed: 0.1f vs 0.2f "
      LINES 9 "${at}NTEST_CHECK_[A-Z]+\\(.*\\) failed: .* \\[test fail/compare\\]"
      ${failing} fail/compare)
    add_test(NAME failing_str COMMAND ${expect} EXIT 1
      OUT "NTEST_CHECK_STR_EQ\\(s, \"abd\"\\) failed: \"abc\" vs \"abd\" "
      OUT "NTEST_CHECK_STR_NE\\(s, \"abc\"\\) failed: \"abc\" vs \"abc\" "
      OUT "NTEST_CHECK_STR_EQ\\(none, \"tab\\\\there\"\\) failed: nullptr vs \"tab\\\\there\" "
      ${failing} fail/str)
    add_test(NAME failing_require COMMAND ${expect} EXIT 1
      OUT "NTEST_REQUIRE_EQ\\(2 \\* 2, 5\\) failed: 4 vs 5 \\[test fail/require\\]"
      NOT "past the REQUIRE" ${failing} fail/require)
    add_test(NAME failing_message COMMAND ${expect} EXIT 1
      OUT "${at}custom text \\[test fail/message\\]\n" ${failing} fail/message)
    add_test(NAME failing_info COMMAND ${expect} EXIT 1
      OUT "${at}NTEST_CHECK_NE\\(i, 2\\) failed: 2 vs 2 \\[test fail/info\\]\n[^\n]*failing.cpp:[0-9]+: note: outer\n[^\n]*failing.cpp:[0-9]+: note: i=2 half 1\n${at}NTEST_CHECK\\(false\\) failed \\[test fail/info\\]\n[^\n]*: note: outer\nFAILED"
      ${failing} fail/info)
    add_test(NAME failing_message_values COMMAND ${expect} EXIT 1
      OUT "${at}NTEST_CHECK_MSG\\(false\\) failed \\[test fail/message_values\\]\n[^\n]*failing.cpp:[0-9]+: note: x=3 calls=0\n"
      OUT "${at}NTEST_CHECK_EQ_MSG\\(1, 2\\) failed: 1 vs 2 \\[test fail/message_values\\]\n[^\n]*: note: a=3\n"
      OUT "${at}NTEST_ERROR failed \\[test fail/message_values\\]\n[^\n]*: note: non-fatal 4\nFAILED fail/message_values"
      ${failing} fail/message_values)
    add_test(NAME failing_fail_msg COMMAND ${expect} EXIT 1
      OUT "${at}NTEST_FAIL_MSG failed \\[test fail/fail_msg\\]\n[^\n]*: note: ended 5\nFAILED fail/fail_msg"
      NOT "past" ${failing} fail/fail_msg)
    add_test(NAME failing_skip COMMAND ${expect}
      OUT "^SKIPPED skip/plain: not here\n1 test, 0 passed, 0 failed, 1 skipped, 0 checks"
      ${failing} skip/plain)
    add_test(NAME failing_skip_temporary COMMAND ${expect}
      OUT "^SKIPPED skip/temporary: temporary\n"
      ${failing} skip/temporary)
    add_test(NAME failing_skip_failed COMMAND ${expect} EXIT 1
      OUT "FAILED skip/failed\n1 test, 0 passed, 1 failed, 0 skipped"
      ${failing} skip/failed)
    add_test(NAME failing_quiet COMMAND ${expect} EXIT 1
      OUT "^${at}NTEST_CHECK\\(1 \\+ 1 == 3\\) failed \\[test fail/check\\]\nFAILED fail/check\n3 tests, 1 passed, 1 failed, 1 skipped"
      ${failing} -q fail/check skip/plain pass/one)
    add_test(NAME failing_verbose COMMAND ${expect}
      OUT "^RUN pass/one\nPASSED pass/one \\([0-9]+\\.[0-9][0-9][0-9] ms\\)\nRUN skip/plain\nSKIPPED skip/plain: not here \\([0-9.]+ ms\\)\n2 tests"
      ${failing} --verbose pass/one skip/plain)
    # fixtures: the tear-down after a REQUIRE, a set-up that fails or skips
    add_test(NAME failing_fixture_require COMMAND ${expect} EXIT 1
      OUT "NTEST_REQUIRE\\(teardown == 0\\) failed \\[test fixture/require\\]\n${at}NTEST_CHECK_EQ\\(teardown, 0\\) failed: 1 vs 0 \\[test fixture/require\\]\nFAILED"
      NOT "past the REQUIRE" ${failing} fixture/require)
    add_test(NAME failing_fixture_setup COMMAND ${expect} EXIT 1
      OUT "${at}set-up failed \\[test fixture/setup_fails\\]\nFAILED fixture/setup_fails\nSKIPPED fixture/setup_skips: no device\n2 tests, 0 passed, 1 failed, 1 skipped"
      NOT "the body ran" ${failing} fixture/setup)
    # typed tests: an instance each, by name
    add_test(NAME failing_typed_list COMMAND ${expect}
      OUT "^typed/size<int>\ntyped/size<long>\ntyped/size<Pair<int, long long>>\ntyped/size<Point>\ntyped/fixture<int>\ntyped/fixture<double>\n$"
      ${failing} --list typed)
    add_test(NAME failing_typed_one COMMAND ${expect}
      OUT "^1 test, 1 passed" ${failing} "typed/size<long>")
    add_test(NAME failing_typed COMMAND ${expect} EXIT 1
      OUT "${at}NTEST_CHECK_LE\\(sizeof\\(T\\), 8u\\) failed: 16 vs 8 \\[test typed/size<Pair<int, long long>>\\]\nFAILED typed/size<Pair<int, long long>>\n"
      NOT "FAILED typed/size<(int|long|Point)>"
      OUT "${at}NTEST_CHECK_EQ\\(this->value, T\\(2\\)\\) failed: 1 vs 2 \\[test typed/fixture<double>\\]"
      ${failing} typed/)
    # selection
    add_test(NAME failing_list COMMAND ${expect}
      OUT "^pass/one\npass/two\npass/three\npass/four\npass/five\n$"
      ${failing} --list ^pass/)
    add_test(NAME failing_select COMMAND ${expect}
      OUT "^2 tests, 2 passed, 0 failed, 0 skipped, 2 checks"
      ${failing} pass/one "^pass/t" -x two --exclude=nothing)
    add_test(NAME failing_exclude COMMAND ${expect}
      OUT "^4 tests, 4 passed" ${failing} --exclude "^(fail|skip|fixture|typed|threads)/" -x one)
    add_test(NAME failing_no_match COMMAND ${expect} EXIT 2
      ERR "^ntest: no test matches\n$" ${failing} nosuchtest)
    add_test(NAME failing_list_no_match COMMAND ${expect} EXIT 2
      ERR "no test matches" NOT "." ${failing} --list pass -x pass)
    add_test(NAME failing_bad_regex COMMAND ${expect} EXIT 2
      ERR "^ntest: bad regex: pass{2}\n                      \\^ {n,m} is not taken"
      ${failing} pass "pass{2}")
    add_test(NAME failing_unknown COMMAND ${expect} EXIT 2
      ERR "^ntest: unknown option --nope\nusage: " NOT "."
      ${failing} --nope)
    add_test(NAME failing_bad_repeat COMMAND ${expect} EXIT 2
      ERR "^ntest: --repeat needs a number, 1 or more: 0\n" ${failing} --repeat 0)
    add_test(NAME failing_help COMMAND ${expect}
      OUT "^usage: .* \\[options\\] \\[REGEX...\\]\n" ${failing} -h)
    add_test(NAME failing_dash COMMAND ${expect} EXIT 2
      ERR "no test matches" ${failing} -- --list)
    add_test(NAME failing_repeat COMMAND ${expect}
      OUT "^3 tests, 3 passed, 0 failed, 0 skipped, 3 checks"
      ${failing} --repeat 3 pass/one)
    add_test(NAME failing_shuffle COMMAND ${expect} TWICE
      OUT "^shuffle seed 7\n" OUT "\n10 tests, 10 passed, .*, seed 7\n$"
      NOT "RUN pass/one\n.*RUN pass/two\n.*RUN pass/three\n.*RUN pass/four\n.*RUN pass/five\n.*RUN pass/one\n.*RUN pass/two\n.*RUN pass/three\n.*RUN pass/four\n.*RUN pass/five\n"
      ${failing} -v --shuffle=7 --repeat=2 ^pass/)
    add_test(NAME failing_fail_fast COMMAND ${expect} EXIT 1
      OUT "FAILED fail/check\nstopped after the first failure \\(--fail-fast\\)\n2 tests, 1 passed, 1 failed"
      NOT "fail/eq" ${failing} --fail-fast pass/one fail/)
    if(NOT WIN32)
      add_test(NAME failing_threads COMMAND ${expect} EXIT 1
        LINES 200 "${at}NTEST_CHECK_EQ\\(i, -1\\) failed: [0-9]+ vs -1 \\[test threads/failures\\]"
        OUT "\n1 test, 0 passed, 1 failed, 0 skipped, 204 checks"
        ${failing} threads/)
    endif()
    # exact names: --run, and --run-stdin of a file (a \r\n, an empty
    # line, none at the end)
    add_test(NAME failing_run COMMAND ${expect} EXIT 1
      OUT "\\[test typed/size<Pair<int, long long>>\\]\nFAILED typed/size<Pair<int, long long>>\n2 tests, 1 passed, 1 failed"
      NOT "PASSED"
      ${failing} -q --run "typed/size<Pair<int, long long>>" --run=pass/one)
    add_test(NAME failing_run_list COMMAND ${expect}
      OUT "^pass/one\npass/three\n$" ${failing} --list --run pass/one ^pass/t -x two)
    add_test(NAME failing_run_unknown COMMAND ${expect} EXIT 2
      ERR "^ntest: no test named \"typed/size\"\n$" NOT "."
      ${failing} --run pass/one --run typed/size)
    add_test(NAME failing_run_none COMMAND ${expect} EXIT 2
      ERR "^ntest: --run needs a NAME\nusage: " ${failing} --run)
    set(names ${CMAKE_CURRENT_BINARY_DIR}/names)
    if(WIN32)
      file(WRITE ${names}.txt "pass/one\n\ntyped/size<Pair<int, long long>>\nskip/plain")
    else()
      file(WRITE ${names}.txt "pass/one\r\n\ntyped/size<Pair<int, long long>>\nskip/plain")
    endif()
    file(WRITE ${names}_unknown.txt "pass/one\nnosuch\n")
    file(WRITE ${names}_empty.txt "")
    add_test(NAME failing_run_stdin COMMAND ${expect} EXIT 1 IN ${names}.txt
      OUT "^SKIPPED skip/plain: not here\n"
      OUT "\nFAILED typed/size<Pair<int, long long>>\n3 tests, 1 passed, 1 failed, 1 skipped, 2 checks"
      ${failing} --run-stdin)
    add_test(NAME failing_run_stdin_unknown COMMAND ${expect} EXIT 2
      IN ${names}_unknown.txt ERR "^ntest: no test named \"nosuch\"\n$"
      NOT "." ${failing} --run-stdin)
    add_test(NAME failing_run_stdin_empty COMMAND ${expect} EXIT 2
      IN ${names}_empty.txt ERR "^ntest: no test matches\n$" ${failing} --run-stdin)
    # --json: the lines, joined; in them FILE is a place's file, NS a time,
    # NAME and TEXT of the escaped test (fail/json)
    function(ntest_json var)
      list(JOIN ARGN "\n" lines)
      string(REPLACE "FILE" [=["file":"[^"]*tests[^"]*failing.cpp"]=] lines
        "${lines}")
      string(REPLACE "NS" [=["ns":[0-9]+]=] lines "${lines}")
      string(REPLACE "NAME" [=["fail/json \\"q\\" \\\\ \\u0009\\u0001"]=]
        lines "${lines}")
      string(REPLACE "TEXT" [=["NTEST_CHECK_STR_EQ\(s, \\"x\\"\) failed: \\"a\\\\tb\\" vs \\"x\\""]=]
        lines "${lines}")
      set(${var} "${lines}" PARENT_SCOPE)
    endfunction()
    # --list: a typed test's each type at the line of its macro
    ntest_json(json [=[{"ntest":1}]=]
      [=[{"test":"typed/size<int>",FILE,"line":115}]=]
      [=[{"test":"typed/size<long>",FILE,"line":115}]=]
      [=[{"test":"typed/size<Pair<int, long long>>",FILE,"line":115}]=]
      [=[{"test":"typed/size<Point>",FILE,"line":115}]=]
      [=[{"test":"typed/fixture<int>",FILE,"line":122}]=]
      [=[{"test":"typed/fixture<double>",FILE,"line":122}]=])
    add_test(NAME failing_json_list COMMAND ${expect} OUT "^${json}\n$"
      ${failing} --list --json typed/)
    ntest_json(json [=[{"ntest":1}]=]
      [=[{"test":"fail/json \\"q\\" \\\\ \\u0009\\u0001",FILE,"line":130}]=])
    add_test(NAME failing_json_list_escape COMMAND ${expect}
      OUT "^${json}\n$" ${failing} --list --json ^fail/json)
    # a run: passed, failed, skipped, in the order registered; no text
    ntest_json(json [=[{"ntest":1}]=]
      [=[{"start":"pass/one",FILE,"line":40}]=]
      [=[{"end":"pass/one","outcome":"passed","checks":1,NS}]=]
      [=[{"start":"fail/eq",FILE,"line":48}]=]
      [=[{"failure":"fail/eq",FILE,"line":50,"text":"NTEST_CHECK_EQ\(a, b\) failed: 1 vs 2","notes":\[\]}]=]
      [=[{"end":"fail/eq","outcome":"failed","checks":1,NS}]=]
      [=[{"start":"skip/plain",FILE,"line":88}]=]
      [=[{"end":"skip/plain","outcome":"skipped","why":"not here","checks":0,NS}]=]
      [=[{"tests":3,"passed":1,"failed":1,"skipped":1,"checks":2,NS}]=])
    add_test(NAME failing_json_run COMMAND ${expect} EXIT 1 OUT "^${json}\n$"
      ${failing} --json -v --run skip/plain --run fail/eq --run=pass/one)
    # a failure's notes, outermost first
    ntest_json(json
      [=[{"failure":"fail/info",FILE,"line":83,"text":"NTEST_CHECK_NE\(i, 2\) failed: 2 vs 2","notes":\[{FILE,"line":80,"text":"outer"},{FILE,"line":82,"text":"i=2 half 1"}\]}]=]
      [=[{"failure":"fail/info",FILE,"line":85,"text":"NTEST_CHECK\(false\) failed","notes":\[{FILE,"line":80,"text":"outer"}\]}]=]
      [=[{"end":"fail/info","outcome":"failed","checks":5,NS}]=])
    add_test(NAME failing_json_notes COMMAND ${expect} EXIT 1
      OUT "\n${json}\n" ${failing} --json fail/info)
    # escaped: the name's quotes, backslash, tab and \x01, the text's, the
    # note's line break; with --repeat, the repetition
    set(json [=[{"ntest":1}]=])
    foreach(r 0 1)
      ntest_json(json ${json}
        "{\"start\":NAME,FILE,\"line\":130,\"repetition\":${r}}"
        "{\"failure\":NAME,FILE,\"line\":133,\"repetition\":${r},\"text\":TEXT,\"notes\":\\[{FILE,\"line\":131,\"text\":\"line\\\\u000abreak\"}\\]}"
        "{\"end\":NAME,\"repetition\":${r},\"outcome\":\"failed\",\"checks\":1,NS}")
    endforeach()
    ntest_json(json ${json}
      [=[{"tests":2,"passed":0,"failed":2,"skipped":0,"checks":2,NS}]=])
    add_test(NAME failing_json_escape COMMAND ${expect} EXIT 1
      OUT "^${json}\n$" ${failing} --json --repeat 2 ^fail/json)
    # --shuffle's seed, first and last; --fail-fast stopped
    ntest_json(json [=[{"ntest":1}]=] [=[{"seed":7}]=] [=[{"start":"fail/]=])
    ntest_json(last
      [=[{"tests":1,"passed":0,"failed":1,"skipped":0,"checks":[0-9]+,NS,"seed":7,"stopped":true}]=])
    add_test(NAME failing_json_shuffle COMMAND ${expect} EXIT 1
      OUT "^${json}" OUT "\n${last}\n$" NOT "FAILED|stopped after|shuffle seed"
      ${failing} --json --shuffle=7 --fail-fast fail/)
    add_test(NAME failing_json_stdin COMMAND ${expect} EXIT 1 IN ${names}.txt
      LINES 3 [=[{"start":"(pass/one|skip/plain|typed/size<Pair<int, long long>>)",.*}]=]
      OUT [=["tests":3,"passed":1,"failed":1,"skipped":1,]=]
      ${failing} --run-stdin --json)
    add_test(NAME duplicate COMMAND ${expect} EXIT 2
      ERR "duplicate.cpp:13: error: test \"twice\" defined again \\(first at [^\n]*duplicate.cpp:11\\)\n"
      ERR "duplicate.cpp:14: error: test \"typed<int>\" defined again \\(first at [^\n]*duplicate.cpp:14\\)"
      NOT "." -- $<TARGET_FILE:ntest_duplicate> --list)
    add_test(NAME exceptions COMMAND ${expect} EXIT 1
      OUT "NTEST_CHECK_THROWS\\(thrower\\(0\\)\\) failed: nothing thrown \\[test throws/fail\\]"
      OUT "NTEST_CHECK_THROWS_AS\\(thrower\\(0\\), Error\\) failed: nothing thrown "
      OUT "NTEST_CHECK_THROWS_AS\\(throw Other{}, Error\\) failed: it threw another type "
      OUT "NTEST_CHECK_NOTHROW\\(thrower\\(5\\)\\) failed: it threw "
      OUT "NTEST_REQUIRE_THROWS\\(thrower\\(0\\)\\) failed: nothing thrown "
      OUT "exceptions.cpp:[0-9]+: error: uncaught exception \\[test throws/uncaught\\]"
      OUT "exceptions.cpp:[0-9]+: error: uncaught exception \\[test throws/fixture\\]"
      OUT "\n5 tests, 2 passed, 3 failed"
      NOT "past the|body ran|FAILED throws/pass"
      -- $<TARGET_FILE:ntest_exceptions>)

    # A program compiled for another ntest than the library it links (here
    # freestanding, the library hosted) does not link: its names are in
    # another inline namespace (platform.hpp).
    if(NOT ntest_form STREQUAL "header")
      add_executable(ntest_abi_mismatch EXCLUDE_FROM_ALL
        examples/minimal/test.cpp)
      target_link_libraries(ntest_abi_mismatch PRIVATE ntest::ntest)
      target_compile_definitions(ntest_abi_mismatch PRIVATE NTEST_FREESTANDING)
      add_test(NAME abi_tag COMMAND ${CMAKE_COMMAND} --build
        ${CMAKE_BINARY_DIR} --target ntest_abi_mismatch --config $<CONFIG>)
      set_tests_properties(abi_tag PROPERTIES PASS_REGULAR_EXPRESSION
        "(undefined (reference to|symbol)|unresolved external symbol).*v[0-9]+_linked_freestanding")
    endif()

    # Used by another project: header-only and static, by add_subdirectory
    # and FetchContent (in the header-only tree: it builds both itself).
    if(ntest_form STREQUAL "header")
      add_test(NAME consumer COMMAND ${CMAKE_COMMAND}
        -DSOURCE=${PROJECT_SOURCE_DIR} -DBINARY=${CMAKE_BINARY_DIR}/consumer
        -DGENERATOR=${CMAKE_GENERATOR} -DCXX=${CMAKE_CXX_COMPILER}
        -DCONFIG=$<CONFIG> -DPLATFORM=${CMAKE_GENERATOR_PLATFORM}
        -P ${PROJECT_SOURCE_DIR}/tests/consumer.cmake)
    endif()
  else()
    # A freestanding program with the hooks (tests/freestanding.cpp), which
    # call the C library, linked here so the test runs it, with ntest's
    # tests of itself.
    ntest_program(ntest_freestanding tests/freestanding.cpp tests/self.cpp)
    target_link_libraries(ntest_freestanding PRIVATE ntest::ntest)
    add_test(NAME freestanding COMMAND ${expect}
      OUT "^[0-9]+ tests, [0-9]+ passed, 0 failed, 0 skipped"
      -- $<TARGET_FILE:ntest_freestanding> -x fails)
    add_test(NAME freestanding_fails COMMAND ${expect} EXIT 1
      OUT "NTEST_CHECK_EQ\\(0.25, 0.5\\) failed: 0.25 vs 0.5 \\[test freestanding/fails\\]\nFAILED freestanding/fails\n1 test, 0 passed, 1 failed, 0 skipped, 1 check, [0-9.]+ ms\n$"
      -- $<TARGET_FILE:ntest_freestanding> fails)

    # A freestanding program on Linux without the C library or hooks:
    # static, its own start, ntest's system calls its own (x86_64 and
    # aarch64, which tests/freestanding_linux.cpp starts on).
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND
        CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64|aarch64|arm64)$")
      ntest_program(ntest_freestanding_linux tests/freestanding_linux.cpp
        tests/self.cpp)
      target_link_libraries(ntest_freestanding_linux PRIVATE ntest::ntest)
      target_compile_options(ntest_freestanding_linux PRIVATE
        -fno-stack-protector)
      target_link_options(ntest_freestanding_linux PRIVATE -nostdlib -static)
      add_test(NAME freestanding_linux COMMAND ${expect}
        OUT "^[0-9]+ tests, [0-9]+ passed, 0 failed, 0 skipped"
        -- $<TARGET_FILE:ntest_freestanding_linux> -x fails)
      add_test(NAME freestanding_linux_fails COMMAND ${expect} EXIT 1
        OUT "NTEST_CHECK_EQ\\(0.25, 0.5\\) failed: 0.25 vs 0.5 \\[test freestanding_linux/fails\\]\nFAILED freestanding_linux/fails\n1 test, 0 passed, 1 failed, 0 skipped, 1 check, [0-9.]+ ms\n$"
        -- $<TARGET_FILE:ntest_freestanding_linux> fails)
      add_test(NAME freestanding_linux_errors COMMAND ${expect} EXIT 2
        ERR "^ntest: unknown option --nope\nusage: "
        -- $<TARGET_FILE:ntest_freestanding_linux> --nope)
      # names on standard input, by ntest's read system call; JSON lines
      set(names ${CMAKE_CURRENT_BINARY_DIR}/names.txt)
      file(WRITE ${names} "print/float\nregex/search\n")
      set(json_tail [=[{"tests":2,"passed":2,"failed":0,"skipped":0,"checks":[0-9]+,"ns":[0-9]+}]=])
      add_test(NAME freestanding_json COMMAND ${expect} IN ${names}
        OUT [=[^{"ntest":1}
{"start":"regex/search",]=] OUT "\n${json_tail}\n$"
        -- $<TARGET_FILE:ntest_freestanding> --json --run-stdin)
      add_test(NAME freestanding_linux_json COMMAND ${expect} IN ${names}
        LINES 2 [=[{"end":"(print/float|regex/search)","outcome":"passed",.*}]=]
        OUT "\n${json_tail}\n$"
        -- $<TARGET_FILE:ntest_freestanding_linux> --json --run-stdin)
      add_test(NAME freestanding_linux_list COMMAND ${expect}
        OUT [=[^{"ntest":1}
{"test":"freestanding_linux/fails","file":"[^"]*tests/freestanding_linux.cpp","line":[0-9]+}
$]=]
        -- $<TARGET_FILE:ntest_freestanding_linux> --list --json
        --run freestanding_linux/fails)
      # no undefined symbol but the hooks, weak
      add_test(NAME freestanding_linux_symbols COMMAND ${symbols} FREESTANDING
        $<TARGET_FILE:ntest_freestanding_linux>)

      # compiled for another ntest (by the C library's hooks): no link
      if(NOT ntest_form STREQUAL "header")
        add_executable(ntest_abi_mismatch EXCLUDE_FROM_ALL
          tests/freestanding.cpp)
        target_link_libraries(ntest_abi_mismatch PRIVATE ntest::ntest)
        target_compile_definitions(ntest_abi_mismatch PRIVATE
          NTEST_NO_SYSCALLS)
        add_test(NAME abi_tag COMMAND ${CMAKE_COMMAND} --build
          ${CMAKE_BINARY_DIR} --target ntest_abi_mismatch --config $<CONFIG>)
        set_tests_properties(abi_tag PROPERTIES PASS_REGULAR_EXPRESSION
          "undefined (reference to|symbol).*v[0-9]+_linked_freestanding")
      endif()
    endif()
  endif()

  # The Windows programs, when MinGW-w64's compiler is here: built by it
  # directly, in windows/ (windows/ntest_example.exe ...), with the same
  # flags and warnings, without the C++ library, its runtime linked in:
  # header-only, or, of a tree that builds a library, with ntest static
  # (NTEST_LINKED, src/ntest.cpp compiled to windows/ntest.obj; a DLL would
  # be a library of ntest's beside the program). tests/windows.cpp is
  # compiled with ntest's definitions before <windows.h>, and after it
  # (-include windows.h), as is the example. The test `windows` checks
  # them, and runs them where this host runs Windows programs (WSL's
  # interop, Wine), else is skipped.
  if(NOT MSVC AND NOT NTEST_FREESTANDING)
    find_program(NTEST_MINGW_CXX x86_64-w64-mingw32-g++)
    find_program(NTEST_MINGW_NM x86_64-w64-mingw32-nm)
    find_program(NTEST_MINGW_OBJDUMP x86_64-w64-mingw32-objdump)
  endif()
  if(NTEST_MINGW_CXX AND NTEST_MINGW_NM AND NTEST_MINGW_OBJDUMP AND
      NOT NTEST_FREESTANDING)
    file(GLOB headers ${PROJECT_SOURCE_DIR}/include/ntest/*.hpp
      ${PROJECT_SOURCE_DIR}/include/ntest/detail/*.hpp)
    # the build type's flags, as the Linux programs'
    string(TOUPPER "${CMAKE_BUILD_TYPE}" type)
    separate_arguments(optimize UNIX_COMMAND
      "${CMAKE_CXX_FLAGS} ${CMAKE_CXX_FLAGS_${type}}")
    set(windows_flags -std=c++17 ${optimize} ${gnu_strict}
      -I${PROJECT_SOURCE_DIR}/include)
    set(windows ${CMAKE_CURRENT_BINARY_DIR}/windows)
    set(windows_library)
    if(NOT ntest_form STREQUAL "header")
      list(APPEND windows_flags -DNTEST_LINKED)
      set(windows_library ${windows}/ntest.obj)
    endif()
    file(MAKE_DIRECTORY ${windows})
    set(windows_outputs)
    set(sources example:examples/minimal/test.cpp self:tests/self.cpp
      main:src/main.cpp after:tests/windows.cpp)
    if(windows_library)
      list(APPEND sources ntest:src/ntest.cpp)
    endif()
    foreach(program ${sources} example_windows_h:examples/minimal/test.cpp
        before:tests/windows.cpp)
      string(REPLACE ":" ";" program ${program})
      list(GET program 0 name)
      list(GET program 1 source)
      set(object ${windows}/${name}.obj)
      set(include)
      if(name MATCHES "^(example_windows_h|before)$")
        set(include -include windows.h)
      endif()
      add_custom_command(OUTPUT ${object}
        COMMAND ${NTEST_MINGW_CXX} ${windows_flags} ${include} -c
          ${PROJECT_SOURCE_DIR}/${source} -o ${object}
        DEPENDS ${PROJECT_SOURCE_DIR}/${source} ${headers}
        COMMENT "Compiling ${source} for Windows" VERBATIM)
      list(APPEND windows_outputs ${object})
    endforeach()
    set(windows_programs)
    foreach(program example:example self:self,main)
      string(REPLACE ":" ";" program ${program})
      list(GET program 0 name)
      list(GET program 1 objects)
      string(REPLACE "," ";" objects ${objects})
      list(TRANSFORM objects PREPEND ${windows}/)
      list(TRANSFORM objects APPEND .obj)
      set(exe ${windows}/ntest_${name}.exe)
      add_custom_command(OUTPUT ${exe}
        COMMAND ${NTEST_MINGW_CXX} ${objects} ${windows_library} -o ${exe}
          -nostdlib++ -static
        DEPENDS ${objects} ${windows_library}
        COMMENT "Linking ntest_${name}.exe" VERBATIM)
      list(APPEND windows_outputs ${exe})
      list(APPEND windows_programs ${exe})
    endforeach()
    add_custom_target(ntest_windows ALL DEPENDS ${windows_outputs})
    add_test(NAME windows COMMAND ${CMAKE_COMMAND} -DNM=${NTEST_MINGW_NM}
      -DOBJDUMP=${NTEST_MINGW_OBJDUMP}
      -P ${PROJECT_SOURCE_DIR}/tests/windows.cmake ${windows_programs}
      ${windows}/example.obj ${windows}/self.obj ${windows_library})
    # 77: it cannot run a Windows program here
    set_tests_properties(windows PROPERTIES SKIP_RETURN_CODE 77)
  endif()
endif()
