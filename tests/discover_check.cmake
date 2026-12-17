cmake_minimum_required(VERSION 3.16)

# Checks that ntest_discover_tests registered the three cases of ntest_discover
# with the `discover` label, then runs them through ctest.

execute_process(
  COMMAND "${CTEST}" --test-dir "${BUILD_DIR}" -L discover -N
  OUTPUT_VARIABLE listing
  ERROR_VARIABLE errors
  RESULT_VARIABLE result)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "ctest -N failed (${result}):\n${listing}\n${errors}")
endif()
foreach(name "discover/first" "discover/second" "discover/say")
  if(NOT listing MATCHES "Test[ ]+#[0-9]+: ${name}")
    message(FATAL_ERROR "discovered test '${name}' is not listed:\n${listing}")
  endif()
endforeach()
string(REGEX MATCHALL "Test[ ]+#[0-9]+: discover/" found "${listing}")
list(LENGTH found count)
if(NOT count EQUAL 3)
  message(FATAL_ERROR "expected 3 discovered tests, got ${count}:\n${listing}")
endif()

execute_process(
  COMMAND "${CTEST}" --test-dir "${BUILD_DIR}" -L discover --output-on-failure
  RESULT_VARIABLE result)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "running the discovered tests failed (${result})")
endif()
