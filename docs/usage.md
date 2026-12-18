# Writing tests

[examples/minimal/test.cpp](../examples/minimal/test.cpp) is a complete
test program that exercises most of the features described on this page.
The comment at the top of [include/ntest/test.hpp](../include/ntest/test.hpp)
defines every macro precisely.

## Tests

`NTEST(NAME)` defines a test: a function body registered under `NAME`.

```cpp
#include <ntest/test.hpp>

NTEST("parse/number") {
  NTEST_CHECK_EQ(parse("12"), 12);
}

NTEST_MAIN();
```

`NAME` is a C string (`const char *`). By convention, `/` separates a group
prefix from the test name, so that a regular expression such as `^parse/`
selects the whole group on the [command line](command-line.md). The body is
the body of a `static void` function, and a `return` statement ends the
test.

A test program defines `main` with `NTEST_MAIN()` or links `ntest::main`.

## Checks

`NTEST_CHECK(COND)` evaluates `COND` once. If it converts to `false`, the
check records a failure and execution continues. `NTEST_REQUIRE(COND)`
records the failure and then executes `return;`, so it is valid only in a
function whose return type is `void`.

```cpp
NTEST("ring/order") {
  Ring<int, 4> r;
  NTEST_REQUIRE(r.push(10));   // returns from the body on failure
  int value = 0;
  NTEST_CHECK(r.pop(value));
  NTEST_CHECK_EQ(value, 10);
}
```

The comparison checks are `_EQ`, `_NE`, `_LT`, `_LE`, `_GT` and `_GE`. Each
evaluates its operands exactly once, binds them to `const auto &`, and
compares them with the operand types' own operator. Compiler diagnostics
for the comparison, such as `-Wsign-compare`, are therefore issued as for a
direct comparison. When a comparison fails, both values are printed:

```
tests/failing.cpp:50: error: NTEST_CHECK_EQ(a, b) failed: 1 vs 2 [test fail/eq]
```

`NTEST_CHECK` does not decompose its condition, so `NTEST_CHECK(a == b)`
prints the expression but not the values of `a` and `b`.
`NTEST_CHECK_EQ(a, b)` prints both values.

`NTEST_CHECK_EQ` compares string literals and `const char *` operands as
pointers. `NTEST_CHECK_STR_EQ` and `NTEST_CHECK_STR_NE` compare C strings
by content. Either operand may be null: two null pointers compare equal,
and a null pointer compares unequal to `""`.

An operand that contains a comma outside parentheses must be enclosed in
parentheses, because the preprocessor otherwise splits it into two macro
arguments: `NTEST_CHECK_EQ((f<int, long>()), 1)`.

A check may appear in the test body, in a fixture's constructor or
destructor, and in any function called from them. It may also execute on
another thread while the test runs. The check and failure counters are
updated atomically, and a failure message of up to 2 KiB is written with a
single `write` call (`WriteFile` on Windows), so failure messages from
concurrent threads do not interleave.

## Failure messages and notes

`NTEST_INFO(VALUE...)` declares a local object that holds a note. While the
object is in scope, the note is printed after every failure that the same
thread reports. Notes are printed outermost first:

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

The `_MSG` variants attach a note to a single check. They take at least one
additional argument. The additional arguments are evaluated only if the
check fails:

```cpp
NTEST_CHECK_MSG(ready(device), "device=", device.id());
NTEST_CHECK_EQ_MSG(read(buffer), 4, "offset=", offset);
```

```
tests/failing.cpp:174: error: NTEST_CHECK_EQ_MSG(1, 2) failed: 1 vs 2 [test fail/message_values]
tests/failing.cpp:174: note: a=3
```

`_MSG` variants exist for `NTEST_CHECK`, `NTEST_REQUIRE` and the comparison
checks, but not for the string checks.

The following macros record a failure unconditionally:

