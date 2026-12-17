# Command line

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

## JSON lines

`--json` writes JSON lines to stdout instead of text, one object per line and
one write per object, so a test that crashes leaves a `start` without an `end`,
and a test that did not run has neither. Strings are escaped (`"` `\` and
control characters); `file` and `line` hold `__FILE__` and `__LINE__` from the
test's macro (for a typed test, from each type's instantiation):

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

`notes` lists the test's `NTEST_INFO` entries, outermost first, as
`{"file":…,"line":…,"text":…}`. `--shuffle` adds `{"seed":N}` before the tests
and `"seed"` in the summary; `--fail-fast` adds `"stopped":true` when it
stopped; with `--repeat` greater than 1, `start`, `failure` and `end` include
`"repetition":K`. Exit statuses and usage errors (text on stderr) are the same
as without `--json`. The comment at the top of `include/ntest/test.hpp` is the
specification.

## Regular expressions

The regex engine is ntest's own: it interprets the pattern in place by
backtracking, without allocation. It takes characters, `.`, `[...]` and
`[^...]` with ranges, `*` `+` `?` (greedy), `^` `$`, `|`, groups, `\` before
punctuation, and `\d \w \s \D \W \S`; it refuses with an error, rather than
match otherwise, `{n,m}`, lazy quantifiers, `(?...)`, back references and
other letter escapes. A search runs at most 100000 steps and 256 nested
calls, groups nest 16 deep: a pattern that backtracks past those (`(a*)*b`)
is an error, never a silent match or miss. With `argc` 0 or `argv` `nullptr`
(bare metal) every test runs.

## Limits

- A name (`NAME<TYPE>` whole) is matched, compared and printed by its first
  255 bytes; a skip reason is copied up to 255 bytes; 32 REGEX and 32 `--exclude`, any number of `--run`. With
  `--json`, a failure's text and each note's are cut at 1 KiB.
- Regex: 100000 steps and 256 nested calls per search, 16 nested groups.
- Two tests on one line clash (`NTEST` names its object by the line);
  fixtures named with commas need an alias.
- Tests in a static library are linked only if something else of their unit
  is: put them in the program or an object library.
- Freestanding: one thread. Windows: `NTEST_INFO` by a TLS slot.

Not supported: sections, mocks, expression decomposition (`NTEST_CHECK(a == b)`
prints no values; `NTEST_CHECK_EQ` does), death tests, value-parameterized tests
(use a loop with `NTEST_INFO`), test-suite setup, reporters other than the text
and JSON lines above (no JUnit XML or TAP), timeouts, and parallel runs.
