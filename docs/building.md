# Building ntest

ntest provides two CMake targets:

- `ntest::ntest` is the library in the form selected by the options below.
  It carries the compile definitions and options that a program compiled
  against it requires.
- `ntest::main` is a static library that defines `main` with
  `NTEST_MAIN()`. Link it if the test program does not use `NTEST_MAIN()`.

## Adding ntest to a project

Add ntest with `add_subdirectory` or `FetchContent`. Set the options before
adding ntest:

```cmake
set(NTEST_HEADER_ONLY OFF)   # static library

add_subdirectory(external/ntest)

# Alternatively, with FetchContent:
include(FetchContent)
FetchContent_Declare(ntest
  GIT_REPOSITORY https://github.com/romanpauk/ntest.git
  GIT_TAG master)
FetchContent_MakeAvailable(ntest)

add_executable(tests tests/parse.cpp tests/ring.cpp)
target_link_libraries(tests PRIVATE ntest::main)   # or ntest::ntest with NTEST_MAIN()
add_test(NAME tests COMMAND tests)
```

When ntest is not the top-level project, `NTEST_BUILD_TESTS` and
`NTEST_INSTALL` default to `OFF`. ntest then installs nothing, builds
neither its tests nor its example, and does not call `enable_testing`,
`add_test` or `find_program`. Its libraries are declared with
`EXCLUDE_FROM_ALL`, so they are built only when a target of the including
project links them. ntest sets no variables in the including project's
scope and does not modify `CMAKE_*` flags. The names of all its non-alias
targets begin with `ntest_`, and the names of all its cache variables with
`NTEST_`.

## Installing

When `NTEST_INSTALL` is `ON`, as it is by default for a top-level build,
`cmake --install` installs the headers, the libraries and a package
configuration file for the form that was built:

```cmake
find_package(ntest 0.1 REQUIRED)
target_link_libraries(tests PRIVATE ntest::main)
```

