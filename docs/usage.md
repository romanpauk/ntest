# Writing tests

[examples/minimal/test.cpp](../examples/minimal/test.cpp) is a complete
program that uses most of what this page describes. For a precise
definition of every macro, see the comment at the top of
[include/ntest/test.hpp](../include/ntest/test.hpp).

## Tests

A test is a block of code registered under a name:

```cpp
#include <ntest/test.hpp>

NTEST("parse/number") {
  NTEST_CHECK_EQ(parse("12"), 12);
}

NTEST_MAIN();
```

The name can be any C string. By convention, `/` separates a group from the
test name, which makes it easy to select a whole group on the
[command line](command-line.md). The body is a `void` function, so `return`
ends the test early.

`NTEST_MAIN()` defines `main`. Instead of using it, you can link the
program against `ntest::main`.

## Checks

`NTEST_CHECK` records a failure and lets the test continue. `NTEST_REQUIRE`
records a failure and returns from the function it is in, so it can only be
used in a function that returns `void`.

```cpp
NTEST("ring/order") {
  Ring<int, 4> r;
  NTEST_REQUIRE(r.push(10));   // no point in going on if this fails
  int value = 0;
  NTEST_CHECK(r.pop(value));
  NTEST_CHECK_EQ(value, 10);
}
```

The comparison checks are `_EQ`, `_NE`, `_LT`, `_LE`, `_GT` and `_GE`. Each
evaluates its operands once and compares them with their own operator, so
your compiler's warnings (such as `-Wsign-compare`) apply as usual. When a
comparison fails, ntest prints both values:

```
tests/failing.cpp:50: error: NTEST_CHECK_EQ(a, b) failed: 1 vs 2 [test fail/eq]
```

`NTEST_CHECK` takes a plain condition and does not decompose it, so
`NTEST_CHECK(a == b)` prints no values. Use `NTEST_CHECK_EQ(a, b)` when you
want to see them.

A string literal compared with `NTEST_CHECK_EQ` is compared as a pointer.
Use `NTEST_CHECK_STR_EQ` and `NTEST_CHECK_STR_NE` to compare C strings by
content. They accept `nullptr`: two null pointers are equal, but `nullptr`
and `""` are not.

If an operand contains a comma outside parentheses, wrap it in parentheses:
`NTEST_CHECK_EQ((f<int, long>()), 1)`.

Checks work anywhere during a test: in the test body, in a fixture, and in
any function they call. They can also be used from other threads while the
test runs. The counters are atomic, and a failure message of up to 2 KiB is
written with a single `write`, so failures from different threads do not
interleave.

## Failure messages and notes

`NTEST_INFO` adds a note that is printed with every failure in the current
thread for as long as the note is in scope:

```cpp
NTEST("fail/info") {
  NTEST_INFO("outer");
  for (int i = 0; i < 4; ++i) {
    NTEST_INFO("i=", i, " half ", i / 2.0);
    NTEST_CHECK_NE(i, 2);
  }
  NTEST_CHECK(false);
}
```

```
tests/failing.cpp:83: error: NTEST_CHECK_NE(i, 2) failed: 2 vs 2 [test fail/info]
tests/failing.cpp:80: note: outer
tests/failing.cpp:82: note: i=2 half 1
tests/failing.cpp:85: error: NTEST_CHECK(false) failed [test fail/info]
tests/failing.cpp:80: note: outer
FAILED fail/info
```

To attach values to a single check, use the `_MSG` variants. The extra
arguments are evaluated only when the check fails, so they cost nothing
when it passes:

```cpp
NTEST_CHECK_MSG(ready(device), "device=", device.id());
NTEST_CHECK_EQ_MSG(read(buffer), 4, "offset=", offset);
```

```
tests/failing.cpp:174: error: NTEST_CHECK_EQ_MSG(1, 2) failed: 1 vs 2 [test fail/message_values]
tests/failing.cpp:174: note: a=3
```

There are `_MSG` variants of `NTEST_CHECK`, `NTEST_REQUIRE` and all the
comparison checks, but not of the string checks.

To fail a test directly:

- `NTEST_FAIL(TEXT)` records a failure with `TEXT` as its message and returns.
- `NTEST_FAIL_MSG(VALUE...)` records a failure with the values as a note and
  returns.
- `NTEST_ERROR(VALUE...)` records a failure with the values as a note and
  continues.

`NTEST_SKIP(WHY)` marks the test as skipped and returns. A test that has
already failed stays failed. The reason is copied, so it can point to a
local buffer.

## Printing values

ntest prints values in failures and notes as follows:

- `bool` as `true` or `false`, and `char` as `'c'`.
- Integers of any width as numbers, including `signed char`,
  `unsigned char`, `wchar_t`, `char16_t` and `char32_t`.
