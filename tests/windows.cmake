# The Windows build (MinGW-w64), a ctest test by cmake -P: its objects'
# undefined symbols as symbols.cmake checks them, the DLLs its programs
# import (Windows' own only: no C++ library, no winpthreads, no libgcc DLL),
# and, where this host runs Windows programs (WSL's interop, Wine by
# binfmt), the programs, which pass; where it cannot, exit 77: skipped.
#
#   cmake -DNM=... -DOBJDUMP=... -P windows.cmake PROGRAM.exe... OBJECT...
set(programs)
set(objects)
# the arguments after the script's name
set(i 0)
while(i LESS CMAKE_ARGC AND NOT "${CMAKE_ARGV${i}}" STREQUAL "-P")
  math(EXPR i "${i} + 1")
endwhile()
math(EXPR i "${i} + 2")
while(i LESS CMAKE_ARGC)
  set(file "${CMAKE_ARGV${i}}")
  if(file MATCHES "\\.exe$")
    list(APPEND programs "${file}")
  else()
    list(APPEND objects "${file}")
  endif()
  math(EXPR i "${i} + 1")
endwhile()
execute_process(COMMAND ${CMAKE_COMMAND} -DNM=${NM} -DOBJDUMP=${OBJDUMP}
  -P ${CMAKE_CURRENT_LIST_DIR}/symbols.cmake ${objects}
  RESULT_VARIABLE status)
set(failures)
if(NOT status EQUAL 0)
  list(APPEND failures "undefined symbols")
endif()
foreach(program IN LISTS programs)
  execute_process(COMMAND ${OBJDUMP} -p ${program} OUTPUT_VARIABLE out)
  string(REGEX MATCHALL "DLL Name: [^\n]+" dlls "${out}")
  foreach(dll IN LISTS dlls)
    string(REPLACE "DLL Name: " "" dll "${dll}")
    string(TOLOWER "${dll}" dll)
    if(NOT dll MATCHES "^(kernel32|msvcrt|ucrtbase|api-ms-win-.*)\\.dll$")
      list(APPEND failures "${program} imports ${dll}: not Windows' own")
    endif()
  endforeach()
endforeach()
set(ran OFF)
foreach(program IN LISTS programs)
  execute_process(COMMAND ${program} RESULT_VARIABLE status
    OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 60)
  if(NOT status MATCHES "^[0-9]+$")
    message("${program}: this host cannot run it (${status})")
    continue()
  endif()
  set(ran ON)
  message("${program}: exit ${status}\n${out}${err}")
  if(NOT status EQUAL 0 OR NOT out MATCHES " passed, 0 failed")
    list(APPEND failures "${program} failed")
  endif()
  # names on standard input (ReadFile), \r\n ended; JSON lines
  if(program MATCHES "ntest_self\\.exe$")
    get_filename_component(dir ${program} DIRECTORY)
    file(WRITE ${dir}/names.txt "regex/search\r\nprint/float\r\n")
    execute_process(COMMAND ${program} --json --run-stdin
      INPUT_FILE ${dir}/names.txt RESULT_VARIABLE status
      OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 60)
    message("${program} --json --run-stdin: exit ${status}\n${out}${err}")
    if(NOT status EQUAL 0 OR
        NOT out MATCHES "\n{\"tests\":2,\"passed\":2,\"failed\":0,")
      list(APPEND failures "${program} --json --run-stdin failed")
    endif()
  endif()
endforeach()
if(failures)
  string(REPLACE ";" "\n  " failures "${failures}")
  message(FATAL_ERROR "windows.cmake:\n  ${failures}")
endif()
if(NOT ran)
  message("no Windows program ran here: skipped")
  cmake_language(EXIT 77)
endif()