- `NTEST_FAIL(TEXT)` records a failure with the message `TEXT` and returns.
- `NTEST_FAIL_MSG(VALUE...)` records a failure, prints the values as a
  note, and returns.
- `NTEST_ERROR(VALUE...)` records a failure, prints the values as a note,
  and continues.

`NTEST_SKIP(WHY)` marks the test as skipped and returns. A test that has
already recorded a failure remains failed. The reason is copied, so `WHY`
may point to a buffer with automatic storage duration.

## Printing values

Values in failure messages and notes are formatted as follows:

- `bool` as `true` or `false`, and `char` as a quoted character, `'c'`.
- Integer types of any width as decimal numbers, including `signed char`,
  `unsigned char`, `wchar_t`, `char16_t` and `char32_t`.
- Enumeration types as their underlying integer value.
- `float` as `0.1f` and `double` as `0.1`, with the shortest decimal
  representation that converts back to the same value. `long double` is
  converted to `double`. NaN and infinity are printed as `nan` and `inf`.
- Pointers in hexadecimal, and `nullptr` as `nullptr`.
- C strings in double quotes, with `"`, `\` and control characters written
  as C escape sequences.
- A type with `data()` and `size()` members that yield `char` data, as a
  string.
- Any other type as `{?}`.

A user-defined type `T` is printed by a function
`void ntest_print(ntest::Out &, const T &)` declared in the namespace of
`T`, where argument-dependent lookup finds it. This function takes
precedence over the `data()` and `size()` rule:

```cpp
namespace geo {
inline void ntest_print(ntest::Out &out, const Point &p) {
  out << "{" << p.x << ", " << p.y << "}";
}
}
```

Inside `ntest_print`, `out << x` formats `x` by the rules above, except
that C strings and characters are written unquoted and unescaped. Notes from
`NTEST_INFO` and the `_MSG` macros format strings the same way.

## Fixtures

A fixture is a default-constructible class whose constructor performs the
set-up and whose destructor performs the tear-down. `NTEST_F` defines a
class derived from the fixture and makes the test body a member function of
that class, so the fixture's public and protected members are accessible
in the body without qualification:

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

Each execution of the test constructs a new fixture object with automatic
storage duration. Its destructor runs after the body returns, including a
return executed by `NTEST_REQUIRE`, `NTEST_FAIL` or `NTEST_SKIP`.

Checks in the constructor and destructor are attributed to the test. If the
constructor records a failure or calls `NTEST_SKIP`, the body is not
executed. The destructor still runs.

The fixture argument must not contain a comma, because the preprocessor
would split it into two macro arguments. To use a template specialization
such as `Map<int, long>`, declare an alias for it and pass the alias.

## Typed tests

`NTEST_T` registers one test per type. The body is a function template, and
the second argument names its type template parameter:

```cpp
NTEST_T("vector/empty", T, int, Pair<int, long>) {
  Vector<T> v;
  NTEST_CHECK(v.empty());
}
```

This registers `vector/empty<int>` and `vector/empty<Pair<int, long>>`.
Each test name contains the type as spelled in the macro invocation, with
leading and trailing spaces removed. A type may contain commas inside `<>`,
`()`, `[]` or `{}`.

`NTEST_TF` combines a typed test with a fixture. The fixture must be a class
template with a single type template parameter, and the test class derives
from `FIXTURE<T>`. Because `FIXTURE<T>` is a dependent base class,
unqualified name lookup does not find its members. Refer to them as
`this->member` or `FIXTURE<T>::member`:

```cpp
template <class T> struct Store { T value{}; };

