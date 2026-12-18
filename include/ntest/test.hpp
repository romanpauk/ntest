//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// ntest: tests registered in static storage, selected by regular expression
// or by name and run by one call. No heap, no exceptions, no RTTI, no C++
// library; C++17, GCC and Clang (and MSVC on hosted Windows). Header-only, or
// a static or shared library (NTEST_LINKED: platform.hpp says what each
// holds). Linked, a test's unit
// includes this, <stddef.h> and <stdint.h> only: the runner, the regex
// engine, printing and the platform are the library's, compiled once.
//
//   #include <ntest/test.hpp>
//
//   NTEST("parse/number") {              // any name; '/' groups by custom
//     NTEST_CHECK(parse("12") > 0);      // a failure is recorded; on
//     NTEST_CHECK_EQ(parse("12"), 12);   // _NE _LT _LE _GT _GE too
//     NTEST_CHECK_STR_EQ(name(), "abc"); // C strings by content; _STR_NE
//     const char *p = find("x");
//     NTEST_REQUIRE(p != nullptr);       // fails and returns from the test
//     for (int i = 0; i < 4; ++i) {
//       NTEST_INFO("i=", i);             // printed with failures in scope
//       NTEST_CHECK_LT(p[i], 'z');
//     }
//     if (!network()) NTEST_SKIP("no network");   // skips and returns
//   }
//
//   struct Pool {                        // a fixture: default-constructible
//     Pool() { open(); }                 // set-up, of each test
//     ~Pool() { close(); }               // tear-down, also after a failure
//   protected:
//     int size = 4;
//   };
//   NTEST_F(Pool, "pool/size") { NTEST_CHECK_EQ(size, 4); }
//
//   NTEST_T("vector/empty", T, int, Pair<int, long>) {   // typed: per type
//     Vector<T> v;
//     NTEST_CHECK(v.empty());
//   }
//
//   template <class T> struct Store { T value{}; };
//   NTEST_TF(Store, "store/zero", T, int, double) {
//     NTEST_CHECK_EQ(this->value, T{});  // a dependent base: this->
//   }
//
//   NTEST_MAIN();                        // or link ntest::main
//
// Tests
//   NTEST(NAME) { ... }   a test: NAME is any C string (const char *). Its
//       body is a static void function, which returns to end the test.
//   NTEST_F(FIXTURE, NAME) { ... }   a test whose body is a member function
//       of a struct the macro derives from FIXTURE (a class, default-
//       constructible, named without commas: an alias for a template's
//       instance), so FIXTURE's public and protected members are in scope.
//       Each run of the test constructs a fresh object on the stack: the
//       constructor is the set-up, the destructor the tear-down, which runs
//       after the body returns, by NTEST_REQUIRE, NTEST_FAIL and NTEST_SKIP
//       too. Checks in either count for the test; when the constructor
//       fails a check or skips (NTEST_FAIL and NTEST_SKIP return from it)
//       the body is not run.
//   NTEST_T(NAME, T, TYPE...) { ... }   a test of each TYPE: the body is a
//       function template over T, registered once per TYPE as a test of its
//       own, named NAME<TYPE> (TYPE as written, its spaces trimmed:
//       "vector/empty<Pair<int, long>>"). Types may hold commas within <>,
//       (), [] or {}; any number of types.
//   NTEST_TF(FIXTURE, NAME, T, TYPE...) { ... }   both: FIXTURE is a class
//       template of one type, and the body a member of a struct derived from
//       FIXTURE<T>, named as of NTEST_T. FIXTURE<T> is a dependent base, so
//       the body names its members this->member (or FIXTURE<T>::member).
//   Tests run in the order they are registered: within a unit in the order
//   written, across units in the order the static objects are constructed,
//   which is link order with GCC and Clang. Two tests of one name (NAME<TYPE>
//   of a typed one) are an error at run: exit 2. A macro registers one
//   static object named by the line and __COUNTER__, so tests on one line,
//   of one file or of two headers of a unit, do not clash. Tests in a static
//   library are linked only if something else of their unit is: put them in
//   the program or an object library.
//
// Checks (in a test, its fixture or a function they call; also from other
// threads of the running test: counts are atomic and a failure is printed
// by one write)
//   NTEST_CHECK(COND)                    COND false: a failure; on
//   NTEST_CHECK_EQ(A, B)                 A == B, else a failure printing
//   NTEST_CHECK_NE / _LT / _LE / _GT / _GE   both values: != < <= > >=
//   NTEST_CHECK_STR_EQ(A, B)             C strings equal by content (two
//   NTEST_CHECK_STR_NE(A, B)             nullptrs are, nullptr and "" not)
//   NTEST_REQUIRE...                     each of those, which on failure
//                                        returns from the function it is in
//                                        (so: one returning void)
//   NTEST_FAIL(TEXT)                     a failure saying TEXT; returns
//   NTEST_SKIP(WHY)                      the test skipped, unless it failed;
//                                        returns; WHY is copied (up to 255 bytes)
//   NTEST_INFO(VALUE...)                 until the end of its scope, a note
//                                        of the values (as Out prints them,
//                                        strings as they are), printed with
//                                        each failure of this thread
// Each operand is evaluated once, compared with its own operator (the
// compiler's warnings, -Wsign-compare among them, are the program's). An
// operand with a comma outside parentheses goes in parentheses:
// NTEST_CHECK_EQ((f<int, long>()), 1). A string literal compared with _EQ is
// a pointer: _STR_EQ compares text.
// Where the test's unit has exceptions (__cpp_exceptions), a test that
// throws fails with "uncaught exception" (the call is wrapped in the test's
// unit; the library has no exceptions), and there are
//   NTEST_CHECK_THROWS(EXPR)  NTEST_CHECK_THROWS_AS(EXPR, TYPE)
//   NTEST_CHECK_NOTHROW(EXPR) and their NTEST_REQUIRE_ forms.
//
// Values are printed by ntest::Out: bool, char ('a'), integers of every
// width (signed char and unsigned char as numbers), enums as their
// underlying integers, float (0.1f) and double the shortest that reads back
// as the same value (long double as a double), nan and inf, pointers in hex,
// nullptr, C strings quoted and escaped; a type with data() and size() of
// char as a string; a type T for which
//   void ntest_print(ntest::Out &out, const T &value);
// is found by argument-dependent lookup (declared in T's namespace) by it;
// any other as {?}. In ntest_print, out << x prints x as above, but C
// strings and chars as they are: out << "{" << p.x << ", " << p.y << "}".
//
// Output (standard output; usage errors on standard error)
//   FILE:LINE: error: NTEST_CHECK_EQ(a, b) failed: 1 vs 2 [test NAME]
//   FILE:LINE: note: i=3                    one per NTEST_INFO in scope
//   FAILED NAME                             after a test that failed
//   SKIPPED NAME: WHY                       not with --quiet
//   12 tests, 10 passed, 1 failed, 1 skipped, 340 checks, 3.214 ms
// The failure line names the macro and its operands as written, and after
// a colon why: the values, "nothing thrown", "it threw another type", "it
// threw"; NTEST_FAIL's is its TEXT, a throw out of a test's is "uncaught
// exception" at the line of NTEST. The summary counts the tests run (each
// repetition), and the time where there is a clock. --verbose adds
//   RUN NAME                  as a test starts
//   PASSED NAME (0.012 ms)    as it ends: PASSED, FAILED or SKIPPED, timed
//
// JSON lines (--json): on standard output in place of all of the above, of
// --list and of a run, an object a line, each written as it happens by one
// write (of up to 2048 bytes; a test that crashes leaves those before it).
// Strings are escaped (" and \ by \, control characters as \u00XX), their
// other bytes as they are; FILE and LINE as __FILE__ and __LINE__ have them.
//   {"ntest":1}               first: the version of these lines
//   {"test":NAME,"file":FILE,"line":LINE}
//                             --list: a test selected, at the use of its
//                             macro (of a typed one, each type's at that)
//   {"seed":N}                --shuffle's, before any test
//   {"start":NAME,"file":FILE,"line":LINE}
//                             a test starts
//   {"failure":NAME,"file":FILE,"line":LINE,"text":TEXT,
//    "notes":[{"file":FILE,"line":LINE,"text":TEXT},...]}
//                             a failure: TEXT as its line's after "error: "
//                             (NTEST_CHECK_EQ(a, b) failed: 1 vs 2), its
//                             notes outermost first; NAME null outside a test
//   {"end":NAME,"outcome":"passed","checks":N,"ns":N}
//                             a test ended: "passed", "failed" or "skipped"
//                             (and "why":WHY, of NTEST_SKIP), its checks, and
//                             its time where there is a clock
//   {"tests":N,"passed":N,"failed":N,"skipped":N,"checks":N,"ns":N}
//                             last: the summary; "seed":N of --shuffle,
//                             "stopped":true when --fail-fast stopped
// With --repeat over 1, start, failure and end have "repetition":K (0, 1,
// ...) after the place, or the name. A test with a start and no end did not
// end (the program died in it); one without a start did not run. What a
// test prints itself is not ntest's: a line that is no JSON object is not
// one of these. Usage errors are text, on stderr, as without --json.
//
// Command line (ntest::run(argc, argv); NTEST_MAIN's main calls it)
//   program [options] [REGEX...]
//   REGEX             the tests whose name it matches, anywhere (a search:
//                     ^ and $ anchor); of several, those any matches. None:
//                     every test
//   -x, --exclude REGEX  not the tests it matches; repeatable
//   --run NAME        the test of exactly NAME (of a typed test NAME<TYPE>,
//                     as --list prints it); repeatable. With REGEXes, the
//                     tests either selects; --exclude takes them out too.
//                     Tests run in their order, not --run's
//   --run-stdin       as --run, of each line of standard input, to its end
//                     (a \r before the \n dropped; an empty line names
//                     none). Hosted, and freestanding on Linux by ntest's
//                     own read; elsewhere an error
//   --list            the names of the tests selected, one per line, in
//                     their order, nothing else on stdout; exit 0
//   --json            JSON lines (above) in place of the text, of --list
//                     and of a run; -q and -v mean nothing then
//   --repeat N        the selection N times (N >= 1)
//   --shuffle[=SEED]  in an order of SEED (a decimal number; default from
//                     the clock, or 1 without one), new for each
//                     repetition; the seed is printed first and in the
//                     summary. Not of --list
//   --fail-fast       stop after the first test that fails
//   -q, --quiet       failures and the summary only
//   -v, --verbose     a line as each test starts and ends, with its time
//   -h, --help        the usage, on stdout; exit 0
//   --                what follows are REGEXes, even ones starting with -
// --exclude, --run and --repeat take their value as the next argument or
// after =.
// Exit 0 when every test selected passed or skipped, 1 when one failed; 2
// on a usage error (a line naming it and the usage on stderr): an unknown
// option, an option without its value, more than 32 REGEX or 32 --exclude,
// a regex ntest does not take (where it is and why), a NAME of --run or
// --run-stdin no test has ("no test named", on stderr, without the usage),
// standard input --run-stdin cannot read, two tests of one name, and a
// selection of no test (none matches, there is none, or standard input
// named none) -- of --list too, so that a misspelled REGEX or NAME is never
// a pass. With argc 0 or argv nullptr (bare metal) every test runs, as with
// no argument.
//
// Regular expressions: an engine of ntest's own, which interprets the
// pattern in place by backtracking, without allocation: characters, . (any),
// [...] and [^...] of characters, ranges and \d \w \s, * + ? (greedy),
// ^ $, | and ( ) groups, \ before a character other than a letter or digit
// for itself, and \d \w \s \D \W \S (ASCII). Not taken, an error: {n,m},
// lazy and possessive quantifiers, (?...), back references and any other
// escape of a letter or digit. A search takes at most 100000 steps and 256
// nested calls (a group repeated some hundred times), and groups nest 16
// deep: past those it fails as an error, never as a match or none.
// ntest::regex_error and ntest::regex_search are the engine.
//
// Limits: a name (NAME<TYPE> whole) is matched, compared and printed by
// its first 255 bytes (--run's NAME too); a failure of up to 2048 bytes is
// one write, a longer one several; of --json, its text and each note's cut
// at 1024 bytes. No heap: no other limit on tests, types, notes or names
// --run takes.
#ifndef NTEST_TEST_HPP
#define NTEST_TEST_HPP

