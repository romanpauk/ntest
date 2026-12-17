//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// ntest tested with ntest: the regex engine, how values print, registration,
// fixtures and typed tests. Every test passes; no main (ntest::main, or
// tests/freestanding*.cpp's, gives it). Hosted, freestanding and on Windows.
#include <ntest/test.hpp>

#include <stddef.h>
#include <stdint.h>

#if !defined(NTEST_FREESTANDING) && !defined(_WIN32)
#include <pthread.h>
#endif

namespace {

bool same_text(const char *a, const char *b) {
  while (*a != '\0' && *a == *b) {
    ++a;
    ++b;
  }
  return *a == *b;
}

#if defined(_MSC_VER)
double positive_inf() {
  union {
    uint64_t u;
    double d;
  } v;
  v.u = 0x7ff0000000000000ull;
  return v.d;
}
double quiet_nan() {
  union {
    uint64_t u;
    double d;
  } v;
  v.u = 0x7ff8000000000000ull;
  return v.d;
}
float positive_inf_f() {
  union {
    uint32_t u;
    float f;
  } v;
  v.u = 0x7f800000u;
  return v.f;
}
#endif

// What out << x, or a check's value of x (quoted), prints.
template <class T> const char *printed(const T &x, bool quoted) {
  static char text[256];
  ntest::Out out(text, sizeof text - 1, 0);
  if (quoted) {
    out.value(ntest::detail::make(x), true);
  } else {
    out << x;
  }
  text[out.size] = '\0';
  return text;
}
template <class T> const char *quoted(const T &x) { return printed(x, true); }

struct Search {
  const char *pattern, *text;
  int found;
};

const Search searches[] = {
    {"", "abc", 1},
    {"", "", 1},
    {"abc", "xabcx", 1},
    {"abd", "abc", 0},
    {"^abc", "abcd", 1},
    {"^bc", "abc", 0},
    {"bc$", "abc", 1},
    {"ab$", "abc", 0},
    {"^$", "", 1},
    {"^$", "a", 0},
    {"a.c", "abc", 1},
    {"a.c", "ac", 0},
    {"ab*c", "ac", 1},
    {"ab*c", "abbbc", 1},
    {"ab+c", "ac", 0},
    {"ab+c", "abbc", 1},
    {"ab?c", "abc", 1},
    {"ab?c", "ac", 1},
    {"ab?c", "abbc", 0},
    {"[abc]+$", "xcab", 1},
    {"^[^abc]", "abc", 0},
    {"^[^abc]", "dabc", 1},
    {"[a-c]x", "bx", 1},
    {"[a-c]x", "dx", 0},
    {"[]a]", "]", 1},
    {"[a-]", "-", 1},
    {"[-a]", "-", 1},
    {"[\\]]", "]", 1},
    {"[\\d.]+$", "v1.5", 1},
    {"^[^\\d]", "1a", 0},
    {"\\d+", "abc123", 1},
    {"^\\d", "a1", 0},
    {"\\w", "!@#", 0},
    {"\\w", "_", 1},
    {"\\s", "a b", 1},
    {"\\S", "   ", 0},
    {"\\D", "123", 0},
    {"\\W", "a_1", 0},
    {"a|b", "xb", 1},
    {"a|b", "xc", 0},
    {"^(a|b)c$", "bc", 1},
    {"^(a|b)c$", "abc", 0},
    {"^(ab)*$", "ababab", 1},
    {"^(ab)*$", "aba", 0},
    {"^(ab)+$", "", 0},
    {"^(ab)?c", "c", 1},
    {"^(a|ab)(c|bcd)$", "abcd", 1},
    {"^(a*)*$", "aaaa", 1},
    {"^(a*)+b", "aaab", 1},
    {"^((a|b)c)+$", "acbc", 1},
    {"^(a|)+$", "aa", 1},
    {"^()$", "", 1},
    {"\\.", "a.b", 1},
    {"\\.", "ab", 0},
    {"a\\*", "a*", 1},
    {"\\(x\\)", "(x)", 1},
    {"x/.*/y", "x/a/b/y", 1},
    {"^parse|text$", "a text", 1},
    {"^parse|text$", "parse it", 1},
    {"^parse|text$", "a parse", 0},
    {"vector<long>", "vector<long>", 1},
    {"vector<int>", "vector<long>", 0},
    {"^a.*b.*c$", "axxbyyc", 1},
    {"^a.*b.*c$", "axxcyyb", 0},
    {"(\\w+/)+x", "a/bc/d/x", 1},
};

struct Error {
  const char *pattern;
  size_t at;
};

const Error errors[] = {
    {"a{2}", 1},
    {"(?=a)", 0},
    {"a**", 2},
    {"*a", 0},
    {"a+?", 2},
    {"(a", 0},
    {"a(b(c)", 1},
    {"a)", 1},
    {"[a", 0},
    {"x[\\", 1},
    {"[b-a]", 1},
    {"\\1", 0},
    {"\\b", 0},
    {"a\\", 1},
    {"^*", 1},
    {"(|*)", 2},
    {"[\\d-z]", 1},
    {"a|*", 2},
    {"[\\x]", 1},
    {"$?", 1},
    {"((((((((((((((((a))))))))))))))))", 0},
    {"(((((((((((((((((a)))))))))))))))))", 16},
};

} // namespace