NTEST_TF(Store, "store/zero", T, int, double) {
  NTEST_CHECK_EQ(this->value, T{});
}
```

## Value-parameterized tests

`NTEST_V` registers one test per value. The second argument is the type of
the values. The body is a function template with the template parameters
`class T` and `T V`, where `T` is that type and `V` is the current value:

```cpp
NTEST_V("buffer/capacity", int, 1, 16, 4096) {
  Buffer b(V);
  NTEST_CHECK_EQ(b.capacity(), V);
}
```

This registers `buffer/capacity<1>`, `buffer/capacity<16>` and
`buffer/capacity<4096>`. The value in the name is formatted by the rules in
[Printing values](#printing-values), without quotes. For example, `bool`
values yield `flag<false>` and `flag<true>`.

Each value is a template argument for a non-type template parameter.
It must therefore be a constant expression, and its type must be valid for
a non-type template parameter in C++17, such as an integer type, `bool`,
`char` or an enumeration type. Floating-point and class types are not
permitted.

`NTEST_VF` adds a fixture that is constructed from the value. Unlike with
`NTEST_F`, the fixture is not default-constructed. The test class
initializes it with `FIXTURE(V)`, so the fixture requires a constructor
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

ntest itself is compiled without exception support, but test code may use
exceptions. If the translation unit that defines a test is compiled with
exceptions enabled, the test is called inside a `try` block in that
translation unit. An exception that propagates out of the body or the
fixture is reported as the failure `uncaught exception` at the line of the
test macro. The following checks are then also defined:

```cpp
NTEST_CHECK_THROWS(parse("}"));
NTEST_CHECK_THROWS_AS(parse("}"), ParseError);
NTEST_CHECK_NOTHROW(parse("{}"));
```

`NTEST_CHECK_THROWS_AS` passes if the exception is caught by a handler for
`const TYPE &`, which includes exceptions of classes publicly derived from
`TYPE`. Each check has an `NTEST_REQUIRE_` form. The failure reason is
`nothing thrown`, `it threw another type` or `it threw`.

## Death tests

On hosted POSIX systems, `<ntest/death.hpp>` provides checks for statements
that are expected to terminate the process. The check creates a child
process with `fork` and executes the statement in the child, with standard
error redirected to a pipe. If the statement completes, the child
terminates with `_exit(0)`. The parent waits for the child, then verifies
its termination status and that its standard error matches a
[regular expression](command-line.md#regular-expressions). The first 2047
bytes of standard error are matched. An empty pattern matches any output.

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

`NTEST_EXPECT_DEATH` passes if the child is terminated by a signal or exits
with a non-zero status. It is equivalent to `NTEST_EXPECT_EXIT` with
`ntest::death::died()`. `ntest::death::exited(CODE)` requires an exit with
status `CODE`, and `ntest::death::killed(SIGNAL)` requires termination by
the signal `SIGNAL`. A failed death check is recorded as an ordinary
failure, and the test continues:

```
tests/death_failing.cpp:11: error: death test: child exited with code 0 [test fail/death]
```

The header includes POSIX system headers (`<unistd.h>`, `<sys/wait.h>` and
others). On Windows and in freestanding builds, it is not available, and
including it triggers an `#error` directive.

## Test order and threads

Tests run in registration order. Within a translation unit, that is the
order of definition. Across translation units, it is the order of dynamic
initialization of the registration objects, which the C++ standard leaves
unspecified. With GCC and Clang, it is the link order.

Each test macro declares an object with static storage duration whose name
is derived from `__LINE__` and `__COUNTER__`, so tests on the same line, of one
file or of two headers included into one unit, compile. `ntest::run` reports
two registered tests with the same name as an error.

A linker extracts an object file from a static library only to resolve an
undefined symbol, and the registration objects alone do not cause
extraction. Tests in a static library are therefore linked only if the
program references another symbol of the same object file. Define tests in
the executable's sources or in an object library.

## Macro reference

### Tests

