cmake_minimum_required(VERSION 3.16)

# What programs and libraries of ntest leave undefined (a ctest test, by
# cmake -P): no allocation, no exception machinery, no RTTI, no C++ library
# out of line; a shared library needs no C++ library; a freestanding
# program on Linux, linked without the C library, nothing but the hooks it
# may leave out (weak).
#
#   cmake -DNM=nm -DOBJDUMP=objdump -P symbols.cmake [FREESTANDING] FILE...
set(banned
  "^(operator new|operator delete)"
  "^(malloc|calloc|realloc|free|aligned_alloc|posix_memalign|strdup)(@|$)"
  "^__cxa_(throw|allocate_exception|begin_catch|end_catch|rethrow)"
  "^(__gxx_personality|_Unwind_Resume)"
  "^std::"
  "^(typeinfo for|typeinfo name for|__dynamic_cast)")
set(freestanding OFF)
set(failures)
# the arguments after the script's name
set(i 0)
while(i LESS CMAKE_ARGC AND NOT "${CMAKE_ARGV${i}}" STREQUAL "-P")
  math(EXPR i "${i} + 1")
endwhile()
math(EXPR i "${i} + 2")
while(i LESS CMAKE_ARGC)
  set(file "${CMAKE_ARGV${i}}")
  math(EXPR i "${i} + 1")
  if(file STREQUAL "FREESTANDING")
    set(freestanding ON)
    continue()
  endif()
  set(dynamic)
  if(file MATCHES "\\.so")
    set(dynamic -D)
  endif()
  execute_process(COMMAND ${NM} ${dynamic} -C --undefined-only ${file}
    OUTPUT_VARIABLE out RESULT_VARIABLE status)
  if(NOT status EQUAL 0)
    list(APPEND failures "${NM} ${file}: ${status}")
  endif()
  string(REPLACE "\n" ";" lines "${out}")
  foreach(line IN LISTS lines)
    string(STRIP "${line}" line)
    if(line STREQUAL "" OR line MATCHES ":$")
      continue()
    endif()
    if(freestanding)
      if(NOT line MATCHES "^w ntest_(write|now_ns)$")
        list(APPEND failures "${file}: undefined: ${line}")
      endif()
      continue()
    endif()
    string(REGEX REPLACE "^[A-Za-z] +" "" symbol "${line}")
    string(REGEX REPLACE "^__imp_" "" symbol "${symbol}")
    foreach(re IN LISTS banned)
      if(symbol MATCHES "${re}")
        list(APPEND failures "${file}: undefined: ${symbol}")
      endif()
    endforeach()
  endforeach()
  if(dynamic)
    execute_process(COMMAND ${OBJDUMP} -p ${file} OUTPUT_VARIABLE out)
    if(out MATCHES "NEEDED +lib(stdc\\+\\+|c\\+\\+)")
      list(APPEND failures "${file} needs the C++ library")
    endif()
  endif()
  message("${file}: checked")
endwhile()
if(failures)
  string(REPLACE ";" "\n  " failures "${failures}")
  message(FATAL_ERROR "symbols.cmake:\n  ${failures}")
endif()