NTEST("regex/search") {
  for (const Search &s : searches) {
    NTEST_INFO("pattern ", s.pattern, " text ", s.text);
    NTEST_CHECK_EQ(ntest::regex_search(s.pattern, s.text), s.found);
  }
}

NTEST("regex/errors") {
  for (const Error &e : errors) {
    NTEST_INFO("pattern ", e.pattern);
    size_t at = 99;
    const char *why = ntest::regex_error(e.pattern, &at);
    if (e.at == 0 &&
        same_text(e.pattern, "((((((((((((((((a))))))))))))))))")) {
      NTEST_CHECK(why == nullptr); // 16 deep: taken
      continue;
    }
    NTEST_REQUIRE(why != nullptr);
    NTEST_CHECK_EQ(at, e.at);
    NTEST_CHECK_EQ(ntest::regex_search(e.pattern, "a"), -1);
  }
  NTEST_CHECK(ntest::regex_error("^(a|b)*[x-z\\d]\\.$") == nullptr);
  NTEST_CHECK_STR_EQ(ntest::regex_error("a{1}"),
                     "{n,m} is not taken (\\{ is the character)");
}

// Patterns that backtrack without end fail as errors, never as none.
NTEST("regex/pathological") {
  const char *as = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
  NTEST_CHECK_EQ(ntest::regex_search("(a*)*b", as), -1);
  NTEST_CHECK_EQ(ntest::regex_search("(a|a)*b", as), -1);
  NTEST_CHECK_EQ(
      ntest::regex_search("(a|aa)+$",
                          "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaab"),
      -1);
  char abs[601];
  for (int i = 0; i < 600; ++i) {
    abs[i] = i % 2 == 0 ? 'a' : 'b';
  }
  abs[600] = '\0';
  NTEST_CHECK_EQ(ntest::regex_search("^(ab)*$", abs), -1); // nested calls
  NTEST_CHECK_EQ(ntest::regex_search("^(ab)*$", abs + 500), 1);
  NTEST_CHECK_EQ(ntest::regex_search("a*b", as), 0); // linear: within
  NTEST_CHECK_EQ(ntest::regex_search("b|a$", as), 1);
}

NTEST("print/bool_char") {
  NTEST_CHECK_STR_EQ(quoted(true), "true");
  NTEST_CHECK_STR_EQ(quoted(false), "false");
  NTEST_CHECK_STR_EQ(quoted('a'), "'a'");
  NTEST_CHECK_STR_EQ(quoted('\n'), "'\\n'");
  NTEST_CHECK_STR_EQ(quoted('\''), "'\\''");
  NTEST_CHECK_STR_EQ(quoted('\\'), "'\\\\'");
  NTEST_CHECK_STR_EQ(quoted(static_cast<char>(1)), "'\\x01'");
  NTEST_CHECK_STR_EQ(quoted(static_cast<char>(0x7f)), "'\\x7f'");
  NTEST_CHECK_STR_EQ(printed('a', false), "a");
}