- Enums as their underlying integer.
- `float` as `0.1f` and `double` as `0.1`, using the shortest digits that
  read back as the same value. `long double` is printed as a `double`.
  NaN and infinity print as `nan` and `inf`.
- Pointers in hex, and `nullptr` as `nullptr`.
- C strings in quotes, with special characters escaped.
- Any type with `data()` and `size()` returning `char` data, as a string.
- Anything else as `{?}`.

To print your own type, define `ntest_print` in the type's namespace, where
argument-dependent lookup finds it:

```cpp
namespace geo {
inline void ntest_print(ntest::Out &out, const Point &p) {
  out << "{" << p.x << ", " << p.y << "}";
}
}
```

Inside `ntest_print`, `out << x` prints `x` with the rules above, except that
C strings and characters are written as they are, without quotes. Notes from
`NTEST_INFO` and the `_MSG` macros print strings the same way.

## Fixtures

A fixture is a default-constructible class whose constructor sets up the
test and whose destructor tears it down. `NTEST_F` derives a class from the
fixture and makes the test body a member function of it, so the fixture's
public and protected members are in scope:

```cpp
struct Pool {
  Pool() { open(); }
  ~Pool() { close(); }

protected:
  int size = 4;
};

NTEST_F(Pool, "pool/size") {
  NTEST_CHECK_EQ(size, 4);
}
```

Each run of the test constructs a new fixture on the stack. The destructor
runs after the body returns, including when it returns through
`NTEST_REQUIRE`, `NTEST_FAIL` or `NTEST_SKIP`.

Checks in the constructor and destructor count toward the test. If a check
in the constructor fails, or the constructor calls `NTEST_SKIP`, the body
does not run. The destructor still runs.

The fixture name cannot contain commas. To use an instance of a template
such as `Map<int, long>`, declare an alias for it first.

## Typed tests

`NTEST_T` registers one test per type. The body is a function template, and
the second argument names its type parameter:

```cpp
NTEST_T("vector/empty", T, int, Pair<int, long>) {
  Vector<T> v;
  NTEST_CHECK(v.empty());
}
```

This registers `vector/empty<int>` and `vector/empty<Pair<int, long>>`. Each
test is named after the type as written, with surrounding spaces removed.
Types may contain commas inside `<>`, `()`, `[]` or `{}`.

`NTEST_TF` combines a typed test with a fixture. The fixture must be a class
template with one type parameter. Because `FIXTURE<T>` is a dependent base
class, refer to its members through `this->`:

```cpp
template <class T> struct Store { T value{}; };

NTEST_TF(Store, "store/zero", T, int, double) {
  NTEST_CHECK_EQ(this->value, T{});
}
```

## Value-parameterized tests

`NTEST_V` registers one test per value. The second argument is the type of
the values. In the body, `T` is that type and `V` is the current value:

```cpp
NTEST_V("buffer/capacity", int, 1, 16, 4096) {
  Buffer b(V);
  NTEST_CHECK_EQ(b.capacity(), V);
}
```

