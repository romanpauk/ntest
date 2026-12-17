cmake_minimum_required(VERSION 3.16)

# ntest used by another project (tests/consumer), a ctest test by cmake -P:
# by add_subdirectory and by FetchContent, header-only and static, it
# installs nothing of ntest, has no target of ntest's tests or example,
# builds nothing of ntest that no target of the project links, and the
# project's tests, of ntest::main, build and pass.
#
#   cmake -DSOURCE=<ntest> -DBINARY=<dir> -DGENERATOR=<g> -DCXX=<compiler>
#         -P consumer.cmake
set(failures)
function(step)
  execute_process(COMMAND ${ARGN} RESULT_VARIABLE status OUTPUT_VARIABLE out
    ERROR_VARIABLE out)
  if(NOT status EQUAL 0)
    message(FATAL_ERROR "${ARGN}: ${status}\n${out}")
  endif()
  set(out "${out}" PARENT_SCOPE)
endfunction()
foreach(mode subdirectory fetchcontent)
  foreach(form header static)
    set(dir ${BINARY}/${mode}-${form})
    file(REMOVE_RECURSE ${dir})
    set(header_only ON)
    if(form STREQUAL "static")
      set(header_only OFF)
    endif()
    set(configure ${CMAKE_COMMAND} -S ${SOURCE}/tests/consumer -B ${dir}
      -G ${GENERATOR} -DCMAKE_CXX_COMPILER=${CXX} -DCMAKE_BUILD_TYPE=Release
      -DNTEST_SOURCE=${SOURCE} -DCONSUMER_MODE=${mode}
      -DNTEST_HEADER_ONLY=${header_only})
    # without tests: nothing of ntest built, no target of its tests
    step(${configure} -DCONSUMER_TESTS=OFF)
    step(${CMAKE_COMMAND} --build ${dir})
    file(GLOB_RECURSE built ${dir}/*ntest*.a ${dir}/*ntest*.so
      ${dir}/*ntest*.o)
    if(built)
      list(APPEND failures "${mode} ${form}: built ${built}")
    endif()
    step(${CMAKE_COMMAND} --build ${dir} --target help)
    if(out MATCHES "ntest_(example|self|failing|exceptions|duplicate|main_tests|freestanding|windows|abi)")
      list(APPEND failures "${mode} ${form}: a target of ntest's tests")
    endif()
    # with them: they build and pass, and the install has none of ntest
    step(${configure} -DCONSUMER_TESTS=ON)
    step(${CMAKE_COMMAND} --build ${dir})
    set(consumer_tests ${dir}/consumer_tests)
    if(EXISTS ${dir}/consumer_tests.exe)
      set(consumer_tests ${dir}/consumer_tests.exe)
    endif()
    step(${consumer_tests})
    if(NOT out MATCHES "1 test, 1 passed")
      list(APPEND failures "${mode} ${form}: the tests: ${out}")
    endif()
    step(${consumer_tests} --json)
    if(NOT out MATCHES "\n{\"tests\":1,\"passed\":1,")
      list(APPEND failures "${mode} ${form}: the tests, --json: ${out}")
    endif()
    step(${CMAKE_COMMAND} --install ${dir} --prefix ${dir}/prefix)
    file(GLOB_RECURSE installed RELATIVE ${dir}/prefix ${dir}/prefix/*)
    if(NOT installed MATCHES "^bin/consumer_app(\\.exe)?$")
      list(APPEND failures "${mode} ${form}: installed ${installed}")
    endif()
    message("${mode} ${form}: checked")
  endforeach()
endforeach()
if(failures)
  string(REPLACE ";" "\n  " failures "${failures}")
  message(FATAL_ERROR "consumer.cmake:\n  ${failures}")
endif()
