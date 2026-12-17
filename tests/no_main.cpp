//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// Tests without NTEST_MAIN: ntest::main gives the program its main.
#include <ntest/test.hpp>

#include <stdint.h>

static uint64_t mix(uint64_t x) {
  x ^= x >> 33;
  x *= 0xff51afd7ed558ccdull;
  return x ^ (x >> 33);
}

NTEST("hash/mix") {
  NTEST_CHECK_NE(mix(1), mix(2));
  NTEST_CHECK_EQ(mix(0), 0u);
}
