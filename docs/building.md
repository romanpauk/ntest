# Building ntest

ntest provides two CMake targets:

- `ntest::ntest` is the library itself, built in the form selected by the
  options below.
- `ntest::main` is a small library that defines `main`. Link it if your
  test program does not use `NTEST_MAIN()`.

## Adding ntest to a project

Add ntest with `add_subdirectory` or `FetchContent`. Set any options before
adding it:

```cmake
set(NTEST_HEADER_ONLY OFF)   # build ntest as a static library

add_subdirectory(external/ntest)

# Or, instead of add_subdirectory:
include(FetchContent)
FetchContent_Declare(ntest
  GIT_REPOSITORY https://github.com/romanpauk/ntest.git
  GIT_TAG master)
FetchContent_MakeAvailable(ntest)

add_executable(tests tests/parse.cpp tests/ring.cpp)
target_link_libraries(tests PRIVATE ntest::main)   # or ntest::ntest with NTEST_MAIN()
add_test(NAME tests COMMAND tests)
```

When ntest is not the top-level project, it stays out of the way. It
installs nothing, does not build its own tests or examples, and does not
call `enable_testing`, `add_test` or `find_program`. Its libraries are
excluded from `all` and are built only when one of your targets links them.
It does not set variables in your project or change `CMAKE_*` flags. All its
targets start with `ntest_` and all its cache entries with `NTEST_`.

## Installing

When ntest is the top-level project, `cmake --install` installs the headers,
the libraries and a CMake package for the form that was built:

```cmake
find_package(ntest 0.1 REQUIRED)
target_link_libraries(tests PRIVATE ntest::main)
```

The package accepts any version with the same major and minor numbers. It
sets `ntest_FORM` to `header`, `static` or `shared`, and
`ntest_FREESTANDING` to the value of `NTEST_FREESTANDING`. It also provides
[`ntest_discover_tests`](command-line.md#running-from-ctest).

## Options

| Option | Default | Description |
|---|---|---|
| `NTEST_HEADER_ONLY` | `ON` | Use ntest as a header-only library. Set it to `OFF` to build a static or shared library. |
| `BUILD_SHARED_LIBS` | `OFF` | When `NTEST_HEADER_ONLY` is `OFF`, build a shared library instead of a static one. |
| `NTEST_FREESTANDING` | `OFF` | Build ntest without the C library. See [Freestanding](#freestanding). |
| `NTEST_BUILD_TESTS` | `ON` if top-level | Build the example and ntest's own tests. |
| `NTEST_INSTALL` | `ON` if top-level | Generate install rules and the CMake package. |

The options combine into these forms:

| `NTEST_HEADER_ONLY` | `BUILD_SHARED_LIBS` | Hosted | Freestanding |
|---|---|---|---|
| `ON` | any | header-only | header-only |
| `OFF` | `OFF` | `libntest.a` | `libntest.a` |
| `OFF` | `ON` | `libntest.so` | not supported |

A freestanding program cannot link a shared library, so CMake reports an
error for that combination.

## Header-only and compiled forms

The public headers declare the API, and the files
`include/ntest/detail/*_impl.hpp` define it. In the header-only form,
`test.hpp` includes the definitions itself. In the compiled form,
`NTEST_LINKED` is defined and `src/ntest.cpp` compiles the definitions once.
A test file then includes only `test.hpp`, `platform.hpp`, `<stddef.h>` and
`<stdint.h>` (and `<intrin.h>` with MSVC). With GCC on Linux,
`#include <ntest/test.hpp>` preprocesses to fewer than 400 lines.

The shared library is built with `NTEST_SHARED`, which exports the public
symbols. With GCC and Clang it is built with `-fvisibility=hidden`, and it
is linked with `-nostdlib++` where the toolchain supports it, so it does not
depend on the C++ standard library. The `ntest::ntest` target carries the
definitions and flags that a program needs, so you do not have to set them
yourself.

A program must be compiled for the same form as the library it links. All
ntest names live in an inline namespace that encodes the interface version,
whether ntest is header-only or linked, and whether it is hosted or
freestanding. For example, `ntest::Case` is really
`ntest::v1_linked_hosted::Case` in a static or shared build. A program
compiled for a different form fails to link instead of misbehaving at run
time.

## Freestanding

With `NTEST_FREESTANDING`, ntest is compiled with `-ffreestanding`, includes
no C library headers, calls no C library functions, and supports only one
thread. It is available with GCC and Clang, in the header-only and static
forms.

The program must provide `memcpy`, `memmove`, `memset` and `memcmp`, and
startup code that runs static constructors before `main`, because that is
how tests are registered. In a freestanding build, `NTEST_MAIN()` gives
`main` C linkage.

On Linux on x86_64, aarch64 and riscv64, ntest makes the system calls it
needs directly: `write` to standard output and standard error,
`clock_gettime`, and `read` from standard input for `--run-stdin`. No other
support is needed. On other targets, or when `NTEST_NO_SYSCALLS` is
defined, the program must provide an output function and may provide a
clock:

```cpp
extern "C" long ntest_write(const void *data, unsigned long size);  // required
extern "C" uint64_t ntest_now_ns(void);                              // optional
```

If the program defines these functions on Linux, ntest uses them instead of
its own system calls.

Without `ntest_now_ns`, ntest prints no times, and `--shuffle` uses seed 1
unless you give one. Without system calls there is no standard input, so
`--run-stdin` is an error.

The repository has two freestanding test programs.
[tests/freestanding.cpp](../tests/freestanding.cpp) provides the hooks.
[tests/freestanding_linux.cpp](../tests/freestanding_linux.cpp) uses neither
the C library nor the hooks: it defines its own `_start` and is linked with
`-nostdlib -static`. Both include ntest's self-tests from
[tests/self.cpp](../tests/self.cpp).

## Windows

ntest supports GCC and Clang from MinGW-w64, and MSVC for x64. MSVC is
tested in CI with Visual Studio 2022 and 2026 in Release builds. MSVC
supports only hosted builds.

ntest calls the Win32 API directly (`WriteFile`, `QueryPerformanceCounter`
and a TLS slot for `NTEST_INFO`). It declares these functions itself instead
of including `<windows.h>`, and the declarations match the ones in
`<windows.h>`. Your program can include `<windows.h>` before or after
`<ntest/test.hpp>`.

ntest does not need the C++ runtime on Windows either. Its own MinGW test
programs link with `-nostdlib++`, and the cross-compiled programs in the
`windows` test also link with `-static`, so they need no DLLs other than
those that come with Windows. MSVC builds use the default CRT.

[Testing ntest](tests.md) describes the build trees and CI jobs that cover
these configurations.
