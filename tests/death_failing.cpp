//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// A death expectation that fails: the child returns normally.
#include <ntest/death.hpp>

NTEST("fail/death") { NTEST_EXPECT_DEATH((void)0, ""); }

NTEST_MAIN();