This registers `buffer/capacity<1>`, `buffer/capacity<16>` and
`buffer/capacity<4096>`. The value in the name is printed with the rules
from [Printing values](#printing-values), without quotes. For example,
`bool` values give `flag<false>` and `flag<true>`.

The values become template arguments, so they must be constant expressions
of a type that C++17 accepts as a non-type template parameter, such as an
integer, `bool`, `char` or an enum.

`NTEST_VF` adds a fixture that is constructed from the value. Unlike
`NTEST_F`, the fixture is not default-constructed, so it needs a constructor
that accepts `V`:

```cpp
struct Pool {
  explicit Pool(int n) : size(n) {}
  int size;
};

NTEST_VF(Pool, "pool/size", int, 4, 64) {
  NTEST_CHECK_EQ(size, V);
}
```

## Exceptions

ntest itself is built without exceptions, but your tests can use them. If
the file that defines a test is compiled with exceptions enabled, a test
that throws fails with `uncaught exception`, reported at the line of its
`NTEST` macro. These checks are then also available:

```cpp
NTEST_CHECK_THROWS(parse("}"));
NTEST_CHECK_THROWS_AS(parse("}"), ParseError);
NTEST_CHECK_NOTHROW(parse("{}"));
```

Each has an `NTEST_REQUIRE_` form. A failure says `nothing thrown`,
`it threw another type` or `it threw`.

## Death tests

On POSIX systems, `<ntest/death.hpp>` adds checks for code that is expected
to crash or exit. The statement runs in a forked child process, and the
check verifies how the child ended and that its standard error matches a
[regular expression](command-line.md#regular-expressions). An empty pattern
matches any output.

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

`NTEST_EXPECT_DEATH` expects the child to die: to be killed by a signal or
to exit with a non-zero status. This is the same as
`NTEST_EXPECT_EXIT` with `ntest::death::died()`. A failed death check is
recorded like any other failure and the test continues:

```
tests/death_failing.cpp:11: error: death test: child exited with code 0 [test fail/death]
```

The header includes a few POSIX headers (`<unistd.h>`, `<sys/wait.h>` and
others). It is not available on Windows or in freestanding builds, and
including it there is a compile error.

## Test order and threads

Tests run in the order they are registered. Within a file, that is the
order in which they are written. Across files, it is the order in which the
static objects are constructed, which with GCC and Clang is the link order.

Each test macro names its static object after the line it is on, so two
tests on the same line do not compile. Two tests with the same name are
reported as an error when the program runs.

Tests that live in a static library are linked only if something else in
the same object file is referenced. Put tests in the program itself or in
an object library.

## Macro reference

### Tests

| Macro | Description |
|---|---|
| `NTEST(NAME) { ... }` | A test. |
| `NTEST_F(FIXTURE, NAME) { ... }` | A test with a fixture. |
| `NTEST_T(NAME, T, TYPE...) { ... }` | One test per `TYPE`, named `NAME<TYPE>`. `T` names the type in the body. |
| `NTEST_TF(FIXTURE, NAME, T, TYPE...) { ... }` | A typed test with the fixture `FIXTURE<T>`. |
| `NTEST_V(NAME, TYPE, VALUE...) { ... }` | One test per `VALUE`, named `NAME<VALUE>`. The body sees `T` and `V`. |
| `NTEST_VF(FIXTURE, NAME, TYPE, VALUE...) { ... }` | A value-parameterized test with a fixture constructed from `V`. |
| `NTEST_MAIN()` | Defines `main`, which calls `ntest::run(argc, argv)`. |

### Checks

Each `NTEST_CHECK` macro records a failure and continues. Each has an
`NTEST_REQUIRE` form that returns from the function instead. The death
checks have no `REQUIRE` form.

| Macro | Passes when |
|---|---|
| `NTEST_CHECK(COND)` | `COND` is true. |
| `NTEST_CHECK_EQ(A, B)` | `A == B`. Likewise `_NE`, `_LT`, `_LE`, `_GT` and `_GE`. |
| `NTEST_CHECK_STR_EQ(A, B)` | The C strings `A` and `B` are equal. |
| `NTEST_CHECK_STR_NE(A, B)` | The C strings `A` and `B` differ. |
| `NTEST_CHECK_THROWS(EXPR)` | `EXPR` throws. Requires exceptions. |
| `NTEST_CHECK_THROWS_AS(EXPR, TYPE)` | `EXPR` throws a `TYPE`. Requires exceptions. |
| `NTEST_CHECK_NOTHROW(EXPR)` | `EXPR` does not throw. Requires exceptions. |
| `NTEST_EXPECT_DEATH(STATEMENT, PATTERN)` | `STATEMENT` makes the child process die and its standard error matches `PATTERN`. POSIX only. |
| `NTEST_EXPECT_EXIT(STATEMENT, OUTCOME, PATTERN)` | The child process ends as `OUTCOME` says and its standard error matches `PATTERN`. POSIX only. |

### Messages, notes and skipping

| Macro | Description |
|---|---|
| `NTEST_CHECK_MSG(COND, VALUE...)` | Like `NTEST_CHECK`, with a note of the values on failure. |
| `NTEST_CHECK_EQ_MSG(A, B, VALUE...)` | Like `NTEST_CHECK_EQ`, with a note of the values on failure. Likewise `_NE_MSG` to `_GE_MSG`. |
| `NTEST_REQUIRE_MSG`, `NTEST_REQUIRE_EQ_MSG`, ... | The returning forms of the above. |
| `NTEST_ERROR(VALUE...)` | Records a failure with a note of the values and continues. |
| `NTEST_FAIL(TEXT)` | Records a failure with `TEXT` as its message and returns. |
| `NTEST_FAIL_MSG(VALUE...)` | Records a failure with a note of the values and returns. |
| `NTEST_SKIP(WHY)` | Marks the test as skipped, unless it has failed, and returns. |
| `NTEST_INFO(VALUE...)` | Adds a note to this thread's failures while in scope. |

### Functions

| Function | Description |
|---|---|
| `int ntest::run(int argc, char **argv)` | Runs the tests selected by the command line and returns the exit status. |
| `const char *ntest::regex_error(const char *pattern, size_t *at = nullptr)` | Returns `nullptr` if ntest accepts the pattern, or else the reason, and stores its offset in `*at`. |
| `int ntest::regex_search(const char *pattern, const char *text)` | Returns 1 if the pattern matches somewhere in `text`, 0 if not, and -1 if the pattern is invalid or the search exceeds its limits. |

## Not supported

ntest has no sections, mocks or expression decomposition, and no setup or
teardown for a whole suite. See [Running tests](command-line.md#limits) for
what the runner does not support.
