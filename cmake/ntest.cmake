# ntest's CTest discovery: ntest_discover_tests(target) registers one CTest
# test per case, by running the target with `--list --json` after it links.
# The discovered tests are named as ntest names them, with optional prefix
# and suffix, and run with `--run NAME`, so a name with regex characters is
# still selected exactly.
#
#   include(ntest)         # with ntest's cmake/ on CMAKE_MODULE_PATH, or
#   include(<ntest>/cmake/ntest.cmake)
#   ntest_discover_tests(my_tests
#       [TEST_PREFIX prefix] [TEST_SUFFIX suffix]
#       [WORKING_DIRECTORY dir] [PROPERTIES name value ...]
#       [EXTRA_ARGS arg ...] [DISCOVERY_TIMEOUT seconds])
#
# Requires CMake 3.16. A test binary that has not been built yet fails as
# <target>_NOT_BUILT.

set_property(GLOBAL PROPERTY NTEST_DISCOVER_SCRIPT
  "${CMAKE_CURRENT_LIST_DIR}/ntest-discover-tests.cmake")

function(ntest_discover_tests target)
  set(options "")
  set(one_value TEST_PREFIX TEST_SUFFIX WORKING_DIRECTORY DISCOVERY_TIMEOUT)
  set(multi_value PROPERTIES EXTRA_ARGS)
  cmake_parse_arguments(ARG "${options}" "${one_value}" "${multi_value}" ${ARGN})
  if(ARG_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "ntest_discover_tests(${target}): unknown argument(s): ${ARG_UNPARSED_ARGUMENTS}")
  endif()
  if(NOT TARGET "${target}")
    message(FATAL_ERROR "ntest_discover_tests: '${target}' is not a target")
  endif()
  if(NOT DEFINED ARG_WORKING_DIRECTORY OR ARG_WORKING_DIRECTORY STREQUAL "")
    set(ARG_WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
  endif()
  if(NOT DEFINED ARG_DISCOVERY_TIMEOUT OR ARG_DISCOVERY_TIMEOUT STREQUAL "")
    set(ARG_DISCOVERY_TIMEOUT 5)
  endif()
  get_property(has_counter TARGET "${target}" PROPERTY NTEST_DISCOVER_COUNTER SET)
  if(has_counter)
    get_property(counter TARGET "${target}" PROPERTY NTEST_DISCOVER_COUNTER)
    math(EXPR counter "${counter} + 1")
  else()
    set(counter 1)
  endif()
  set_property(TARGET "${target}" PROPERTY NTEST_DISCOVER_COUNTER "${counter}")

  set(base "${CMAKE_CURRENT_BINARY_DIR}/${target}_ntest_${counter}")
  set(include_file "${base}_include.cmake")
  set(tests_file "${base}_tests.cmake")
  get_property(discover_script GLOBAL PROPERTY NTEST_DISCOVER_SCRIPT)
  list(JOIN ARG_EXTRA_ARGS ";" extra)
  list(JOIN ARG_PROPERTIES ";" properties)
  add_custom_command(TARGET "${target}" POST_BUILD
    BYPRODUCTS "${tests_file}"
    COMMAND "${CMAKE_COMMAND}"
      "-DTEST_EXECUTABLE=$<TARGET_FILE:${target}>"
      "-DTEST_WORKING_DIR=${ARG_WORKING_DIRECTORY}"
      "-DTEST_PREFIX=${ARG_TEST_PREFIX}"
      "-DTEST_SUFFIX=${ARG_TEST_SUFFIX}"
      "-DTEST_EXTRA_ARGS=${extra}"
      "-DTEST_PROPERTIES=${properties}"
      "-DTEST_DISCOVERY_TIMEOUT=${ARG_DISCOVERY_TIMEOUT}"
      "-DCTEST_FILE=${tests_file}"
      -P "${discover_script}"
    VERBATIM)
  file(WRITE "${include_file}"
    "if(EXISTS \"${tests_file}\")\n"
    "  include(\"${tests_file}\")\n"
    "else()\n"
    "  add_test(\"${target}_NOT_BUILT\" \"${target}_NOT_BUILT\")\n"
    "endif()\n")
  set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${include_file}")
endfunction()
