//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// Tests on the lines of the tests of same_line_a.h, which tests/same_line.cpp
// includes into one unit with it: the line alone does not name a test. Keep
// the lines of the two headers the same. SameLineBase, SameLineTyped and
// SameLineValued are the unit's.
struct SameLineFixtureB : SameLineBase {};

NTEST("same_line/plain_b") { NTEST_CHECK(true); }
NTEST_F(SameLineFixtureB, "same_line/fixture_b") {
  NTEST_CHECK(value == 7);
}
NTEST_T("same_line/typed_b", T, int, char) { NTEST_CHECK(sizeof(T) > 0); }
NTEST_V("same_line/valued_b", int, 1, 2) { NTEST_CHECK(V > 0); }
NTEST_TF(SameLineTyped, "same_line/typed_fixture_b", T, int, char) {
  NTEST_CHECK(this->value == T{});
}
NTEST_VF(SameLineValued, "same_line/valued_fixture_b", int, 3, 4) {
  NTEST_CHECK(value == V);
}
