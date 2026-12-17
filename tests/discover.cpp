//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// The program of the CTest discovery test: ntest_discover_tests runs it with
// --list --json after it links, and CTest runs each case with --run NAME.
#include <ntest/test.hpp>

NTEST("discover/first") { NTEST_CHECK_EQ(2 + 2, 4); }
NTEST("discover/second") { NTEST_CHECK(true); }
NTEST("discover/say \"hi\"") { NTEST_CHECK_EQ(1, 1); }