#include <ntest/platform.hpp>

namespace ntest {
inline namespace NTEST_ABI {

struct Out;

namespace detail {

// A value to print, of what kind; a user type's object and how to print it.
struct Value {
  enum Kind : unsigned char {
    unknown,
    boolean,
    character,
    integer,
    natural,
    real,
    single,
    address,
    null,
    text,
    user
  };
  Kind kind = unknown;
  union {
    int64_t i = 0;
    uint64_t u;
    double d;
    const char *s;
    const void *object;
  };
  union {
    size_t n = 0; // of text: its length, or ~0 to its NUL
    void (*print)(Out &, const void *);
  };
};

inline Value integer(int64_t x) {
  Value v;
  v.kind = Value::integer;
  v.i = x;
  return v;
}
inline Value natural(uint64_t x) {
  Value v;
  v.kind = Value::natural;
  v.u = x;
  return v;
}
inline Value make(bool x) {
  Value v;
  v.kind = Value::boolean;
  v.u = x;
  return v;
}
inline Value make(char x) {
  Value v;
  v.kind = Value::character;
  v.u = static_cast<unsigned char>(x);
  return v;
}
inline Value make(signed char x) { return integer(x); }
inline Value make(short x) { return integer(x); }
inline Value make(int x) { return integer(x); }
inline Value make(long x) { return integer(x); }
inline Value make(long long x) { return integer(x); }
inline Value make(unsigned char x) { return natural(x); }
inline Value make(unsigned short x) { return natural(x); }
inline Value make(unsigned x) { return natural(x); }
inline Value make(unsigned long x) { return natural(x); }
inline Value make(unsigned long long x) { return natural(x); }
inline Value make(wchar_t x) { return natural(static_cast<uint64_t>(x)); }
inline Value make(char16_t x) { return natural(x); }
inline Value make(char32_t x) { return natural(x); }
#if defined(__cpp_char8_t)
inline Value make(char8_t x) { return natural(x); }
#endif
inline Value make(double x) {
  Value v;
  v.kind = Value::real;
  v.d = x;
  return v;
}
inline Value make(long double x) { return make(static_cast<double>(x)); }
inline Value make(float x) {
  Value v = make(static_cast<double>(x));
  v.kind = Value::single;
  return v;
}
inline Value make(decltype(nullptr)) {
  Value v;
  v.kind = Value::null;
  return v;
}
inline Value make(const char *x) {
  Value v;
  v.kind = Value::text;
  v.s = x;
  v.n = ~size_t{0};
  return v;
}
inline Value make(char *x) { return make(static_cast<const char *>(x)); }
template <class T> Value make(T *x) {
  Value v;
  v.kind = Value::address;
  v.u = reinterpret_cast<uintptr_t>(x);
  return v;
}

template <class T> T &declared(); // in unevaluated operands only
template <class T> void print(Out &out, const void *x) {
  ntest_print(out, *static_cast<const T *>(x));
}
// What else prints: ntest_print, found by ADL; data() and size() of char;
// else nothing ({?}). The int, long and ... rank them.
template <class T>
auto described(const T &x, int)
    -> decltype(static_cast<void>(ntest_print(declared<Out>(), x)), Value()) {
  Value v;
  v.kind = Value::user;
  v.object = &x;
  v.print = &print<T>;
  return v;
}
template <class T>
auto described(const T &x, long)
    -> decltype(static_cast<const char *>(x.data()),
                static_cast<size_t>(x.size()), Value()) {
  Value v = make(static_cast<const char *>(x.data()));
  v.n = static_cast<size_t>(x.size());
  return v;
}
template <class T> Value described(const T &, ...) { return Value(); }
template <class T> Value make(const T &x) {
  if constexpr (__is_enum(T)) {
    return make(static_cast<__underlying_type(T)>(x));
  } else {
    return described(x, 0);
  }
}

} // namespace detail

// Where values are printed: a buffer, written to `to` (1: standard output,
// 2: standard error) when full and by flush(); to 0 it keeps what fits and
// drops the rest. operator<< prints a value as ntest prints a check's (see
// above), but C strings and chars as they are.
struct Out {
  char *buffer;
  size_t capacity, size;
  int to;
  Out(char *into, size_t room, int fd)
      : buffer(into), capacity(room), size(0), to(fd) {}
  Out(const Out &) = delete;
  Out &operator=(const Out &) = delete;
  NTEST_API Out &write(const char *data, size_t length);
  NTEST_API void flush();
  NTEST_API Out &operator<<(const char *text);
  Out &operator<<(char *text) {
    return *this << static_cast<const char *>(text);
  }
  NTEST_API Out &operator<<(char c);
  template <class T> Out &operator<<(const T &x) {
    return value(detail::make(x), false);
  }
  // A value; quoted: strings and chars in quotes, escaped, as a check's.
  NTEST_API Out &value(const detail::Value &v, bool quoted);
};

// A registered test: NTEST's static object; NTEST_T's, one per type.
struct Case {
  const char *name;
  const char *file;
  int line;
  void (*function)();
  bool (*guard)(void (*)()); // the call, catching, with exceptions
  const char *types;         // NTEST_T's list, as written, and of it
  int type;                  // this one's, from 0
  Case *next;
  // the runner's
  unsigned order;
  uint64_t key;
  bool selected;
  NTEST_API Case(const char *title, const char *at, int on, void (*body)(),
                 bool (*call)(void (*)()), const char *list = nullptr);
  Case(const Case &) = delete;
  Case &operator=(const Case &) = delete;
};

// Runs the tests the arguments select (the command line above); the exit
// status.
NTEST_API int run(int argc, char **argv);

// nullptr when pattern is a regex ntest takes, else why not, and where at
// (its offset) when given.
NTEST_API const char *regex_error(const char *pattern, size_t *at = nullptr);
// 1 when pattern matches text somewhere, 0 when not; -1 when the pattern is
// not taken or the search ran past its steps.
NTEST_API int regex_search(const char *pattern, const char *text);

namespace detail {

// Checks made, of every test.
#if defined(NTEST_LINKED)
extern NTEST_API size_t checks;
#else
inline size_t checks = 0;
#endif
inline void increment(size_t &x) {
#if defined(NTEST_FREESTANDING)
  ++x;
#elif defined(_MSC_VER)
#if defined(_WIN64)
  ::_InterlockedIncrement64(reinterpret_cast<volatile __int64 *>(&x));
#else
  ::_InterlockedIncrement(reinterpret_cast<volatile long *>(&x));
#endif
#else
  __atomic_fetch_add(&x, 1, __ATOMIC_RELAXED);
#endif
}
inline void passed() { increment(checks); }
// A failure: FILE:LINE: error: WHAT[: A vs B] [test NAME], and the notes.
NTEST_API void fail(const char *file, int line, const char *what);
NTEST_API void fail(const char *file, int line, const char *what,
                    const Value &a, const Value &b);
NTEST_API void skip(const char *why);
// Whether the running test failed or skipped.
NTEST_API bool stopped();
// C strings of the same text, or both nullptr.
NTEST_API bool same(const char *a, const char *b);

// NTEST_INFO's: linked into its thread's notes while in scope.
struct Note {
  const char *file;
  int line;
  const Value *values;
  size_t count;
  Note *up;
  NTEST_API Note(const char *at, int on, const Value *v, size_t n);
  NTEST_API ~Note();
  Note(const Note &) = delete;
  Note &operator=(const Note &) = delete;
};
template <class... T> struct Info {
  Value values[sizeof...(T)];
  Note note;
  Info(const char *at, int on, const T &...x)
      : values{make(x)...}, note(at, on, values, sizeof...(T)) {}
};

// A failure whose message values print as a note, only when it fails. The
// array is non-empty: the _MSG macros require at least one value.
template <class... T>
void fail_message(const char *file, int line, const char *what,
                  const T &...x) {
  Value values[sizeof...(T)] = {make(x)...};
  Note note(file, line, values, sizeof...(T));
  fail(file, line, what);
}
template <class A, class B, class... T>
void fail_comparison_message(const char *file, int line, const char *what,
                             const A &a, const B &b, const T &...x) {
  Value values[sizeof...(T)] = {make(x)...};
  Note note(file, line, values, sizeof...(T));
  fail(file, line, what, make(a), make(b));
}

// NTEST_F's call: the fixture, then the body unless it failed or skipped.
template <class Test> void fixture() {
  Test test;
  if (!stopped()) {
    test.ntest_body();
  }
}

// NTEST_T's tests: one of each type, Run::run<T> the call.
template <class Run, class... T> struct Typed {
  Case cases[sizeof...(T)];
  Typed(const char *name, const char *types, const char *file, int line,
        bool (*guard)(void (*)()))
      : cases{Case(name, file, line, &Run::template run<T>, guard, types)...} {
    for (int i = 0; i < static_cast<int>(sizeof...(T)); ++i) {
      cases[i].type = i;
    }
  }
};

// NTEST_V's tests: one of each value, named NAME<VALUE>, Run::run<T, V>.
template <class Run, class T, T... Values> struct Valued {
  Case cases[sizeof...(Values)];
  char names[sizeof...(Values)][256];
  Value values[sizeof...(Values)];
  Valued(const char *name, const char *file, int line,
         bool (*guard)(void (*)()))
      : cases{Case(name, file, line, &Run::template run<T, Values>, guard)...},
        values{make(Values)...} {
    for (int i = 0; i < static_cast<int>(sizeof...(Values)); ++i) {
      Out out(names[i], sizeof names[i] - 1, 0);
      out << name << '<';
      out.value(values[i], false);
      out << '>';
      names[i][out.size] = '\0';
      cases[i].name = names[i];
    }
  }
};

#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
// A test's call in its own unit, which has exceptions: false when it threw.
static inline bool guarded(void (*function)()) {
  try {
    function();
    return true;
  } catch (...) {
    return false;
  }
}
#define NTEST_GUARD ::ntest::detail::guarded
#else
#define NTEST_GUARD nullptr
#endif

} // namespace detail
} // namespace NTEST_ABI
} // namespace ntest