NTEST("print/integers") {
  NTEST_CHECK_STR_EQ(quoted(static_cast<signed char>(-5)), "-5");
  NTEST_CHECK_STR_EQ(quoted(static_cast<unsigned char>(200)), "200");
  NTEST_CHECK_STR_EQ(quoted(static_cast<short>(-300)), "-300");
  NTEST_CHECK_STR_EQ(quoted(static_cast<unsigned short>(65535)), "65535");
  NTEST_CHECK_STR_EQ(quoted(0), "0");
  NTEST_CHECK_STR_EQ(quoted(-2147483647 - 1), "-2147483648");
  NTEST_CHECK_STR_EQ(quoted(4294967295u), "4294967295");
  NTEST_CHECK_STR_EQ(quoted(-1L), "-1");
  NTEST_CHECK_STR_EQ(quoted(-1LL), "-1");
  NTEST_CHECK_STR_EQ(quoted(INT64_MIN), "-9223372036854775808");
  NTEST_CHECK_STR_EQ(quoted(INT64_MAX), "9223372036854775807");
  NTEST_CHECK_STR_EQ(quoted(UINT64_MAX), "18446744073709551615");
  NTEST_CHECK_STR_EQ(quoted(10ul), "10");
  NTEST_CHECK_STR_EQ(quoted(10ull), "10");
  NTEST_CHECK_STR_EQ(quoted(L'A'), "65");
  NTEST_CHECK_STR_EQ(quoted(u'A'), "65");
  NTEST_CHECK_STR_EQ(quoted(U'\x1F600'), "128512");
  NTEST_CHECK_STR_EQ(quoted(uint8_t{7}), "7");
  NTEST_CHECK_STR_EQ(quoted(int8_t{-7}), "-7");
}

NTEST("print/double") {
  NTEST_CHECK_STR_EQ(quoted(0.1), "0.1");
  NTEST_CHECK_STR_EQ(quoted(1.0), "1");
  NTEST_CHECK_STR_EQ(quoted(-2.5), "-2.5");
  NTEST_CHECK_STR_EQ(quoted(0.0), "0");
  NTEST_CHECK_STR_EQ(quoted(-0.0), "-0");
  NTEST_CHECK_STR_EQ(quoted(100.0), "100");
  NTEST_CHECK_STR_EQ(quoted(123456.789), "123456.789");
  NTEST_CHECK_STR_EQ(quoted(0.1 + 0.2), "0.30000000000000004");
  NTEST_CHECK_STR_EQ(quoted(1 / 3.0), "0.3333333333333333");
  NTEST_CHECK_STR_EQ(quoted(2 / 3.0), "0.6666666666666666");
  NTEST_CHECK_STR_EQ(quoted(9007199254740992.0), "9007199254740992");
  NTEST_CHECK_STR_EQ(quoted(9007199254740993.0), "9007199254740992");
  NTEST_CHECK_STR_EQ(quoted(1e16), "10000000000000000");
  NTEST_CHECK_STR_EQ(quoted(1e17), "1e+17");
  NTEST_CHECK_STR_EQ(quoted(1.5e300), "1.5e+300");
  NTEST_CHECK_STR_EQ(quoted(1e23), "1e+23");
  NTEST_CHECK_STR_EQ(quoted(0.001), "0.001");
  NTEST_CHECK_STR_EQ(quoted(0.00001), "0.00001");
  NTEST_CHECK_STR_EQ(quoted(0.000001), "1e-6");
  NTEST_CHECK_STR_EQ(quoted(-1.5e-7), "-1.5e-7");
  NTEST_CHECK_STR_EQ(quoted(5e-324), "5e-324");
  NTEST_CHECK_STR_EQ(quoted(1e-323), "1e-323");
  NTEST_CHECK_STR_EQ(quoted(2.2250738585072014e-308),
                     "2.2250738585072014e-308");
  NTEST_CHECK_STR_EQ(quoted(1.7976931348623157e308), "1.7976931348623157e+308");
  NTEST_CHECK_STR_EQ(quoted(0.5), "0.5");
  NTEST_CHECK_STR_EQ(quoted(1024.0), "1024");
  NTEST_CHECK_STR_EQ(quoted(1.0 / 1024), "0.0009765625");
  NTEST_CHECK_STR_EQ(quoted(4.35), "4.35");
  NTEST_CHECK_STR_EQ(quoted(5e-5), "0.00005");
#if defined(_MSC_VER)
  NTEST_CHECK_STR_EQ(quoted(positive_inf()), "inf");
  NTEST_CHECK_STR_EQ(quoted(-positive_inf()), "-inf");
  NTEST_CHECK_STR_EQ(quoted(quiet_nan()), "nan");
#else
  NTEST_CHECK_STR_EQ(quoted(__builtin_inf()), "inf");
  NTEST_CHECK_STR_EQ(quoted(-__builtin_inf()), "-inf");
  NTEST_CHECK_STR_EQ(quoted(__builtin_nan("")), "nan");
#endif
  NTEST_CHECK_STR_EQ(quoted(0.5L), "0.5");
}