| Macro | Description |
|---|---|
| `NTEST(NAME) { ... }` | Defines a test. |
| `NTEST_F(FIXTURE, NAME) { ... }` | Defines a test with a fixture. |
| `NTEST_T(NAME, T, TYPE...) { ... }` | Defines one test per `TYPE`, named `NAME<TYPE>`. `T` names the type in the body. |
| `NTEST_TF(FIXTURE, NAME, T, TYPE...) { ... }` | Defines a typed test with the fixture `FIXTURE<T>`. |
| `NTEST_V(NAME, TYPE, VALUE...) { ... }` | Defines one test per `VALUE`, named `NAME<VALUE>`. The body has the template parameters `T` and `V`. |
| `NTEST_VF(FIXTURE, NAME, TYPE, VALUE...) { ... }` | Defines a value-parameterized test with a fixture constructed from `V`. |
| `NTEST_MAIN()` | Defines `main`, which returns `ntest::run(argc, argv)`. |

### Checks

On failure, each `NTEST_CHECK` macro records a failure and execution
continues. Each has an `NTEST_REQUIRE` form that returns from the enclosing
function instead. The death checks have no `REQUIRE` form.

| Macro | Passes if |
|---|---|
| `NTEST_CHECK(COND)` | `COND` is true. |
| `NTEST_CHECK_EQ(A, B)` | `A == B`. Likewise `_NE`, `_LT`, `_LE`, `_GT` and `_GE`. |
| `NTEST_CHECK_STR_EQ(A, B)` | The C strings `A` and `B` are equal. |
| `NTEST_CHECK_STR_NE(A, B)` | The C strings `A` and `B` differ. |
| `NTEST_CHECK_THROWS(EXPR)` | `EXPR` throws an exception. Requires exceptions. |
| `NTEST_CHECK_THROWS_AS(EXPR, TYPE)` | `EXPR` throws an exception that a handler for `const TYPE &` catches. Requires exceptions. |
| `NTEST_CHECK_NOTHROW(EXPR)` | `EXPR` does not throw. Requires exceptions. |
| `NTEST_EXPECT_DEATH(STATEMENT, PATTERN)` | `STATEMENT` terminates the child process by a signal or a non-zero exit status, and its standard error matches `PATTERN`. POSIX only. |
| `NTEST_EXPECT_EXIT(STATEMENT, OUTCOME, PATTERN)` | The child process terminates as `OUTCOME` specifies, and its standard error matches `PATTERN`. POSIX only. |

### Messages, notes and skipping

| Macro | Description |
|---|---|
| `NTEST_CHECK_MSG(COND, VALUE...)` | As `NTEST_CHECK`, and prints the values as a note on failure. |
| `NTEST_CHECK_EQ_MSG(A, B, VALUE...)` | As `NTEST_CHECK_EQ`, and prints the values as a note on failure. Likewise `_NE_MSG` to `_GE_MSG`. |
| `NTEST_REQUIRE_MSG`, `NTEST_REQUIRE_EQ_MSG`, ... | The returning forms of the above. |
| `NTEST_ERROR(VALUE...)` | Records a failure with the values as a note and continues. |
| `NTEST_FAIL(TEXT)` | Records a failure with the message `TEXT` and returns. |
| `NTEST_FAIL_MSG(VALUE...)` | Records a failure with the values as a note and returns. |
| `NTEST_SKIP(WHY)` | Marks the test as skipped, unless it has failed, and returns. |
| `NTEST_INFO(VALUE...)` | Attaches a note to the calling thread's failures while in scope. |

### Functions

| Function | Description |
|---|---|
| `int ntest::run(int argc, char **argv)` | Runs the tests that the command line selects and returns the exit status. |
| `const char *ntest::regex_error(const char *pattern, size_t *at = nullptr)` | Returns `nullptr` if ntest accepts the pattern. Otherwise, returns a description of the error and, if `at` is not null, stores its offset in `*at`. |
| `int ntest::regex_search(const char *pattern, const char *text)` | Returns 1 if the pattern matches a substring of `text`, 0 if it does not, and -1 if the pattern is invalid or the search exceeds its limits. |

## Not supported

ntest provides no sections, mocking, expression decomposition, or
suite-level set-up and tear-down. [Running tests](command-line.md#limits)
lists the limitations of the runner.
