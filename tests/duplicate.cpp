//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// Two tests of one name: an error at run, before any runs (exit 2).
#include <ntest/test.hpp>

NTEST("twice") { NTEST_CHECK(true); }
NTEST("once") { NTEST_CHECK(true); }
NTEST("twice") { NTEST_CHECK(true); }
NTEST_T("typed", T, int, int) { NTEST_CHECK(sizeof(T) > 0); }

NTEST_MAIN();