NTEST("print/float") {
  NTEST_CHECK_STR_EQ(quoted(0.1f), "0.1f");
  NTEST_CHECK_STR_EQ(quoted(1.0f), "1f");
  NTEST_CHECK_STR_EQ(quoted(0.3f), "0.3f");
  NTEST_CHECK_STR_EQ(quoted(-2.5f), "-2.5f");
  NTEST_CHECK_STR_EQ(quoted(16777216.0f), "16777216f");
  NTEST_CHECK_STR_EQ(quoted(3.4028235e38f), "3.4028235e+38f");
  NTEST_CHECK_STR_EQ(quoted(1.17549435e-38f), "1.1754944e-38f");
  NTEST_CHECK_STR_EQ(quoted(1e-45f), "1e-45f");
#if defined(_MSC_VER)
  NTEST_CHECK_STR_EQ(quoted(positive_inf_f()), "inf");
#else
  NTEST_CHECK_STR_EQ(quoted(__builtin_inff()), "inf");
#endif
}

namespace {
enum Plain { plain = -3 };
enum class Small : uint8_t { big = 200 };
struct Point {
  int x, y;
};
void ntest_print(ntest::Out &out, const Point &p) {
  out << "{" << p.x << ", " << p.y << "}";
}
struct Line {
  Point from, to;
};
void ntest_print(ntest::Out &out, const Line &l) {
  out << l.from << " to " << l.to << " named " << "x" << '!';
}
struct View {
  const char *p;
  size_t n;
  const char *data() const { return p; }
  size_t size() const { return n; }
};
struct Opaque {
  int x;
};
} // namespace

NTEST("print/other") {
  int x = 0;
  NTEST_CHECK_STR_EQ(quoted(reinterpret_cast<int *>(0x1234)), "0x1234");
  NTEST_CHECK_STR_EQ(quoted(reinterpret_cast<int *>(0xabcdef0)), "0xabcdef0");
  NTEST_CHECK_STR_EQ(quoted(static_cast<int *>(nullptr)), "nullptr");
  NTEST_CHECK_STR_EQ(quoted(nullptr), "nullptr");
  NTEST_CHECK(quoted(&x)[0] == '0' && quoted(&x)[1] == 'x');
  NTEST_CHECK_STR_EQ(quoted("a\"b\n"), "\"a\\\"b\\n\"");
  NTEST_CHECK_STR_EQ(quoted(static_cast<const char *>(nullptr)), "nullptr");
  char text[] = "mutable";
  NTEST_CHECK_STR_EQ(quoted(static_cast<char *>(text)), "\"mutable\"");
  NTEST_CHECK_STR_EQ(quoted(plain), "-3");
  NTEST_CHECK_STR_EQ(quoted(Small::big), "200");
  NTEST_CHECK_STR_EQ(quoted(Point{1, -2}), "{1, -2}");
  NTEST_CHECK_STR_EQ(quoted(Line{{1, 2}, {3, 4}}), "{1, 2} to {3, 4} named x!");
  NTEST_CHECK_STR_EQ(quoted(View{"abcdef", 2}), "\"ab\"");
  NTEST_CHECK_STR_EQ(printed(View{"abcdef", 3}, false), "abc");
  NTEST_CHECK_STR_EQ(quoted(Opaque{1}), "{?}");
  NTEST_CHECK_STR_EQ(printed("raw \"text\"", false), "raw \"text\"");
  NTEST_CHECK_STR_EQ(printed(12.5, false), "12.5");
}

NTEST("print/out") {
  char text[4];
  ntest::Out out(text, sizeof text, 0);
  out << "abcdef";
  NTEST_CHECK_EQ(out.size, 4u);
  NTEST_CHECK_EQ(text[3], 'd');
  char more[64];
  ntest::Out raw(more, sizeof more - 1, 0);
  raw << "n=" << 5 << ',' << true << ' ' << -1.25f;
  more[raw.size] = '\0';
  NTEST_CHECK_STR_EQ(more, "n=5,true -1.25f");
}

