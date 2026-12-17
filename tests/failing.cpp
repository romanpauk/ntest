//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// Tests that fail, skip and pass on purpose: the ctest entries of
// CMakeLists.txt run this program with arguments and check what it prints
// and its exit status (tests/expect.cmake). Each failure's line is of the
// form test.hpp specifies.
#include <ntest/test.hpp>

#include <stddef.h>
#include <stdint.h>

#if !defined(_WIN32)
#include <pthread.h>
#endif

namespace {
struct Point {
  int x, y;
  bool operator==(const Point &o) const { return x == o.x && y == o.y; }
};
void ntest_print(ntest::Out &out, const Point &p) {
  out << "{" << p.x << ", " << p.y << "}";
}
struct Opaque {
  int x;
  bool operator!=(const Opaque &o) const { return x != o.x; }
};
enum class Color : uint8_t { red = 1, green = 2 };
template <class A, class B> struct Pair {
  A a;
  B b;
};
} // namespace

NTEST("pass/one") { NTEST_CHECK(true); }
NTEST("pass/two") { NTEST_CHECK_EQ(1 + 1, 2); }
NTEST("pass/three") { NTEST_CHECK_NE(1, 2); }
NTEST("pass/four") { NTEST_CHECK_LT(1, 2); }
NTEST("pass/five") { NTEST_CHECK_GE(2, 2); }

NTEST("fail/check") { NTEST_CHECK(1 + 1 == 3); }

NTEST("fail/eq") {
  int a = 1, b = 2;
  NTEST_CHECK_EQ(a, b);
}

NTEST("fail/compare") {
  NTEST_CHECK_NE(0.5, 0.5);
  NTEST_CHECK_LT('b', 'a');
  NTEST_CHECK_LE(Color::green, Color::red);
  NTEST_CHECK_GT(static_cast<int *>(nullptr), static_cast<int *>(nullptr));
  NTEST_CHECK_GE(-1, 0);
  NTEST_CHECK_EQ((Point{1, 2}), (Point{3, 4}));
  NTEST_CHECK_NE(Opaque{1}, Opaque{1});
  NTEST_CHECK_EQ(true, false);
  NTEST_CHECK_EQ(0.1f, 0.2f);
}

NTEST("fail/str") {
  const char *s = "abc", *none = nullptr;
  NTEST_CHECK_STR_EQ(s, "abd");
  NTEST_CHECK_STR_NE(s, "abc");
  NTEST_CHECK_STR_EQ(none, "tab\there");
}

NTEST("fail/require") {
  NTEST_REQUIRE_EQ(2 * 2, 5);
  NTEST_FAIL("past the REQUIRE");
}

NTEST("fail/message") { NTEST_FAIL("custom text"); }

NTEST("fail/info") {
  NTEST_INFO("outer");
  for (int i = 0; i < 4; ++i) {
    NTEST_INFO("i=", i, " half ", i / 2.0);
    NTEST_CHECK_NE(i, 2);
  }
  NTEST_CHECK(false); // the loop's notes are gone; the outer one is not
}

NTEST("skip/plain") { NTEST_SKIP("not here"); }

NTEST("skip/failed") {
  NTEST_CHECK(false);
  NTEST_SKIP("too late");
}

// A fixture whose tear-down checks: it runs after a REQUIRE returned.
struct Teardown {
  int teardown = 1;
  ~Teardown() { NTEST_CHECK_EQ(teardown, 0); }
};
NTEST_F(Teardown, "fixture/require") {
  NTEST_REQUIRE(teardown == 0);
  NTEST_FAIL("past the REQUIRE in a fixture");
}

struct Unready {
  Unready() { NTEST_FAIL("set-up failed"); }
};
NTEST_F(Unready, "fixture/setup_fails") { NTEST_FAIL("the body ran"); }

struct Absent {
  Absent() { NTEST_SKIP("no device"); }
};
NTEST_F(Absent, "fixture/setup_skips") { NTEST_FAIL("the body ran"); }

NTEST_T("typed/size", T, int, long, Pair<int, long long>, Point) {
  NTEST_CHECK_LE(sizeof(T), 8u);
}

template <class T> struct Holder {
  T value{};
};
NTEST_TF(Holder, "typed/fixture", T, int, double) {
  NTEST_CHECK_EQ(this->value, T{});
  this->value = T(1);
  NTEST_CHECK_EQ(this->value, T(2));
}

// What --json escapes: a name and a failure's text with quotes, a
// backslash and control characters, a note with a line break.
NTEST("fail/json \"q\" \\ \t\x01") {
  NTEST_INFO("line\nbreak");
  const char *s = "a\tb";
  NTEST_CHECK_STR_EQ(s, "x");
}

#if !defined(_WIN32)
// Failures from several threads at once: each line whole.
static void *failing(void *) {
  for (int i = 0; i < 50; ++i) {
    NTEST_CHECK_EQ(i, -1);
  }
  return nullptr;
}
NTEST("threads/failures") {
  pthread_t threads[4];
  for (pthread_t &t : threads) {
    NTEST_REQUIRE_EQ(pthread_create(&t, nullptr, failing, nullptr), 0);
  }
  for (pthread_t &t : threads) {
    pthread_join(t, nullptr);
  }
}
#endif


// The reason outlives the call that gave it: its buffer is stack memory
// changed in a destructor after NTEST_SKIP returned.
struct TemporaryReason {
  char text[16] = "temporary";
  ~TemporaryReason() { text[0] = 'X'; }
};
NTEST("skip/temporary") {
  TemporaryReason reason;
  NTEST_SKIP(reason.text);
}

// Lazy failure messages: the values are made only when a check fails.
NTEST("fail/message_values") {
  int calls = 0;
  NTEST_CHECK_MSG(true, ++calls);
  NTEST_CHECK_EQ_MSG(2, 2, ++calls);
  NTEST_CHECK_EQ(calls, 0);
  NTEST_CHECK_MSG(false, "x=", 3, " calls=", calls);
  NTEST_CHECK_EQ_MSG(1, 2, "a=", 3);
  NTEST_ERROR("non-fatal ", 4);
}

NTEST("fail/fail_msg") {
  NTEST_FAIL_MSG("ended ", 5);
  NTEST_FAIL("past");
}

NTEST_MAIN();
