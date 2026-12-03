# A project that uses ntest as its test harness only (tests/consumer.cmake
# builds it): by add_subdirectory, or FetchContent from this tree
# (CONSUMER_MODE), of the form NTEST_HEADER_ONLY says. Its own program is
# installed; its tests link ntest::main where CONSUMER_TESTS.
cmake_minimum_required(VERSION 3.16)
project(consumer LANGUAGES CXX)

option(CONSUMER_TESTS "The consumer's tests" ON)
set(CONSUMER_MODE subdirectory CACHE STRING "subdirectory or fetchcontent")
set(NTEST_SOURCE "" CACHE PATH "ntest's tree")

if(CONSUMER_MODE STREQUAL "fetchcontent")
  include(FetchContent)
  FetchContent_Declare(ntest SOURCE_DIR ${NTEST_SOURCE})
  FetchContent_MakeAvailable(ntest)
else()
  add_subdirectory(${NTEST_SOURCE} ntest)
endif()

add_executable(consumer_app app.cpp)
install(TARGETS consumer_app RUNTIME DESTINATION bin)

if(CONSUMER_TESTS)
  enable_testing()
  add_executable(consumer_tests test.cpp)
  target_link_libraries(consumer_tests PRIVATE ntest::main)
  add_test(NAME consumer COMMAND consumer_tests)
endif()
