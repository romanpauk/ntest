# Using ntest

`examples/minimal/test.cpp` is a whole program. A session with the example
and the failing test program:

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

## API

| | |
|---|---|
| `NTEST(NAME) { ... }` | a test; `NAME` any C string, `/` groups by custom |
| `NTEST_F(FIXTURE, NAME) { ... }` | the body a member of a struct derived from `FIXTURE` (default-constructible): its members in scope, a fresh one per run, constructor the set-up, destructor the tear-down |
| `NTEST_T(NAME, T, TYPE...) { ... }` | the body a template over `T`, a test per type named `NAME<TYPE>` (types may hold commas: `Pair<int, long>`) |
| `NTEST_TF(FIXTURE, NAME, T, TYPE...) { ... }` | both: `FIXTURE` a class template, the body a member of a struct derived from `FIXTURE<T>` |
| `NTEST_V(NAME, T, VALUE...) { ... }` | value-parameterized: a test per `VALUE`, named `NAME<VALUE>`; the body is a template with `T` and `V` in scope |
| `NTEST_VF(FIXTURE, NAME, T, VALUE...) { ... }` | a plain `FIXTURE` constructed from each `VALUE`, its members in scope, and `V` in scope |
| `NTEST_CHECK(COND)` | a failure when false; the test goes on |
| `NTEST_CHECK_EQ(A, B)`, `_NE` `_LT` `_LE` `_GT` `_GE` | compared with their operator, each evaluated once; a failure prints both values |
| `NTEST_CHECK_STR_EQ(A, B)`, `_STR_NE` | C strings by content, `nullptr`-safe |
| `NTEST_REQUIRE...` | each of the above, which on failure returns from the function |
| `NTEST_FAIL(TEXT)`, `NTEST_SKIP(WHY)` | fail, or skip, and return |

| `NTEST_CHECK_MSG(COND, VALUE...)`, `NTEST_REQUIRE_MSG(COND, VALUE...)` | as `NTEST_CHECK`/`NTEST_REQUIRE`, with a note of one or more `VALUE`s made only when it fails |
| `NTEST_CHECK_EQ_MSG(A, B, VALUE...)`, `_NE` `_LT` `_LE` `_GT` `_GE` and `NTEST_REQUIRE_*` | compare as `NTEST_CHECK_EQ` etc, with a note of one or more `VALUE`s made only when it fails |
| `NTEST_ERROR(VALUE...)` | a non-fatal failure with a note of one or more `VALUE`s (does not return) |
| `NTEST_FAIL_MSG(VALUE...)` | the same, failing and returning |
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

Checks in a fixture's constructor and destructor count toward the test. If
the constructor fails or skips (`NTEST_FAIL` and `NTEST_SKIP` return from it),
the body does not run; the destructor runs after the body regardless. A typed
fixture's members are in a dependent base:

```cpp
template <class T> struct Store { T value{}; };
NTEST_TF(Store, "store/zero", T, int, double) {
  NTEST_CHECK_EQ(this->value, T{});     // this->value, not value
}
```

Tests run in registration order: as written within a file, and in link order
across files (both GCC and Clang run static constructors in order). Each
macro uses its line number to name its static object, so two tests on the same
line collide. Checks can be called from other threads while a test runs:
counters are atomic, and each failure message (up to 2 KiB) is written in one
write.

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

With CMake 3.16 or later, `ntest_discover_tests` registers one CTest test per
case, running the target with `--run NAME`; the list comes from `--list --json`
after the target links. Include `cmake/ntest.cmake` (or use `find_package(ntest)`,
whose config includes it):

```cmake
include(ntest)                         # or the path to ntest's cmake/ntest.cmake
ntest_discover_tests(tests
  TEST_PREFIX my. TEST_SUFFIX .test    # optional CTest test name decoration
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
  PROPERTIES LABELS unit TIMEOUT 30
  EXTRA_ARGS --quiet                    # passed to discovery and to each run
)
```

The discovered test names default to the ntest names. `TEST_PREFIX` and
`TEST_SUFFIX` decorate the CTest names, `PROPERTIES` sets CTest properties,
`EXTRA_ARGS` passes options to the program, and `DISCOVERY_TIMEOUT` bounds the
listing run (default 5 seconds). Until the target is built, CTest reports
`<target>_NOT_BUILT` and fails.

A selection that matches nothing exits 2, so a renamed group fails its test
rather than passing empty.

## Death tests

On a hosted POSIX system, `<ntest/death.hpp>` adds death checks: the statement
runs in a forked child, its standard error is captured, and the check verifies
how it ended and that the output matches a regular expression (empty matches
anything).

```cpp
#include <ntest/death.hpp>

NTEST("parse/abort") {
  NTEST_EXPECT_DEATH(parse_or_abort(bad_input), "unexpected token");
}
NTEST("exit/status") {
  NTEST_EXPECT_EXIT(exit_with(42), ntest::death::exited(42), "");
}
NTEST("signal") {
  NTEST_EXPECT_EXIT(raise(SIGSEGV), ntest::death::killed(SIGSEGV), "");
}
```

`ntest::death::died()` is the default outcome: a signal or a non-zero exit.
The header is not available on Windows or in a freestanding program.

See [Command line](command-line.md) for selection and exit statuses, and
[Building ntest](building.md) for adding ntest to a project.
