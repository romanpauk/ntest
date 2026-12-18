//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// Two headers with tests on the same lines, included into one unit: the
// generated names do not clash, and every test runs.
#include <ntest/test.hpp>

struct SameLineBase {
  int value = 7;
};
template <class T> struct SameLineTyped {
  T value{};
};
struct SameLineValued {
  int value;
  explicit SameLineValued(int v) : value(v) {}
};

#include "same_line_a.h"
#include "same_line_b.h"