// Checks compare as their operators do, each operand once.
NTEST("checks/operands") {
  int calls = 0;
  auto next = [&calls] { return ++calls; };
  NTEST_CHECK_EQ(next(), 1);
  NTEST_CHECK_NE(next(), 1);
  NTEST_CHECK_LT(next(), 4);
  NTEST_CHECK_LE(next(), 4);
  NTEST_CHECK_GT(next(), 4);
  NTEST_CHECK_GE(next(), 6);
  NTEST_CHECK_EQ(calls, 6);
  NTEST_REQUIRE_EQ(calls, 6);
  NTEST_REQUIRE_GE(1.5, 1.5);
  NTEST_CHECK_EQ(Small::big, Small::big);
  const char a[] = "same", *b = "same";
  NTEST_CHECK_STR_EQ(a, b);
  NTEST_CHECK_STR_NE(a, "other");
  NTEST_CHECK_STR_NE(a, nullptr);
  NTEST_CHECK(ntest::detail::same(nullptr, nullptr));
  NTEST_CHECK(!ntest::detail::same("", nullptr));
  NTEST_REQUIRE_STR_EQ(b, "same");
}

// Registration: within a unit in the order written.
static int registered = 0;
NTEST("order/first") { NTEST_CHECK_EQ(registered++, 0); }
NTEST("order/second") { NTEST_CHECK_EQ(registered++, 1); }
NTEST_T("order/typed", T, char, short, int) {
  NTEST_CHECK_EQ(registered++, sizeof(T) == 1 ? 2 : sizeof(T) == 2 ? 3 : 4);
}

// Fixtures: set-up before the body, tear-down after, a fresh one each.
static char events[16];
static int event_count = 0;
static void event(char e) {
  if (event_count < 15) {
    events[event_count++] = e;
  }
}
struct Logged {
  int value = 7;
  Logged() { event('c'); }
  ~Logged() { event('d'); }

protected:
  int hidden = 3;
};
NTEST_F(Logged, "fixture/first") {
  NTEST_CHECK_EQ(value, 7);
  NTEST_CHECK_EQ(hidden, 3);
  value = 8;
  event('b');
}
NTEST_F(Logged, "fixture/second") {
  NTEST_CHECK_EQ(value, 7);
  event('b');
}
NTEST("fixture/order") {
  events[event_count] = '\0';
  NTEST_CHECK_STR_EQ(events, "cbdcbd");
}

namespace {
template <class A, class B> struct Pair {
  A a;
  B b;
  bool operator==(const Pair &o) const { return a == o.a && b == o.b; }
};
bool operator==(const Point &a, const Point &b) {
  return a.x == b.x && a.y == b.y;
}
template <class T> struct Holder {
  T value{};
  [[maybe_unused]] static int made;
  Holder() { ++made; }
};
template <class T> int Holder<T>::made = 0;
} // namespace

NTEST_T("typed/values", T, int, Pair<int, long>, Point, double) {
  T a{}, b{};
  NTEST_CHECK_EQ(a, b);
  NTEST_CHECK_EQ(sizeof(a), sizeof(T));
}

NTEST_TF(Holder, "typed/fixture", T, int, Pair<char, char>) {
  NTEST_CHECK_EQ(this->value, T{});
  NTEST_CHECK_EQ(Holder<T>::made, 1);
  this->value = T{};
}

NTEST_V("valued/values", int, 1, 2, 3) {
  NTEST_CHECK(V >= 1 && V <= 3);
}

NTEST_V("valued/bool", bool, false, true) {
  NTEST_CHECK(V == false || V == true);
}

struct ValuedFixture {
  explicit ValuedFixture(int v) : offset(v) {}
  int offset;
};
NTEST_VF(ValuedFixture, "valued/fixture", int, 10, 20) {
  NTEST_CHECK_EQ(offset, V);
}

#if !defined(NTEST_FREESTANDING) && !defined(_WIN32)
// Checks from the threads of a test.
static void *checker(void *) {
  for (int i = 0; i < 1000; ++i) {
    NTEST_CHECK_LT(i, 1000);
  }
  return nullptr;
}
NTEST("threads/checks") {
  pthread_t threads[4];
  for (pthread_t &t : threads) {
    NTEST_REQUIRE_EQ(pthread_create(&t, nullptr, checker, nullptr), 0);
  }
  for (pthread_t &t : threads) {
    pthread_join(t, nullptr);
  }
}
#endif