The package version file uses `SameMinorVersion` compatibility: a requested
version is compatible if its major and minor numbers match. The package
provides the imported targets `ntest::ntest` and `ntest::main`. It sets
`ntest_FORM` to `header`, `static` or `shared`, and `ntest_FREESTANDING` to
the value of `NTEST_FREESTANDING`. It also defines
[`ntest_discover_tests`](command-line.md#running-from-ctest).

## Options

| Option | Default | Description |
|---|---|---|
| `NTEST_HEADER_ONLY` | `ON` | Use ntest as a header-only library. `OFF` builds a static or shared library. |
| `BUILD_SHARED_LIBS` | `OFF` | With `NTEST_HEADER_ONLY` set to `OFF`, build a shared library instead of a static one. |
| `NTEST_FREESTANDING` | `OFF` | Build ntest without the C library. See [Freestanding](#freestanding). |
| `NTEST_BUILD_TESTS` | `ON` if top-level | Build the example and ntest's own tests. |
| `NTEST_INSTALL` | `ON` if top-level | Generate install rules and the package configuration file. |

The options select one of the following forms:

| `NTEST_HEADER_ONLY` | `BUILD_SHARED_LIBS` | Hosted | Freestanding |
|---|---|---|---|
| `ON` | any | header-only | header-only |
| `OFF` | `OFF` | `libntest.a` | `libntest.a` |
| `OFF` | `ON` | `libntest.so` | not supported |

A freestanding program cannot link a shared library, so configuring that
combination is a fatal CMake error.

## Header-only and compiled forms

The public headers declare the API, and the headers
`include/ntest/detail/*_impl.hpp` define it. In the header-only form,
`test.hpp` includes the definitions, which are `inline`. In the compiled
form, `NTEST_LINKED` is defined, and `src/ntest.cpp` compiles the
definitions in a single translation unit. A translation unit that includes
`<ntest/test.hpp>` then includes only `test.hpp`, `platform.hpp`,
`<stddef.h>` and `<stdint.h>` (and `<intrin.h>` with MSVC). With GCC on
Linux, `#include <ntest/test.hpp>` preprocesses to fewer than 400 lines.

The shared library is compiled with `NTEST_SHARED`, which marks the public
API for export. With GCC and Clang, it is compiled with hidden symbol
visibility by default, so that only the API is exported. It is linked with
`-nostdlib++` where the toolchain supports that option, so it has no
dependency on the C++ standard library. The `ntest::ntest` target
propagates `NTEST_LINKED`, `NTEST_SHARED`, `NTEST_FREESTANDING` and
`-ffreestanding` as required, so a program does not set them itself.

A program must be compiled for the same form as the library it links. All
ntest names are declared in an inline namespace whose name encodes the
interface version, whether ntest is header-only or linked, and whether it is
hosted, freestanding, or freestanding with its own Linux system calls. For
example, in a hosted static or shared build, `ntest::Case` denotes
`ntest::v1_linked_hosted::Case`. Because the inline namespace is part of
every mangled name, a program compiled for a different form fails to link
with undefined symbols rather than failing at run time.

## Freestanding

With `NTEST_FREESTANDING`, ntest and the programs that link `ntest::ntest`
are compiled with `-ffreestanding`. ntest then includes no C library
headers, calls no C library functions, and supports a single thread only.
The option is available with GCC and Clang, in the header-only and static
forms.

The program must define `memcpy`, `memmove`, `memset` and `memcmp`, which
GCC and Clang may call even in freestanding code. Its startup code must
perform the dynamic initialization of objects with static storage duration
before calling `main`, because tests register themselves during that
initialization. In a freestanding build, `NTEST_MAIN()` declares `main`
with C linkage, because the compiler may otherwise give it a mangled C++
name.

When the compiler targets Linux on x86_64, aarch64 or riscv64, ntest issues
the system calls it needs directly: `write` to standard output and standard
error, `clock_gettime`, and `read` from standard input for `--run-stdin`.
No other support from the program is required. On other targets, or when
`NTEST_NO_SYSCALLS` is defined, the program must define an output function
and may define a clock:

```cpp
extern "C" long ntest_write(const void *data, unsigned long size);  // required
extern "C" uint64_t ntest_now_ns(void);                              // optional
```

`ntest_write` receives both standard output and standard error and returns
the number of bytes written. ntest calls it again for the remaining bytes
and stops at a return value of 0 or less. `ntest_now_ns` returns the time
of a monotonic clock in nanoseconds. On the Linux targets above, both
functions are declared as weak symbols. If the program defines them, ntest
calls them instead of issuing its own system calls.

Without `ntest_now_ns` and without system calls, ntest prints no times, and
`--shuffle` without a seed uses seed 1. Without system calls, standard input
is unavailable, so `--run-stdin` is a usage error.

The repository contains two freestanding test programs.
[tests/freestanding.cpp](../tests/freestanding.cpp) defines the hooks.
[tests/freestanding_linux.cpp](../tests/freestanding_linux.cpp) uses
neither the C library nor the hooks. It defines its own `_start` and is
linked with `-nostdlib -static`. Both are built together with ntest's
self-tests from [tests/self.cpp](../tests/self.cpp).

## Windows

On Windows, ntest supports GCC and Clang from MinGW-w64, and MSVC targeting
x64. CI tests MSVC from Visual Studio 2022 and 2026 in Release builds. With
MSVC, only hosted builds are supported.

ntest calls the Win32 API directly: `WriteFile`, `QueryPerformanceCounter`,
and a TLS slot for the `NTEST_INFO` notes. It declares these functions
itself instead of including `<windows.h>`, and the declarations match those
in `<windows.h>`. A translation unit may therefore include `<windows.h>`
before or after `<ntest/test.hpp>`.

ntest does not require the C++ runtime library on Windows either. Its own
MinGW test programs are linked with `-nostdlib++`, and the cross-compiled
programs of the `windows` test are also linked with `-static`, so they
import no DLLs other than those that ship with Windows. MSVC builds use the
default CRT.

[Testing ntest](tests.md) describes the build trees and CI jobs that cover
these configurations.
