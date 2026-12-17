# Building ntest

ntest builds one library target, `ntest::ntest`, in the form selected by
three CMake options, and `ntest::main`, a library that provides `main` for a
test program without `NTEST_MAIN()`.

## CMake options

- `NTEST_HEADER_ONLY` (`ON`): header-only; `OFF`, a library, static, or
  shared as `BUILD_SHARED_LIBS` says.
- `BUILD_SHARED_LIBS` (CMake's own, `OFF`): the library shared.
- `NTEST_FREESTANDING` (`OFF`): without the C library (below).
- `NTEST_BUILD_TESTS`, `NTEST_INSTALL`: ntest's own tests, and its install
  rules; `ON` only where ntest is the top-level project.

| `NTEST_HEADER_ONLY` | `BUILD_SHARED_LIBS` | hosted | `NTEST_FREESTANDING` |
|---|---|---|---|
| `ON` | any | header-only | header-only, freestanding |
| `OFF` | `OFF` | `libntest.a` | `libntest.a`, freestanding |
| `OFF` | `ON` | `libntest.so` | refused: a freestanding program links no shared library |

## add_subdirectory and FetchContent

A project sets the options before it adds ntest, by `add_subdirectory` or by
`FetchContent`:

```cmake
set(NTEST_HEADER_ONLY OFF)           # a library: static, here
add_subdirectory(external/ntest)     # or:

include(FetchContent)
FetchContent_Declare(ntest
  GIT_REPOSITORY https://github.com/<owner>/ntest.git GIT_TAG <tag>)
FetchContent_MakeAvailable(ntest)

add_executable(tests tests/parse.cpp tests/ring.cpp)
target_link_libraries(tests PRIVATE ntest::main)   # or ntest::ntest and NTEST_MAIN()
add_test(NAME tests COMMAND tests)
```

When used this way, ntest acts only as the project's test library: it
installs nothing (`NTEST_INSTALL` is `OFF`), skips its own tests and examples
(`NTEST_BUILD_TESTS` is `OFF`; it then calls no `enable_testing`, `add_test` or
`find_program`), and builds its libraries as `EXCLUDE_FROM_ALL`, only when a
target links them. It sets no variables of the parent project and no `CMAKE_*`
flags; its targets use `ntest_*` names and its cache entries use `NTEST_*`.
The `consumer` test checks this for both `add_subdirectory` and `FetchContent`,
in header-only and static builds.

## Install

`cmake --install` installs a CMake package for the same build form
(`ntest_FORM` is `header`, `static` or `shared`, plus `ntest_FREESTANDING`)
and a matching minor version:

```cmake
find_package(ntest 0.1 REQUIRED)
target_link_libraries(tests PRIVATE ntest::main)
```

## Header-only and linked

The public headers declare the API; `include/ntest/detail/*_impl.hpp` defines
it. In header-only mode, `test.hpp` includes the implementation itself. With
`NTEST_LINKED`, `src/ntest.cpp` compiles it once (`NTEST_SHARED` also exports
symbols for a shared build, which links without the C++ library and builds
with `-fvisibility=hidden`). `ntest::ntest` carries the definitions and flags a
consumer needs. A program must be compiled for the same form as the library it
links: ntest names live in an inline namespace that encodes the version, linked
or header-only, and freestanding or hosted status
(`ntest::v1_linked_hosted::Case`, aliased as `ntest::Case`), so mismatched
builds fail to link. In a linked build, `#include <ntest/test.hpp>` preprocesses
to about 330 lines. All internal includes use paths under `include/`, such as
`<ntest/detail/test_impl.hpp>`.

## Freestanding

`NTEST_FREESTANDING` (compiled with `-ffreestanding`) includes no C library
headers, calls no C library functions, and supports one thread. The program
must provide `memcpy`, `memmove`, `memset` and `memcmp`, plus startup code that
runs static constructors (which register the tests) before `main`; `NTEST_MAIN`
gives `main` C linkage. On Linux x86_64, aarch64 and riscv64, ntest makes its
system calls directly (`write` on descriptors 1 and 2, `clock_gettime`, and
`read` on descriptor 0 only for `--run-stdin`) and needs no hooks. Elsewhere,
or with `NTEST_NO_SYSCALLS`, the program provides

```cpp
extern "C" long ntest_write(const void *data, unsigned long size);  // required
extern "C" uint64_t ntest_now_ns(void);                              // optional: times
```

These hooks also take precedence over the Linux system calls when defined.
Without a clock, ntest prints no times and `--shuffle` uses seed 1 unless one
is given. Without system calls, there is no standard input and `--run-stdin`
is an error. `tests/freestanding.cpp` provides the hooks;
`tests/freestanding_linux.cpp` uses neither the C library nor hooks, defines
`_start`, and links with `-nostdlib -static`. Both link `tests/self.cpp`.

## Windows

ntest supports MinGW-w64 GCC and Clang, and hosted MSVC on x64 (tested in CI
with Visual Studio 2022 and 2026, Release builds). It uses Win32 directly
(`WriteFile`, `QueryPerformanceCounter`, and a TLS slot for `NTEST_INFO`) and
declares what it needs without including `<windows.h>`, so a program may
include `<windows.h>` before or after `<ntest/test.hpp>`. MinGW builds link
with `-nostdlib++ -static`: no C++ library or runtime DLL is needed beside the
program. MSVC uses its default CRT. MSVC is hosted only;
`NTEST_FREESTANDING` is GCC/Clang on Linux.

See [Testing ntest](tests.md) for the build trees, CI, and the Windows and
freestanding tests.
