# ntest

A small C++17 test library: tests registered in static storage, selected by
regular expression or by name, run by one call. No heap, exceptions, RTTI or C++
library; GCC and Clang (and MinGW-w64 for Windows); hosted, or freestanding
down to bare metal. Header-only, or a static or shared library, in which
case a test's unit includes one small header and `<stddef.h>` and
`<stdint.h>`, and compiles about as fast as a unit without it. The sibling of
[nbench](https://github.com/romanpauk/nbench), and built the same way.

```cpp
#include <ntest/test.hpp>

NTEST("ring/order") {
  Ring<int, 4> r;
  for (int i = 1; i <= 3; ++i) NTEST_REQUIRE(r.push(i * 10));
  for (int i = 1; i <= 3; ++i) {
    NTEST_INFO("i=", i);
    int value = 0;
    NTEST_REQUIRE(r.pop(value));
    NTEST_CHECK_EQ(value, i * 10);
  }
}

struct Two {                       // a fixture: set-up and tear-down
  Ring<Point, 8> points;
  Two() { points.push({1, 2}); points.push({3, 4}); }
};
NTEST_F(Two, "ring/points") {
  Point p{0, 0};
  NTEST_REQUIRE(points.pop(p));
  NTEST_CHECK_EQ(p, (Point{1, 2}));
}

NTEST_T("ring/wrap", T, int, uint8_t, double) {   // ring/wrap<int> ...
  Ring<T, 3> r;
  NTEST_CHECK(r.push(T{}));
}

NTEST_MAIN();
```

```
$ ./ntest_example
8 tests, 8 passed, 0 failed, 0 skipped, 114 checks, 0.001 ms
$ ./ntest_example --list ring/wrap
ring/wrap<int>
ring/wrap<uint8_t>
ring/wrap<double>
$ ./ntest_example 'ring/wrap<int>' -v
RUN ring/wrap<int>
PASSED ring/wrap<int> (0.000 ms)
1 test, 1 passed, 0 failed, 0 skipped, 31 checks, 0.004 ms
$ ./ntest_failing fail/eq fail/info skip/plain     # FILE as __FILE__ has it
tests/failing.cpp:50: error: NTEST_CHECK_EQ(a, b) failed: 1 vs 2 [test fail/eq]
FAILED fail/eq
tests/failing.cpp:83: error: NTEST_CHECK_NE(i, 2) failed: 2 vs 2 [test fail/info]
tests/failing.cpp:80: note: outer
tests/failing.cpp:82: note: i=2 half 1
tests/failing.cpp:85: error: NTEST_CHECK(false) failed [test fail/info]
tests/failing.cpp:80: note: outer
FAILED fail/info
SKIPPED skip/plain: not here
3 tests, 0 passed, 2 failed, 1 skipped, 6 checks, 0.012 ms
```

`examples/minimal/test.cpp` is a whole program. The comment at the top of
`include/ntest/test.hpp` specifies the API, the output and the command line.

## API

| | |
|---|---|
| `NTEST(NAME) { ... }` | a test; `NAME` any C string, `/` groups by custom |
| `NTEST_F(FIXTURE, NAME) { ... }` | the body a member of a struct derived from `FIXTURE` (default-constructible): its members in scope, a fresh one per run, constructor the set-up, destructor the tear-down |
| `NTEST_T(NAME, T, TYPE...) { ... }` | the body a template over `T`, a test per type named `NAME<TYPE>` (types may hold commas: `Pair<int, long>`) |
| `NTEST_TF(FIXTURE, NAME, T, TYPE...) { ... }` | both: `FIXTURE` a class template, the body a member of a struct derived from `FIXTURE<T>` |
| `NTEST_CHECK(COND)` | a failure when false; the test goes on |
| `NTEST_CHECK_EQ(A, B)`, `_NE` `_LT` `_LE` `_GT` `_GE` | compared with their operator, each evaluated once; a failure prints both values |
| `NTEST_CHECK_STR_EQ(A, B)`, `_STR_NE` | C strings by content, `nullptr`-safe |
| `NTEST_REQUIRE...` | each of the above, which on failure returns from the function |
| `NTEST_FAIL(TEXT)`, `NTEST_SKIP(WHY)` | fail, or skip, and return |
| `NTEST_INFO(VALUE...)` | a note of the values, printed with this thread's failures while in scope |
| `NTEST_CHECK_THROWS(EXPR)`, `_THROWS_AS(EXPR, TYPE)`, `_NOTHROW(EXPR)` | with exceptions only (and their `NTEST_REQUIRE_` forms); a test that throws then fails with "uncaught exception" |
| `NTEST_MAIN()` | `main`, which calls `ntest::run(argc, argv)`; or link `ntest::main` |
| `ntest::regex_error(p)`, `ntest::regex_search(p, text)` | the regex engine |

Values print as their kind: `bool`, `'c'`, integers of every width, enums by
their underlying integer, `0.1f` and `0.1` (the shortest digits that read
back as the same value; `nan`, `inf`), pointers in hex, `nullptr`, C strings
quoted and escaped, a type with `data()` and `size()` of `char` as a string,
others as `{?}`; a type of yours by an `ntest_print` in its namespace:

```cpp
namespace geo {
inline void ntest_print(ntest::Out &out, const Point &p) {
  out << "{" << p.x << ", " << p.y << "}";   // C strings and chars as they are
}
}
```

A fixture's checks, in its constructor and destructor too, count for the
test; when the constructor fails or skips (`NTEST_FAIL` and `NTEST_SKIP`
return from it) the body does not run, and the destructor runs after the
body however it returns. A typed fixture's members are of a dependent base:

```cpp
template <class T> struct Store { T value{}; };
NTEST_TF(Store, "store/zero", T, int, double) {
  NTEST_CHECK_EQ(this->value, T{});     // this->value, not value
}
```

Tests run in the order registered: within a file as written, across files
in link order (GCC and Clang construct static objects so). A macro names
its static object by the line, so two tests on one line clash. Checks may be
made from threads of the running test: the counts are atomic, and a failure
(up to 2 KiB) is one write.

## Command line

```
program [options] [REGEX...]
  REGEX               the tests whose name it matches, anywhere; of several, any; none: all
  -x, --exclude REGEX not the tests it matches; repeatable
  --run NAME          the test of exactly NAME (NAME<TYPE> of a typed one); repeatable
  --run-stdin         as --run, of each line of standard input
  --list              the names selected, one per line, nothing else; exit 0
  --json              JSON lines on stdout in place of the text, of --list and of a run
  --repeat N          the selection N times
  --shuffle[=SEED]    in an order of SEED (default from the clock); printed first and in the summary
  --fail-fast         stop after the first test that fails
  -q, --quiet         failures and the summary only
  -v, --verbose       a line as each test starts and ends, with its time
  -h, --help
  --                  REGEXes follow, even ones starting with -
```

Exit 0 when every test selected passed (or skipped), 1 when one failed, and 2
on a usage error: an unknown option or one without its value, a regex ntest
does not take (it says where and why), a `--run` name no test has, two tests
of one name, or a selection of no test, `--list` too, so that a misspelled
regex or name never passes. `--run` and REGEX select together (the tests
either selects), `--exclude` takes from both, and the tests run in their
order. `--run-stdin` reads to the end of input, a name a line (a `\r` before
the `\n` dropped, empty lines skipped): hosted, and freestanding on Linux;
elsewhere an error. Output is on stdout, compiler-style so editors jump to
the line:

```
tests/parse.cpp:42: error: NTEST_CHECK_EQ(a, b) failed: 1 vs 2 [test parse/number]
tests/parse.cpp:40: note: i=3
FAILED parse/number
SKIPPED net/socket: no network
12 tests, 10 passed, 1 failed, 1 skipped, 340 checks, 3.214 ms
```

### JSON lines

For a tool: `--json` puts JSON lines on stdout in place of all the text, one
object a line, each written by one write as it happens, so that a test that
crashes leaves a `start` and no `end`, and one that did not run no `start`.
Strings are escaped (`"` `\` and control characters), FILE and LINE are
`__FILE__` and `__LINE__` of the test's macro (of a typed one, every type's):

```
$ ./ntest_failing --list --json 'typed/size<(int|long)>'
{"ntest":1}
{"test":"typed/size<int>","file":"tests/failing.cpp","line":115}
{"test":"typed/size<long>","file":"tests/failing.cpp","line":115}
$ printf 'pass/one\nfail/eq\nskip/plain\n' | ./ntest_failing --json --run-stdin
{"ntest":1}
{"start":"pass/one","file":"tests/failing.cpp","line":40}
{"end":"pass/one","outcome":"passed","checks":1,"ns":120}
{"start":"fail/eq","file":"tests/failing.cpp","line":48}
{"failure":"fail/eq","file":"tests/failing.cpp","line":50,"text":"NTEST_CHECK_EQ(a, b) failed: 1 vs 2","notes":[]}
{"end":"fail/eq","outcome":"failed","checks":1,"ns":1950}
{"start":"skip/plain","file":"tests/failing.cpp","line":88}
{"end":"skip/plain","outcome":"skipped","why":"not here","checks":0,"ns":190}
{"tests":3,"passed":1,"failed":1,"skipped":1,"checks":2,"ns":7860}
```

A failure's `notes` are its `NTEST_INFO`s, outermost first, each
`{"file":…,"line":…,"text":…}`; `--shuffle` adds `{"seed":N}` before the
tests and `"seed"` to the summary, `--fail-fast` `"stopped":true` when it
stopped, `--repeat` over 1 `"repetition":K` to `start`, `failure` and `end`.
Exit statuses and usage errors (text, on stderr) are as without `--json`.
The comment at the top of `include/ntest/test.hpp` is the specification.

### Regular expressions

The regex engine is ntest's own: it interprets the pattern in place by
backtracking, without allocation. It takes characters, `.`, `[...]` and
`[^...]` with ranges, `*` `+` `?` (greedy), `^` `$`, `|`, groups, `\` before
punctuation, and `\d \w \s \D \W \S`; it refuses with an error, rather than
match otherwise, `{n,m}`, lazy quantifiers, `(?...)`, back references and
other letter escapes. A search runs at most 100000 steps and 256 nested
calls, groups nest 16 deep: a pattern that backtracks past those (`(a*)*b`)
is an error, never a silent match or miss. With `argc` 0 or `argv` `nullptr`
(bare metal) every test runs.

## Forms and CMake

One target, `ntest::ntest`, ntest of the form three options choose, and
`ntest::main`, a library that gives a program without `NTEST_MAIN()` its
`main`.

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

A project sets them before it adds ntest, by `add_subdirectory` or by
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

Either way ntest is then the project's test library only: it installs
nothing (`NTEST_INSTALL` is `OFF`), builds none of its own tests or examples
(`NTEST_BUILD_TESTS` is `OFF`, and then it calls no `enable_testing`,
`add_test` or `find_program`), and its libraries are `EXCLUDE_FROM_ALL`,
built only when a target links them. It sets no variable of the project's
nor any `CMAKE_*` flag; its targets are `ntest_*`, its cache entries
`NTEST_*`. The `consumer` test checks all of this, by both ways, header-only
and static.

Installed (`cmake --install` of ntest's own tree), the package is the form
it was built (`ntest_FORM`: `header`, `static` or `shared`;
`ntest_FREESTANDING`), of the same minor version:

```cmake
find_package(ntest 0.1 REQUIRED)
target_link_libraries(tests PRIVATE ntest::main)
```

One implementation: the headers declare what `include/ntest/detail/*_impl.hpp`
defines, which `test.hpp` includes itself, or, with `NTEST_LINKED`,
`src/ntest.cpp` compiles once (`NTEST_SHARED` too for a shared one, built
`-fvisibility=hidden`, linked without the C++ library). `ntest::ntest`
carries the definitions and flags a program compiled for it needs, and a
program compiled for one ntest does not link with a library built for
another: ntest's names are in an inline namespace of its version, the form
and freestanding or not (`ntest::v1_linked_hosted::Case`, which
`ntest::Case` names). Linked, `#include <ntest/test.hpp>` preprocesses to
some 330 lines. Every include of ntest's is rooted at `include/`
(`<ntest/detail/test_impl.hpp>`).

### Freestanding

`NTEST_FREESTANDING` (with `-ffreestanding`): no C library header and
nothing of it called; one thread. The program supplies `memcpy`, `memmove`,
`memset` and `memcmp`, as any freestanding program of GCC or Clang does, and
its start, which constructs the static objects (the tests) before `main`
(`NTEST_MAIN` gives `main` C linkage then). On Linux (x86_64, aarch64,
riscv64) ntest makes its system calls itself (`write` to 1 and 2,
`clock_gettime`, and `read` of 0 for `--run-stdin`) and needs no hook; elsewhere (or with `NTEST_NO_SYSCALLS`)
the program supplies

```cpp
extern "C" long ntest_write(const void *data, unsigned long size);  // required
extern "C" uint64_t ntest_now_ns(void);                              // optional: times
```

which on Linux serve in place of the system calls where the program has
them. Without a clock no time is printed and `--shuffle`'s seed is 1 unless
given; without the system calls there is no standard input, and
`--run-stdin` is an error. `tests/freestanding.cpp` is a program with the hooks;
`tests/freestanding_linux.cpp` one with neither the C library nor hooks, its
own `_start`, linked `-nostdlib -static`; both run ntest's tests of itself.

### Windows

With MinGW-w64's GCC or Clang (not MSVC): Win32 alone (`WriteFile`,
`QueryPerformanceCounter`, a TLS slot for `NTEST_INFO`), declared by ntest
without `<windows.h>`, which a program may include before or after. Link
with `-nostdlib++ -static`: no C++ library, no runtime DLL beside the
program.

## CTest

A program of tests is one test:

```cmake
add_test(NAME tests COMMAND tests)
```

or a test per group, by regex, each failing on its own:

```cmake
foreach(group parse ring text)
  add_test(NAME ${group} COMMAND tests "^${group}/")
endforeach()
```

A selection that matches nothing exits 2, so a renamed group fails its test
rather than passing empty.

## Limits

- A name (`NAME<TYPE>` whole) is matched, compared and printed by its first
  255 bytes; 32 REGEX and 32 `--exclude`, any number of `--run`. With
  `--json`, a failure's text and each note's are cut at 1 KiB.
- Regex: 100000 steps and 256 nested calls per search, 16 nested groups.
- Two tests on one line clash (`NTEST` names its object by the line);
  fixtures named with commas need an alias.
- Tests in a static library are linked only if something else of their unit
  is: put them in the program or an object library.
- Freestanding: one thread. Windows: `NTEST_INFO` by a TLS slot.

Deliberately not here: sections, mocks, expression decomposition
(`NTEST_CHECK(a == b)` prints no values: `NTEST_CHECK_EQ` does), death
tests, parameterized tests by value (a loop with `NTEST_INFO` is one),
test-suite set-up, reporters other than the text and JSON lines above
(JUnit XML, TAP),
timeouts, and parallel runs.

## Tests

```sh
cmake -S . -B build/header -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/header && ctest --test-dir build/header
```

A build tree's tests check the form its options choose, and no other; CI
(`.github/workflows/ci.yml`) builds a tree of each (header-only, static,
shared, freestanding, freestanding static), by GCC and by Clang on Linux
x86_64 and arm64, and by MinGW-w64's GCC and Clang on Windows.
Every program is compiled `-fno-exceptions -fno-rtti -Wall -Wextra
-Wpedantic -Wconversion -Wshadow -Werror` and linked `-nostdlib++`.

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
