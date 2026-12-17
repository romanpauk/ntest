//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// A small program of tests: a ring buffer, its tests, and ntest's main.
#include <ntest/test.hpp>

#include <stddef.h>
#include <stdint.h>

namespace ring {

// A queue of at most N values, in a fixed array.
template <class T, size_t N> class Ring {
public:
  bool push(const T &value) {
    if (count == N) {
      return false;
    }
    items[(first + count++) % N] = value;
    return true;
  }
  bool pop(T &value) {
    if (count == 0) {
      return false;
    }
    value = items[first];
    first = (first + 1) % N;
    --count;
    return true;
  }
  size_t size() const { return count; }
  bool empty() const { return count == 0; }

private:
  T items[N] = {};
  size_t first = 0, count = 0;
};

struct Point {
  int x, y;
  bool operator==(const Point &o) const { return x == o.x && y == o.y; }
};

// How a check's failure prints a Point: found by argument-dependent lookup.
inline void ntest_print(ntest::Out &out, const Point &p) {
  out << "{" << p.x << ", " << p.y << "}";
}

} // namespace ring

NTEST("ring/empty") {
  ring::Ring<int, 4> r;
  int value = 0;
  NTEST_CHECK(r.empty());
  NTEST_CHECK_EQ(r.size(), 0u);
  NTEST_CHECK(!r.pop(value));
}

NTEST("ring/order") {
  ring::Ring<int, 4> r;
  for (int i = 1; i <= 3; ++i) {
    NTEST_REQUIRE(r.push(i * 10));
  }
  for (int i = 1; i <= 3; ++i) {
    NTEST_INFO("i=", i);
    int value = 0;
    NTEST_REQUIRE(r.pop(value));
    NTEST_CHECK_EQ(value, i * 10);
  }
}

NTEST("ring/full") {
  ring::Ring<int, 2> r;
  NTEST_CHECK(r.push(1));
  NTEST_CHECK(r.push(2));
  NTEST_CHECK(!r.push(3));
  NTEST_CHECK_EQ(r.size(), 2u);
}

// A fixture: each test of it starts from a ring of two points.
struct Two {
  ring::Ring<ring::Point, 8> points;
  Two() {
    points.push({1, 2});
    points.push({3, 4});
  }
};

NTEST_F(Two, "ring/points") {
  ring::Point p{0, 0};
  NTEST_REQUIRE(points.pop(p));
  NTEST_CHECK_EQ(p, (ring::Point{1, 2}));
  NTEST_CHECK_EQ(points.size(), 1u);
}

// Typed: once for each type, ring/wrap<int> ...
NTEST_T("ring/wrap", T, int, uint8_t, double) {
  ring::Ring<T, 3> r;
  for (int i = 0; i < 10; ++i) {
    T value{};
    NTEST_REQUIRE(r.push(static_cast<T>(i)));
    NTEST_REQUIRE(r.pop(value));
    NTEST_CHECK_EQ(value, static_cast<T>(i));
  }
  NTEST_CHECK(r.empty());
}

NTEST("text/name") {
  const char *name = "ring";
  NTEST_CHECK_STR_EQ(name, "ring");
  NTEST_CHECK_STR_NE(name, "queue");
}

NTEST_MAIN();
