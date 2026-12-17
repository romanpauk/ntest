//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// A program of tests compiled with exceptions (the library has none): a test
// that throws fails, and NTEST_CHECK_THROWS and the like.
#include <ntest/test.hpp>

namespace {
struct Error {
  int code;
};
struct Other {};
int thrower(int code) {
  if (code != 0) {
    throw Error{code};
  }
  return 0;
}
} // namespace

NTEST("throws/pass") {
  NTEST_CHECK_THROWS(thrower(1));
  NTEST_CHECK_THROWS_AS(thrower(2), Error);
  NTEST_CHECK_NOTHROW(thrower(0));
  NTEST_REQUIRE_THROWS(thrower(3));
  NTEST_REQUIRE_THROWS_AS(thrower(4), Error);
  NTEST_REQUIRE_NOTHROW(thrower(0));
}

NTEST("throws/fail") {
  NTEST_CHECK_THROWS(thrower(0));
  NTEST_CHECK_THROWS_AS(thrower(0), Error);
  NTEST_CHECK_THROWS_AS(throw Other{}, Error);
  NTEST_CHECK_NOTHROW(thrower(5));
  NTEST_REQUIRE_THROWS(thrower(0));
  NTEST_FAIL("past the REQUIRE");
}

NTEST("throws/uncaught") {
  NTEST_CHECK(true);
  thrower(6);
  NTEST_FAIL("past the throw");
}

struct Throwing {
  Throwing() { throw Other{}; }
};
NTEST_F(Throwing, "throws/fixture") { NTEST_FAIL("the body ran"); }

NTEST("throws/after") { NTEST_CHECK(true); }

NTEST_MAIN();
