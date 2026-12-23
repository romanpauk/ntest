# Testing ntest

Configure and build a tree with CMake, then run the tests with CTest:

```sh
cmake -S . -B build/header -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/header
ctest --test-dir build/header
```

A build tree tests only the form selected by its options. To test another
form, configure a separate tree, for example with `-DNTEST_HEADER_ONLY=OFF`
or `-DNTEST_FREESTANDING=ON`.

## Continuous integration

The CI workflow is defined in
[.github/workflows/ci.yml](../.github/workflows/ci.yml). It builds and
tests Release trees in the following configurations:

- Ubuntu 26.04 on x86_64 and arm64, with GCC 14 and 15 and Clang 20 and 22,
  in five forms: header-only, static, shared, freestanding, and freestanding
  static.
- Windows with MinGW-w64 GCC and Clang: header-only, static and shared.
- Windows with MSVC from Visual Studio 2022 and 2026, x64: header-only,
  static and shared.
- Ubuntu with a MinGW-w64 cross-compiler, which runs only the `windows`
  test described below.

With GCC and Clang, the test programs are compiled with
`-fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic -Wconversion -Wshadow
-Werror` and linked with `-nostdlib++`. A successful link shows that ntest
requires no symbols from the C++ standard library. The `exceptions` program
is the exception: it is compiled with exceptions enabled and linked with the
C++ runtime. With MSVC, the test programs are compiled with
`/EHs-c- /GR- /W4 /WX`.

## The tests

### Self-tests and the example

`self` runs [tests/self.cpp](../tests/self.cpp), which contains ntest's
self-tests: the regular expression engine, the formatting of each kind of
value, registration order, fixtures, typed and value-parameterized tests,
and checks executed concurrently from several threads. `valued_list`
verifies the names generated for value-parameterized tests.

`example` runs the example program. `main` runs a program that obtains
`main` from `ntest::main`.

`symbols` lists the undefined symbols of the example and of the library
with `nm`. It fails if either references allocation functions, the
exception-handling runtime, RTTI or any symbol of the C++ standard library,
or if a shared ntest library depends on the C++ standard library. It is not
registered with MSVC.

### Expected failures

[tests/failing.cpp](../tests/failing.cpp) contains tests that deliberately
fail, skip or pass. Each `failing_*` test runs it with specific arguments
and verifies its output and exit status with
[tests/expect.cmake](../tests/expect.cmake). Together they cover:

- the failure line of every check and every kind of value;
- the return executed by `NTEST_REQUIRE`, notes, and the `_MSG`,
  `NTEST_ERROR` and `NTEST_FAIL_MSG` macros;
- skipping, including a skip after a failure and a reason stored in a
  temporary buffer;
- fixture set-up and tear-down, and set-up that fails or skips;
- the names of typed tests and their selection;
- selection with regular expressions, `--exclude`, `--run` and
  `--run-stdin`, including names with commas, `\r\n` line endings, empty
  lines, unknown names and empty input;
- usage errors: an empty selection, an invalid regular expression, an
  unknown option, and missing or invalid option values;
- `--list`, `--repeat`, `--shuffle` with a fixed seed, `--fail-fast`,
  `--quiet`, `--verbose`, `--help` and `--`;
- concurrent failures from four threads, verifying that no line is split
  (not on Windows);
- `--json`: test locations from `--list`, every kind of object in order,
  escaping of names, texts and notes, repetitions, the seed, and
  `--fail-fast`.

`duplicate` verifies that two tests with the same name are rejected with
exit status 2. `exceptions` builds a program with exceptions enabled and
verifies the exception checks and the reporting of tests that throw.

### Death tests

On POSIX systems, `death` runs the death checks in
[tests/death.cpp](../tests/death.cpp), `failing_death` verifies that a
death check fails when the child process exits with status 0, and
`failing_death_output` that the failure message of a child with a long
standard error is cut to the size of its buffer.

### CTest discovery

The build applies `ntest_discover_tests` to the program built from
[tests/discover.cpp](../tests/discover.cpp), which registers its three
tests with CTest under the label `discover`. `discover_selftest` verifies
that exactly these three tests are registered and runs them through CTest.

### Library forms and use from other projects

`abi_tag` is registered in trees that build a static or shared library. It
verifies that a program compiled for a different form fails to link with
an undefined symbol in that form's inline namespace.

`consumer` is registered in the header-only tree. It uses
[tests/consumer.cmake](../tests/consumer.cmake) to build a minimal project
that adds ntest with `add_subdirectory` and with `FetchContent`, in both
the header-only and the static form. It verifies that ntest installs
nothing, defines no targets for its own tests, and builds only the targets
that the project links.

### Freestanding

Freestanding trees build the program that defines the hooks, together with
the tests from `tests/self.cpp`. `freestanding` and `freestanding_fails`
verify a passing and a failing run.

On Linux on x86_64 and aarch64, the trees also build the program that uses
neither the C library nor the hooks. Its `freestanding_linux_*` tests
verify passing and failing runs, usage errors, `--list` and `--json`.
`freestanding_json` and `freestanding_linux_json` verify `--json` together
with `--run-stdin`, which reads standard input through ntest's own `read`
system call. `freestanding_linux_symbols` verifies that the program has no
undefined symbols other than the weak references to the optional hooks.

### Windows

If `x86_64-w64-mingw32-g++`, `nm` and `objdump` from MinGW-w64 are found,
hosted GCC and Clang trees also cross-compile the example and the
self-tests for Windows into `build/<tree>/windows/`. They also compile
[tests/windows.cpp](../tests/windows.cpp) with `<windows.h>` included both
before and after ntest, to verify that ntest's Win32 declarations are
compatible with it.

The `windows` test checks the symbols of these programs and verifies that
they import only DLLs that ship with Windows. If the host can execute
Windows programs, through WSL interoperability or Wine, the test also runs
them, including the self-tests with `--json --run-stdin`. Otherwise, the
test exits with status 77, which CTest reports as skipped.

MSVC trees compile `tests/windows.cpp` with `<windows.h>` included before
and after ntest as part of the build.
