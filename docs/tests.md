# Testing ntest

```sh
cmake -S . -B build/header -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/header && ctest --test-dir build/header
```

Each build tree tests only the form selected by its options. CI
(`.github/workflows/ci.yml`) builds one tree per form (header-only, static,
shared, freestanding, freestanding static) with GCC 14/15 and Clang 20/22 on
Ubuntu 26.04 x86_64 and arm64, with MinGW-w64 GCC and Clang on Windows, and
with MSVC
(Visual Studio 2022 and 2026, x64; hosted header-only, static and shared). GCC
and Clang programs are compiled with `-fno-exceptions -fno-rtti -Wall -Wextra
-Wpedantic -Wconversion -Wshadow -Werror` and linked with `-nostdlib++`. MSVC
programs use `/EHs-c- /GR- /W4 /WX`; the `symbols` test runs only with
GCC/Clang.

- `self`: ntest tested with ntest: the regex engine, how every kind of value
  prints, registration order, fixtures and typed tests, checks from threads.
- `example`, `main` (`ntest::main`'s), `symbols` (no allocation, exception,
  RTTI or C++ library symbol in the example or library; a shared library
  needs no C++ library).
- `failing_*`: `tests/failing.cpp` fails, skips and passes on purpose; each
  test runs it with arguments and checks its output and exit status
  (`tests/expect.cmake`): every failure line, `NTEST_REQUIRE` returning,
  notes, skips, fixtures' set-up and tear-down, typed instances, `--list`,
  selection and `--exclude`, an empty selection, a bad regex, an unknown
  option, `--repeat`, `--shuffle` reproducible by its seed, `--fail-fast`,
  failures from four threads at once, each line whole; `--run` of exact
  names (typed, with commas) and an unknown one, `--run-stdin` of a file
  (`\r\n`, an empty line, an unknown name, none), and `--json`: `--list`'s
  places, every kind of line whole and in order, escaping of names, texts and
  notes, repetitions, the seed and `--fail-fast`. `duplicate`: two
  tests of one name. `exceptions`: a program with exceptions, its throwing
  tests and `_THROWS` checks.
- `abi_tag` (a library): a program compiled for another form does not link.
- `consumer` (header-only tree): a project using ntest by `add_subdirectory`
  and by `FetchContent`, header-only and static (`tests/consumer.cmake`).
- `freestanding*` (freestanding trees): the two freestanding programs, their
  failures, `--json` and `--run-stdin` by ntest's own `read`, and that the one
  without the C library leaves nothing undefined but the hooks.
- `windows`, where `x86_64-w64-mingw32-g++` is found: the example and ntest's
  tests built for Windows (`build/*/windows/*.exe`, and `tests/windows.cpp`
  compiled before and after `<windows.h>`), their symbols and DLLs checked,
  and run where the host runs Windows programs (WSL, Wine), else skipped;
  the tests' program also with `--json --run-stdin`.
