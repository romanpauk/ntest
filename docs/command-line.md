# Running tests

A test program built with ntest takes options and regular expressions:

```
program [options] [REGEX...]
```

Without arguments, it runs every test and prints failures and a summary:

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
| `REGEX` | Run the tests whose names match `REGEX`. |
| `-x`, `--exclude REGEX` | Do not run the tests whose names match `REGEX`. Can be repeated. |
| `--run NAME` | Run the test named exactly `NAME`. Can be repeated. |
| `--run-stdin` | Run the tests named on standard input, one name per line. |
| `--list` | Print the names of the selected tests instead of running them. |
| `--json` | Write [JSON lines](#json-lines) instead of text. |
| `--repeat N` | Run the selected tests `N` times. |
| `--shuffle[=SEED]` | Run the tests in a random order. |
| `--fail-fast` | Stop after the first test that fails. |
| `-q`, `--quiet` | Print only failures and the summary. |
| `-v`, `--verbose` | Also print a line when each test starts and ends. |
| `-h`, `--help` | Print the usage and exit. |
| `--` | Treat the remaining arguments as regular expressions, even if they start with `-`. |

`--exclude`, `--run` and `--repeat` take their value either as the next
argument or after `=`, as in `--repeat=3`.

## Selecting tests

A regular expression selects every test whose name it matches anywhere in
the name. Use `^` and `$` to anchor it. With several expressions, a test is
selected if any of them matches. `--exclude` removes matching tests from the
selection.

```
$ ./tests '^parse/' '^ring/' -x slow
```

`--run` selects a test by its exact name, so characters such as `<`, `(` or
`.` need no escaping. For a typed or value-parameterized test, use the full
name that `--list` prints:

```
$ ./ntest_example 'ring/wrap<int>' -v
RUN ring/wrap<int>
PASSED ring/wrap<int> (0.000 ms)
1 test, 1 passed, 0 failed, 0 skipped, 31 checks, 0.005 ms
```

`--run-stdin` reads names from standard input until it ends and runs each
one as if it were given to `--run`. A `\r` before the newline is ignored,
and empty lines are skipped. It is supported in hosted builds and in
freestanding builds on Linux. Elsewhere it is an error.

You can combine regular expressions with `--run` and `--run-stdin`. The
selection then contains every test that any of them selects, minus the
excluded ones. Tests always run in their registration order, not in the
order you named them.

`--list` prints the names of the selected tests in that same order, one per
line, and nothing else:

```
$ ./ntest_example --list ring/wrap
ring/wrap<int>
ring/wrap<uint8_t>
ring/wrap<double>
```

A selection that matches no test is an error, also with `--list`. A
misspelled name or pattern therefore fails instead of passing with zero
tests.

## Repeating and shuffling

`--repeat N` runs the selection `N` times. The summary counts every run of
every test.

`--shuffle` runs the tests in an order derived from a seed, and reshuffles
them for each repetition. Without a value, the seed comes from the clock, or
is 1 if there is no clock. The seed is printed before the first test and in
the summary, so you can reproduce the order with `--shuffle=SEED`.
`--shuffle` does not affect `--list`.

## Output

All output goes to standard output, except usage errors, which go to
standard error. Each failure is printed in the same format as compiler
errors, so editors and IDEs can jump to the line:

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

The paths in these examples are shortened. ntest prints `__FILE__` as the
compiler expands it, which in a CMake build is usually an absolute path.

The error line shows the macro with its arguments as written, followed by
the reason: the two values for a comparison, or a description such as
`nothing thrown`. Each `NTEST_INFO` note in scope follows on its own line.
After a failed test comes a `FAILED` line, and a skipped test prints a
`SKIPPED` line with its reason. `--quiet` leaves out the `SKIPPED` lines.

The last line is the summary. The time is printed only where ntest has a
clock. With `--verbose`, ntest also prints `RUN NAME` when a test starts and
`PASSED`, `FAILED` or `SKIPPED` with the test's time when it ends.

## Exit status

| Status | Meaning |
|---|---|
| 0 | Every selected test passed or was skipped. |
| 1 | At least one test failed. |
| 2 | Usage error. |

These are usage errors:

- an unknown option, or an option without its value;
- more than 32 regular expressions or more than 32 `--exclude` options;
- a regular expression that ntest does not support, or one that exceeds
  the search limits on some test name;
- a `--run` or `--run-stdin` name that no test has;
- standard input that `--run-stdin` cannot read;
- two tests with the same name;
- a selection that contains no tests.

ntest explains the problem on standard error. For errors in the options, it
also prints the usage. For an invalid regular expression, it points to the
offending character:

```
$ ./ntest_failing 'pass{2}'
ntest: bad regex: pass{2}
                      ^ {n,m} is not taken (\{ is the character)
```

When `argc` is 0 or `argv` is null, as can happen on bare metal, every test
runs.

## JSON lines

`--json` replaces the text output with JSON lines, for both `--list` and a
run. Each line is one JSON object and is written with a single `write` as it
happens. If a test crashes, the output has a `start` line for it but no
`end` line. A test that did not run has neither.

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
| `{"ntest":1}` | First. The number is the version of the format. |
| `{"test":NAME,"file":FILE,"line":LINE}` | With `--list`, once per selected test. |
| `{"seed":N}` | With `--shuffle`, before the first test. |
| `{"start":NAME,"file":FILE,"line":LINE}` | When a test starts. |
| `{"failure":NAME,"file":FILE,"line":LINE,"text":TEXT,"notes":[...]}` | For each failure. |
| `{"end":NAME,"outcome":OUTCOME,"checks":N,"ns":N}` | When a test ends. |
| `{"tests":N,"passed":N,"failed":N,"skipped":N,"checks":N,"ns":N}` | Last, as the summary. |

Some details:

- `file` and `line` in `test` and `start` objects give the location of the
  test's macro. All tests of a typed or value-parameterized macro share it.
- `text` is the part of the failure line after `error: `. `notes` lists the
  `NTEST_INFO` notes, outermost first, as
  `{"file":FILE,"line":LINE,"text":TEXT}`.
- A failure outside of any test has `null` as its name.
- `outcome` is `passed`, `failed` or `skipped`. A skipped test also has
  `"why"` with the reason.
- `ns` appears only where ntest has a clock.
- With `--shuffle`, the summary also has `"seed"`. When `--fail-fast` stops
  the run, it has `"stopped":true`.
- With `--repeat` greater than 1, `start`, `failure` and `end` objects have
  `"repetition":K`, counting from 0.

Strings escape `"`, `\` and control characters. Other bytes are written as
they are. `--quiet` and `--verbose` have no effect with `--json`. Usage
errors and exit statuses are the same as for text output.

Anything a test prints itself also ends up on standard output. Lines that
are not JSON objects did not come from ntest.

## Regular expressions

ntest uses its own regular expression engine. It interprets the pattern
directly by backtracking and does not allocate memory. It supports:

- literal characters and `.`;
- bracket expressions `[...]` and `[^...]` with ranges and `\d`, `\w`, `\s`;
- the greedy quantifiers `*`, `+` and `?`;
- the anchors `^` and `$`;
- alternation with `|` and grouping with `( )`;
- `\d`, `\w`, `\s`, `\D`, `\W` and `\S`, matching ASCII characters only;
- `\` followed by any character other than a letter or digit, which matches
  that character.

Anything else is rejected with an error rather than being matched
differently than you might expect. This includes `{n,m}`, lazy and
possessive quantifiers, `(?...)`, back references and other escapes of
letters or digits.

A search takes at most 100000 steps and 256 nested calls, and groups can be
nested at most 16 deep. A pattern that exceeds these limits, such as
`(a*)*b` against a long run of `a` characters, is reported as an error and
the program exits with status 2. It never silently matches or fails to
match.

`ntest::regex_error` and `ntest::regex_search` give programs access to the
same engine. See the [macro reference](usage.md#functions).

## Running from CTest

The simplest setup registers the whole program as one CTest test:

```cmake
add_test(NAME tests COMMAND tests)
```

To make each group pass or fail on its own, register one test per group:

```cmake
foreach(group parse ring text)
  add_test(NAME ${group} COMMAND tests "^${group}/")
endforeach()
```

Because an empty selection exits with status 2, renaming a group makes its
CTest test fail instead of quietly passing with no tests.

`ntest_discover_tests` registers one CTest test per ntest test. After the
target is linked, it runs the program with `--list --json` to get the names,
and CTest then runs each test with `--run NAME`:

```cmake
ntest_discover_tests(tests
  TEST_PREFIX my. TEST_SUFFIX .test   # optional decoration of CTest names
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
  PROPERTIES LABELS unit TIMEOUT 30
  EXTRA_ARGS --quiet                   # passed to discovery and to each run
)
```

The function is available after `add_subdirectory`,
`FetchContent_MakeAvailable` or `find_package(ntest)`. Otherwise, include
`cmake/ntest.cmake` from the ntest source tree.

| Argument | Description |
|---|---|
| `TEST_PREFIX`, `TEST_SUFFIX` | Text added before and after each test name. By default, CTest names are the ntest names. |
| `WORKING_DIRECTORY` | Where the tests run. Defaults to the current binary directory. |
| `PROPERTIES` | CTest properties to set on each test. |
| `EXTRA_ARGS` | Arguments passed to the program, both during discovery and for each test. |
| `DISCOVERY_TIMEOUT` | Time limit for listing the tests, in seconds. Defaults to 5. |

Until the target has been built, CTest reports a single failing test named
`<target>_NOT_BUILT`. With CMake 3.19 or later, each discovered test also
gets its source location in `DEF_SOURCE_LINE`. Older versions of CMake run
the program with plain `--list` and do not record locations.

## Limits

- Test names are matched, compared and printed by their first 255 bytes.
  This applies to the full name of a typed or value-parameterized test and
  to `--run` names.
- A skip reason is copied up to 255 bytes.
- The command line accepts at most 32 regular expressions and 32
  `--exclude` options. There is no limit on `--run`.
- A failure message of up to 2 KiB is written with a single `write`. Longer
  messages may take several writes.
- With `--json`, the text of a failure and of each note is cut at 1 KiB.
- Regular expressions have the limits described in
  [Regular expressions](#regular-expressions).
- Freestanding builds support one thread only.

ntest does not allocate memory, so there is no other limit on the number of
tests, types, notes or names.

The runner has no timeouts and does not run tests in parallel. Besides text
and JSON lines it has no other output formats, such as JUnit XML or TAP.