#define NTEST_CONCAT2(a, b) a##b
#define NTEST_CONCAT(a, b) NTEST_CONCAT2(a, b)
// Clang 22 with -Wpedantic calls __COUNTER__ a C2y extension, which it is in
// C and a long-standing one in C++, with GCC and MSVC: not worth a warning in
// every unit of a test. The pragma holds to the end of the unit.
#if defined(__clang__) && defined(__has_warning)
#if __has_warning("-Wc2y-extensions")
#pragma clang diagnostic ignored "-Wc2y-extensions"
#endif
#endif

// A test's identifier: the line, which reads in a debugger, and __COUNTER__,
// which tells apart tests of one unit on one line of different headers. All
// that is named by it has internal linkage (static, or an anonymous
// namespace), so that the counter, which differs from unit to unit, makes no
// two definitions of one entity differ. NTEST_ID is expanded once for a test:
// as the argument of the macro that uses it.
#define NTEST_ID_LINE(line, counter) ntest_test_##line##_##counter
#define NTEST_ID_AT(line, counter) NTEST_ID_LINE(line, counter)
#define NTEST_ID NTEST_ID_AT(__LINE__, __COUNTER__)

#define NTEST(name) NTEST_PLAIN(name, NTEST_ID)
#define NTEST_PLAIN(name, id)                                                  \
  static void id();                                                            \
  static ::ntest::Case NTEST_CONCAT(id, _case)(name, __FILE__, __LINE__, id,   \
                                               NTEST_GUARD);                   \
  static void id()

