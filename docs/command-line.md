# Running tests

A test program accepts options and regular expressions:

```
program [options] [REGEX...]
```

Without arguments, it runs every registered test and prints the failures
and a summary:

```
tests/parse.cpp:42: error: NTEST_CHECK_EQ(a, b) failed: 1 vs 2 [test parse/number]
tests/parse.cpp:40: note: i=3
FAILED parse/number
SKIPPED net/socket: no network
12 tests, 10 passed, 1 failed, 1 skipped, 340 checks, 3.214 ms
```

## Options

| Option | Description |
|---|---|
| `REGEX` | Selects the tests whose names match `REGEX`. |
| `-x`, `--exclude REGEX` | Removes the tests whose names match `REGEX` from the selection. Repeatable. |
| `--run NAME` | Selects the test whose name is exactly `NAME`. Repeatable. |
| `--run-stdin` | Selects the tests named on standard input, one name per line. |
| `--list` | Prints the names of the selected tests instead of running them. |
| `--json` | Writes [JSON lines](#json-lines) instead of text. |
| `--repeat N` | Runs the selection `N` times. `N` must be at least 1. |
| `--shuffle[=SEED]` | Runs the selection in a pseudo-random order. `SEED` is a decimal number. |
| `--fail-fast` | Stops after the first failed test. |
| `-q`, `--quiet` | Prints only failures and the summary. |
| `-v`, `--verbose` | Also prints a line when each test starts and ends. |
| `-h`, `--help` | Prints the usage to standard output and exits with status 0. |
| `--` | Treats the remaining arguments as regular expressions, including those that begin with `-`. |

`--exclude`, `--run` and `--repeat` take their value either as the next
argument or after `=`, as in `--repeat=3`. `--shuffle` accepts a seed only
in the form `--shuffle=SEED`, and a following argument is a `REGEX`.

## Selecting tests

A regular expression selects every test whose name contains a match. The
search is unanchored, and `^` and `$` anchor it to the start and end of the
name. With several expressions, a test is selected if any of them matches.
`--exclude` removes the tests that it matches from the selection.

```
$ ./tests '^parse/' '^ring/' -x slow
```

`--run` selects a test by exact string comparison, so characters such as
`<`, `(` and `.` are not interpreted. A typed or value-parameterized test is
named by the full name that `--list` prints. In the following example, the
same name is passed as a `REGEX`, which it also matches literally:

```
$ ./ntest_example 'ring/wrap<int>' -v
RUN ring/wrap<int>
PASSED ring/wrap<int> (0.000 ms)
1 test, 1 passed, 0 failed, 0 skipped, 31 checks, 0.005 ms
```

`--run-stdin` reads standard input until end-of-file and treats each line
as the argument of a `--run` option. A `\r` immediately before the newline
is discarded, and empty lines are ignored. The option is supported in hosted
builds and in freestanding builds that make ntest's own Linux system calls.
In other builds, it is a usage error.

Regular expressions, `--run` and `--run-stdin` can be combined. The
selection is then the union of the tests that each of them selects, minus
the excluded tests. The selected tests run in registration order,
regardless of the order in which they were named.

`--list` writes the names of the selected tests in the same order, one per
line, with no other output:

```
$ ./ntest_example --list ring/wrap
ring/wrap<int>
ring/wrap<uint8_t>
ring/wrap<double>
```

An empty selection is a usage error, with or without `--list`. A misspelled
name or pattern therefore results in exit status 2 rather than a passing
run of zero tests.

## Repeating and shuffling

`--repeat N` runs the selection `N` times. The summary counts each
execution of each test.

`--shuffle` runs the selection in an order derived from a seed and computes
a new order for each repetition. Without `=SEED`, the seed is derived from
the clock, or is 1 if no clock is available. The seed is printed before the
first test and in the summary, and `--shuffle=SEED` reproduces the order.
`--shuffle` has no effect on `--list`.

## Output

All output is written to standard output, except usage errors, which are
written to standard error. Each failure is printed in the `FILE:LINE:`
format of compiler diagnostics, which editors and IDEs recognize:

```
$ ./ntest_failing fail/eq fail/info skip/plain
tests/failing.cpp:50: error: NTEST_CHECK_EQ(a, b) failed: 1 vs 2 [test fail/eq]
FAILED fail/eq
tests/failing.cpp:83: error: NTEST_CHECK_NE(i, 2) failed: 2 vs 2 [test fail/info]
tests/failing.cpp:80: note: outer
tests/failing.cpp:82: note: i=2 half 1
tests/failing.cpp:85: error: NTEST_CHECK(false) failed [test fail/info]
tests/failing.cpp:80: note: outer
FAILED fail/info
SKIPPED skip/plain: not here
3 tests, 0 passed, 2 failed, 1 skipped, 6 checks, 0.014 ms
```

The paths in these examples are shortened. ntest prints the expansion of
`__FILE__`, which in a CMake build is usually an absolute path.

An error line contains the macro and its arguments as written in the
source, followed by the reason: the two values for a comparison, or a
description such as `nothing thrown`. Each `NTEST_INFO` note in scope
follows on a separate line. A failed test is followed by a `FAILED` line,
and a skipped test prints a `SKIPPED` line with the reason. `--quiet`
suppresses the `SKIPPED` lines.

The last line is the summary. The elapsed time is printed only if a clock
is available. With `--verbose`, ntest also prints `RUN NAME` when a test
starts, and `PASSED`, `FAILED` or `SKIPPED` with the test's elapsed time
when it ends.

## Exit status

| Status | Meaning |
|---|---|
| 0 | Every selected test passed or was skipped. |
| 1 | At least one test failed. |
| 2 | Usage error. |

The following conditions are usage errors:

- an unknown option, or an option without its value;
- more than 32 regular expressions or more than 32 `--exclude` options;
- a regular expression that ntest rejects, or one whose search exceeds the
  limits on some test name;
- a `--run` or `--run-stdin` name that matches no registered test;
- standard input that `--run-stdin` cannot read;
- two registered tests with the same name;
- an empty selection.

ntest writes a diagnostic to standard error. For errors in the options, it
also prints the usage. For an invalid regular expression, the diagnostic
marks the offending character:

```
$ ./ntest_failing 'pass{2}'
ntest: bad regex: pass{2}
                      ^ {n,m} is not taken (\{ is the character)
```

If `argc` is 0 or `argv` is null, as can be the case on bare-metal targets,
every test runs.

## JSON lines

`--json` replaces the text output of both `--list` and a test run with JSON
lines. Each line is one JSON object, written when the corresponding event
occurs. A line of up to 2 KiB is written with a single `write` call. If the
process terminates during a test, the output contains a `start` object for
that test but no `end` object. A test that did not run has neither.

```
$ ./ntest_failing --list --json 'typed/size<(int|long)>'
{"ntest":1}
{"test":"typed/size<int>","file":"tests/failing.cpp","line":115}
{"test":"typed/size<long>","file":"tests/failing.cpp","line":115}
$ printf 'pass/one\nfail/eq\nskip/plain\n' | ./ntest_failing --json --run-stdin
{"ntest":1}
{"start":"pass/one","file":"tests/failing.cpp","line":40}
{"end":"pass/one","outcome":"passed","checks":1,"ns":40}
{"start":"fail/eq","file":"tests/failing.cpp","line":48}
{"failure":"fail/eq","file":"tests/failing.cpp","line":50,"text":"NTEST_CHECK_EQ(a, b) failed: 1 vs 2","notes":[]}
{"end":"fail/eq","outcome":"failed","checks":1,"ns":1510}
{"start":"skip/plain","file":"tests/failing.cpp","line":88}
{"end":"skip/plain","outcome":"skipped","why":"not here","checks":0,"ns":210}
{"tests":3,"passed":1,"failed":1,"skipped":1,"checks":2,"ns":7090}
```

| Object | Written |
|---|---|
| `{"ntest":1}` | First. The number is the format version. |
| `{"test":NAME,"file":FILE,"line":LINE}` | With `--list`, once per selected test. |
| `{"seed":N}` | With `--shuffle`, before the first test. |
| `{"start":NAME,"file":FILE,"line":LINE}` | When a test starts. |
| `{"failure":NAME,"file":FILE,"line":LINE,"text":TEXT,"notes":[...]}` | For each failure. |
| `{"end":NAME,"outcome":OUTCOME,"checks":N,"ns":N}` | When a test ends. |
| `{"tests":N,"passed":N,"failed":N,"skipped":N,"checks":N,"ns":N}` | Last, as the summary. |

The fields have the following meaning:

- `file` and `line` in `test` and `start` objects give the location of the
  test macro. All tests generated by one typed or value-parameterized macro
  share that location.
- `text` is the part of the failure line that follows `error: `. `notes`
  lists the notes in scope, outermost first, each as
  `{"file":FILE,"line":LINE,"text":TEXT}`.
- A failure reported outside any test has `null` as its name.
- `outcome` is `passed`, `failed` or `skipped`. A skipped test also has
  `"why"` with the reason.
- `ns` is present only if a clock is available.
- With `--shuffle`, the summary also contains `"seed"`. If `--fail-fast`
  stopped the run, it contains `"stopped":true`.
- With `--repeat` greater than 1, `start`, `failure` and `end` objects
  contain `"repetition":K`, counting from 0.

In strings, `"` and `\` are escaped with a backslash, and control
characters as `\u00XX`. Other bytes are written unchanged. `--quiet` and
`--verbose` have no effect with `--json`. Usage errors are written as text
to standard error, as without `--json`, and the exit statuses are the same.

Output that the test code writes to standard output is interleaved with the
JSON lines. A line that is not a JSON object was not written by ntest.

## Regular expressions

ntest implements its own regular expression engine, a backtracking matcher
that interprets the pattern directly and performs no dynamic allocation.
The supported syntax is:

- literal characters and `.`;
- bracket expressions `[...]` and `[^...]` with ranges and `\d`, `\w`, `\s`;
- the greedy quantifiers `*`, `+` and `?`;
- the anchors `^` and `$`;
- alternation with `|` and grouping with `( )`;
- `\d`, `\w`, `\s`, `\D`, `\W` and `\S`, which match ASCII characters only;
- `\` followed by any character other than a letter or digit, which matches
  that character.

Any other construct is rejected with an error rather than interpreted with
different semantics. This includes `{n,m}`, lazy and possessive quantifiers,
`(?...)`, back references and other escapes of letters or digits.

A search is limited to 100000 steps and a recursion depth of 256, and groups
can be nested at most 16 levels deep. A pattern that exceeds these limits,
such as `(a*)*b` against a long run of `a` characters, is reported as an
error, and the program exits with status 2. Exceeding a limit is never
reported as a match or a non-match.

`ntest::regex_error` and `ntest::regex_search` expose the same engine to
test programs. See the [macro reference](usage.md#functions).

## Running from CTest

A single `add_test` call registers the whole program as one CTest test:

```cmake
add_test(NAME tests COMMAND tests)
```

To report each group as a separate CTest result, register one CTest test
per group:

```cmake
foreach(group parse ring text)
  add_test(NAME ${group} COMMAND tests "^${group}/")
endforeach()
```

Because an empty selection exits with status 2, the CTest test of a renamed
or removed group fails rather than passing with zero tests.

`ntest_discover_tests` registers one CTest test per ntest test. A
`POST_BUILD` command runs the executable with `--list --json` and writes a
CTest script with one `add_test` call per name. Each CTest test runs the
executable with `--run NAME`:

```cmake
ntest_discover_tests(tests
  TEST_PREFIX my. TEST_SUFFIX .test   # prepended/appended to CTest names
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
  PROPERTIES LABELS unit TIMEOUT 30
  EXTRA_ARGS --quiet                   # appended to discovery and test commands
)
```

The function is defined by `add_subdirectory`, `FetchContent_MakeAvailable`
and `find_package(ntest)`. Otherwise, include `cmake/ntest.cmake` from the
ntest source tree.

| Argument | Description |
|---|---|
| `TEST_PREFIX`, `TEST_SUFFIX` | Strings prepended and appended to each test name. By default, the CTest names are the ntest names. |
| `WORKING_DIRECTORY` | Working directory for discovery and for each test. Defaults to `CMAKE_CURRENT_BINARY_DIR`. |
| `PROPERTIES` | Test properties to set on each CTest test. |
| `EXTRA_ARGS` | Arguments appended to the command line for discovery and for each test. |
| `DISCOVERY_TIMEOUT` | Timeout for the discovery run, in seconds. Defaults to 5. |

Until the target has been built, CTest reports a single failing test named
`<target>_NOT_BUILT`. If the discovery run exits with a non-zero status, the
build of the target fails. With CMake 3.19 or later, discovery also records
each test's source location in the `DEF_SOURCE_LINE` test property. Older
versions run the executable with `--list` only and record no locations.

## Limits

- Test names are matched, compared and printed by their first 255 bytes.
  This applies to the full name of a typed or value-parameterized test and
  to `--run` names.
- `NTEST_SKIP` copies at most 255 bytes of the reason.
- The command line accepts at most 32 regular expressions and 32
  `--exclude` options. The number of `--run` options is not limited.
- A failure message of up to 2 KiB is written with a single `write` call
  (`WriteFile` on Windows, `ntest_write` where the program defines it).
  Longer messages may take several calls.
- With `--json`, the text of a failure and of each note is truncated to
  1 KiB.
- Regular expressions have the limits described in
  [Regular expressions](#regular-expressions).
- Freestanding builds support a single thread only.

ntest performs no dynamic allocation, and the number of tests, types, notes
and names is not otherwise limited.

The runner enforces no timeouts and does not run tests in parallel. Text
and JSON lines are the only output formats. JUnit XML and TAP are not
supported.
