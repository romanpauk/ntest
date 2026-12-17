//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// The consumer's tests, of ntest::main.
#include <ntest/test.hpp>

NTEST("consumer/sum") { NTEST_CHECK_EQ(2 + 2, 4); }