#define NTEST_F(base, name) NTEST_FIXED(base, name, NTEST_ID)
#define NTEST_FIXED(base, name, id)                                            \
  namespace {                                                                  \
  struct id : base {                                                           \
    void ntest_body();                                                         \
  };                                                                           \
  }                                                                            \
  static ::ntest::Case NTEST_CONCAT(id, _case)(                                \
      name, __FILE__, __LINE__, ::ntest::detail::fixture<id>, NTEST_GUARD);    \
  void id::ntest_body()

#define NTEST_T(name, T, ...)                                                  \
  NTEST_TYPED(name, T, NTEST_ID, #__VA_ARGS__, __VA_ARGS__)
#define NTEST_TYPED(name, T, id, types, ...)                                   \
  namespace {                                                                  \
  struct id {                                                                  \
    template <class T> static void run();                                      \
  };                                                                           \
  }                                                                            \
  static ::ntest::detail::Typed<id, __VA_ARGS__> NTEST_CONCAT(id, _cases)(     \
      name, types, __FILE__, __LINE__, NTEST_GUARD);                           \
  template <class T> void id::run()

#define NTEST_TF(base, name, T, ...)                                           \
  NTEST_TYPED_FIXED(base, name, T, NTEST_ID, #__VA_ARGS__, __VA_ARGS__)
#define NTEST_TYPED_FIXED(base, name, T, id, types, ...)                       \
  namespace {                                                                  \
  template <class T> struct id : base<T> {                                     \
    void ntest_body();                                                         \
  };                                                                           \
  struct NTEST_CONCAT(id, _run) {                                              \
    template <class T> static void run() {                                     \
      ::ntest::detail::fixture<id<T>>();                                       \
    }                                                                          \
  };                                                                           \
  }                                                                            \
  static ::ntest::detail::Typed<NTEST_CONCAT(id, _run), __VA_ARGS__>           \
      NTEST_CONCAT(id, _cases)(name, types, __FILE__, __LINE__, NTEST_GUARD);  \
  template <class T> void id<T>::ntest_body()

#define NTEST_V(name, TYPE, ...)                                               \
  NTEST_V_TYPED(name, TYPE, NTEST_ID, __VA_ARGS__)
#define NTEST_V_TYPED(name, TYPE, id, ...)                                     \
  namespace {                                                                  \
  struct id {                                                                  \
    template <class T, T V> static void run();                                 \
  };                                                                           \
  }                                                                            \
  static ::ntest::detail::Valued<id, TYPE, __VA_ARGS__>                        \
      NTEST_CONCAT(id, _cases)(name, __FILE__, __LINE__, NTEST_GUARD);         \
  template <class T, T V> void id::run()

#define NTEST_VF(base, name, TYPE, ...)                                        \
  NTEST_VFIXED(base, name, TYPE, NTEST_ID, __VA_ARGS__)
#define NTEST_VFIXED(base, name, TYPE, id, ...)                                \
  namespace {                                                                  \
  template <class T, T V> struct id : base {                                   \
    id() : base(V) {}                                                          \
    void ntest_body();                                                         \
  };                                                                           \
  struct NTEST_CONCAT(id, _run) {                                              \
    template <class T, T V> static void run() {                                \
      ::ntest::detail::fixture<id<T, V>>();                                    \
    }                                                                          \
  };                                                                           \
  }                                                                            \
  static ::ntest::detail::Valued<NTEST_CONCAT(id, _run), TYPE, __VA_ARGS__>    \
      NTEST_CONCAT(id, _cases)(name, __FILE__, __LINE__, NTEST_GUARD);         \
  template <class T, T V> void id<T, V>::ntest_body()

// The checks: COND (parenthesized), what the failure line says, and what
// follows a failure (return, for NTEST_REQUIRE).
#define NTEST_TEST(cond, what, then)                                           \
  do {                                                                         \
    if (cond) {                                                                \
      ::ntest::detail::passed();                                               \
    } else {                                                                   \
      ::ntest::detail::fail(__FILE__, __LINE__, what " failed");               \
      then;                                                                    \
    }                                                                          \
  } while (0)
#define NTEST_COMPARE(macro, op, a, b, then)                                   \
  do {                                                                         \
    const auto &ntest_a = (a);                                                 \
    const auto &ntest_b = (b);                                                 \
    if (ntest_a op ntest_b) {                                                  \
      ::ntest::detail::passed();                                               \
    } else {                                                                   \
      ::ntest::detail::fail(                                                   \
          __FILE__, __LINE__, macro "(" #a ", " #b ") failed",                 \
          ::ntest::detail::make(ntest_a), ::ntest::detail::make(ntest_b));     \
      then;                                                                    \
    }                                                                          \
  } while (0)
#define NTEST_STRING(macro, equal, a, b, then)                                 \
  do {                                                                         \
    const char *ntest_a = (a);                                                 \
    const char *ntest_b = (b);                                                 \
    if (::ntest::detail::same(ntest_a, ntest_b) == (equal)) {                  \
      ::ntest::detail::passed();                                               \
    } else {                                                                   \
      ::ntest::detail::fail(                                                   \
          __FILE__, __LINE__, macro "(" #a ", " #b ") failed",                 \
          ::ntest::detail::make(ntest_a), ::ntest::detail::make(ntest_b));     \
      then;                                                                    \
    }                                                                          \
  } while (0)

#define NTEST_CHECK(...)                                                       \
  NTEST_TEST((__VA_ARGS__), "NTEST_CHECK(" #__VA_ARGS__ ")", )
#define NTEST_CHECK_EQ(a, b) NTEST_COMPARE("NTEST_CHECK_EQ", ==, a, b, )
#define NTEST_CHECK_NE(a, b) NTEST_COMPARE("NTEST_CHECK_NE", !=, a, b, )
#define NTEST_CHECK_LT(a, b) NTEST_COMPARE("NTEST_CHECK_LT", <, a, b, )
#define NTEST_CHECK_LE(a, b) NTEST_COMPARE("NTEST_CHECK_LE", <=, a, b, )
#define NTEST_CHECK_GT(a, b) NTEST_COMPARE("NTEST_CHECK_GT", >, a, b, )
#define NTEST_CHECK_GE(a, b) NTEST_COMPARE("NTEST_CHECK_GE", >=, a, b, )
#define NTEST_CHECK_STR_EQ(a, b)                                               \
  NTEST_STRING("NTEST_CHECK_STR_EQ", true, a, b, )
#define NTEST_CHECK_STR_NE(a, b)                                               \
  NTEST_STRING("NTEST_CHECK_STR_NE", false, a, b, )

#define NTEST_REQUIRE(...)                                                     \
  NTEST_TEST((__VA_ARGS__), "NTEST_REQUIRE(" #__VA_ARGS__ ")", return)
#define NTEST_REQUIRE_EQ(a, b)                                                 \
  NTEST_COMPARE("NTEST_REQUIRE_EQ", ==, a, b, return)
#define NTEST_REQUIRE_NE(a, b)                                                 \
  NTEST_COMPARE("NTEST_REQUIRE_NE", !=, a, b, return)
#define NTEST_REQUIRE_LT(a, b)                                                 \
  NTEST_COMPARE("NTEST_REQUIRE_LT", <, a, b, return)
#define NTEST_REQUIRE_LE(a, b)                                                 \
  NTEST_COMPARE("NTEST_REQUIRE_LE", <=, a, b, return)
#define NTEST_REQUIRE_GT(a, b)                                                 \
  NTEST_COMPARE("NTEST_REQUIRE_GT", >, a, b, return)
#define NTEST_REQUIRE_GE(a, b)                                                 \
  NTEST_COMPARE("NTEST_REQUIRE_GE", >=, a, b, return)
#define NTEST_REQUIRE_STR_EQ(a, b)                                             \
  NTEST_STRING("NTEST_REQUIRE_STR_EQ", true, a, b, return)
#define NTEST_REQUIRE_STR_NE(a, b)                                             \
  NTEST_STRING("NTEST_REQUIRE_STR_NE", false, a, b, return)

#define NTEST_CHECK_MSG(cond, ...)                                             \
  do {                                                                         \
    if (cond) {                                                                \
      ::ntest::detail::passed();                                               \
    } else {                                                                   \
      ::ntest::detail::fail_message(__FILE__, __LINE__,                        \
                                    "NTEST_CHECK_MSG(" #cond ") failed",       \
                                    __VA_ARGS__);                              \
    }                                                                          \
  } while (0)
#define NTEST_REQUIRE_MSG(cond, ...)                                           \
  do {                                                                         \
    if (cond) {                                                                \
      ::ntest::detail::passed();                                               \
    } else {                                                                   \
      ::ntest::detail::fail_message(__FILE__, __LINE__,                        \
                                    "NTEST_REQUIRE_MSG(" #cond ") failed",     \
                                    __VA_ARGS__);                              \
      return;                                                                  \
    }                                                                          \
  } while (0)
#define NTEST_COMPARE_MSG(macro, op, a, b, then, ...)                          \
  do {                                                                         \
    const auto &ntest_a = (a);                                                 \
    const auto &ntest_b = (b);                                                 \
    if (ntest_a op ntest_b) {                                                  \
      ::ntest::detail::passed();                                               \
    } else {                                                                   \
      ::ntest::detail::fail_comparison_message(                                \
          __FILE__, __LINE__, macro "(" #a ", " #b ") failed", ntest_a,        \
          ntest_b, __VA_ARGS__);                                               \
      then;                                                                    \
    }                                                                          \
  } while (0)
#define NTEST_CHECK_EQ_MSG(a, b, ...)                                          \
  NTEST_COMPARE_MSG("NTEST_CHECK_EQ_MSG", ==, a, b, , __VA_ARGS__)
#define NTEST_CHECK_NE_MSG(a, b, ...)                                          \
  NTEST_COMPARE_MSG("NTEST_CHECK_NE_MSG", !=, a, b, , __VA_ARGS__)
#define NTEST_CHECK_LT_MSG(a, b, ...)                                          \
  NTEST_COMPARE_MSG("NTEST_CHECK_LT_MSG", <, a, b, , __VA_ARGS__)
#define NTEST_CHECK_LE_MSG(a, b, ...)                                          \
  NTEST_COMPARE_MSG("NTEST_CHECK_LE_MSG", <=, a, b, , __VA_ARGS__)
#define NTEST_CHECK_GT_MSG(a, b, ...)                                          \
  NTEST_COMPARE_MSG("NTEST_CHECK_GT_MSG", >, a, b, , __VA_ARGS__)
#define NTEST_CHECK_GE_MSG(a, b, ...)                                          \
  NTEST_COMPARE_MSG("NTEST_CHECK_GE_MSG", >=, a, b, , __VA_ARGS__)
#define NTEST_REQUIRE_EQ_MSG(a, b, ...)                                        \
  NTEST_COMPARE_MSG("NTEST_REQUIRE_EQ_MSG", ==, a, b, return, __VA_ARGS__)
#define NTEST_REQUIRE_NE_MSG(a, b, ...)                                        \
  NTEST_COMPARE_MSG("NTEST_REQUIRE_NE_MSG", !=, a, b, return, __VA_ARGS__)
#define NTEST_REQUIRE_LT_MSG(a, b, ...)                                        \
  NTEST_COMPARE_MSG("NTEST_REQUIRE_LT_MSG", <, a, b, return, __VA_ARGS__)
#define NTEST_REQUIRE_LE_MSG(a, b, ...)                                        \
  NTEST_COMPARE_MSG("NTEST_REQUIRE_LE_MSG", <=, a, b, return, __VA_ARGS__)
#define NTEST_REQUIRE_GT_MSG(a, b, ...)                                        \
  NTEST_COMPARE_MSG("NTEST_REQUIRE_GT_MSG", >, a, b, return, __VA_ARGS__)
#define NTEST_REQUIRE_GE_MSG(a, b, ...)                                        \
  NTEST_COMPARE_MSG("NTEST_REQUIRE_GE_MSG", >=, a, b, return, __VA_ARGS__)
#define NTEST_ERROR(...)                                                       \
  do {                                                                         \
    ::ntest::detail::fail_message(__FILE__, __LINE__, "NTEST_ERROR failed",    \
                                  __VA_ARGS__);                               \
  } while (0)
#define NTEST_FAIL_MSG(...)                                                    \
  do {                                                                         \
    ::ntest::detail::fail_message(__FILE__, __LINE__,                          \
                                  "NTEST_FAIL_MSG failed", __VA_ARGS__);       \
    return;                                                                    \
  } while (0)

#define NTEST_FAIL(text)                                                       \
  do {                                                                         \
    ::ntest::detail::fail(__FILE__, __LINE__, text);                           \
    return;                                                                    \
  } while (0)
#define NTEST_SKIP(why)                                                        \
  do {                                                                         \
    ::ntest::detail::skip(why);                                                \
    return;                                                                    \
  } while (0)
#define NTEST_INFO(...)                                                        \
  ::ntest::detail::Info NTEST_CONCAT(ntest_info_, __LINE__)(                   \
      __FILE__, __LINE__, __VA_ARGS__)

#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
#define NTEST_THROWS(what, expr, then)                                         \
  do {                                                                         \
    bool ntest_thrown = false;                                                 \
    try {                                                                      \
      static_cast<void>(expr);                                                 \
    } catch (...) {                                                            \
      ntest_thrown = true;                                                     \
    }                                                                          \
    if (ntest_thrown) {                                                        \
      ::ntest::detail::passed();                                               \
    } else {                                                                   \
      ::ntest::detail::fail(__FILE__, __LINE__,                                \
                            what " failed: nothing thrown");                   \
      then;                                                                    \
    }                                                                          \
  } while (0)
#define NTEST_THROWS_AS(what, expr, then, ...)                                 \
  do {                                                                         \
    int ntest_thrown = 0;                                                      \
    try {                                                                      \
      static_cast<void>(expr);                                                 \
    } catch (__VA_ARGS__ const &) {                                            \
      ntest_thrown = 1;                                                        \
    } catch (...) {                                                            \
      ntest_thrown = 2;                                                        \
    }                                                                          \
    if (ntest_thrown == 1) {                                                   \
      ::ntest::detail::passed();                                               \
    } else {                                                                   \
      ::ntest::detail::fail(__FILE__, __LINE__,                                \
                            ntest_thrown == 0 ? what " failed: nothing thrown" \
                                              : what                           \
                                " failed: it threw another type");             \
      then;                                                                    \
    }                                                                          \
  } while (0)
#define NTEST_NOTHROW(what, expr, then)                                        \
  do {                                                                         \
    bool ntest_thrown = false;                                                 \
    try {                                                                      \
      static_cast<void>(expr);                                                 \
    } catch (...) {                                                            \
      ntest_thrown = true;                                                     \
    }                                                                          \
    if (!ntest_thrown) {                                                       \
      ::ntest::detail::passed();                                               \
    } else {                                                                   \
      ::ntest::detail::fail(__FILE__, __LINE__, what " failed: it threw");     \
      then;                                                                    \
    }                                                                          \
  } while (0)
#define NTEST_CHECK_THROWS(...)                                                \
  NTEST_THROWS("NTEST_CHECK_THROWS(" #__VA_ARGS__ ")", (__VA_ARGS__), )
#define NTEST_CHECK_THROWS_AS(expr, ...)                                       \
  NTEST_THROWS_AS("NTEST_CHECK_THROWS_AS(" #expr ", " #__VA_ARGS__ ")", expr,  \
                  , __VA_ARGS__)
#define NTEST_CHECK_NOTHROW(...)                                               \
  NTEST_NOTHROW("NTEST_CHECK_NOTHROW(" #__VA_ARGS__ ")", (__VA_ARGS__), )
#define NTEST_REQUIRE_THROWS(...)                                              \
  NTEST_THROWS("NTEST_REQUIRE_THROWS(" #__VA_ARGS__ ")", (__VA_ARGS__), return)
#define NTEST_REQUIRE_THROWS_AS(expr, ...)                                     \
  NTEST_THROWS_AS("NTEST_REQUIRE_THROWS_AS(" #expr ", " #__VA_ARGS__ ")",      \
                  expr, return, __VA_ARGS__)
#define NTEST_REQUIRE_NOTHROW(...)                                             \
  NTEST_NOTHROW("NTEST_REQUIRE_NOTHROW(" #__VA_ARGS__ ")", (__VA_ARGS__),      \
                return)
#endif

// A freestanding program's main is a function like any other, which Clang
// names as C++ does: C linkage keeps its name main.
#if defined(NTEST_FREESTANDING)
#define NTEST_MAIN_LINKAGE extern "C"
#else
#define NTEST_MAIN_LINKAGE
#endif
#define NTEST_MAIN()                                                           \
  NTEST_MAIN_LINKAGE int main(int argc, char **argv) {                         \
    return ::ntest::run(argc, argv);                                           \
  }                                                                            \
  static_assert(true, "")

#if !defined(NTEST_LINKED)
#include <ntest/detail/test_impl.hpp>
#endif

#endif
