//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// Death expectations that fail: a child that returns normally, and one whose
// stderr is longer than the failure message holds.
#include <ntest/death.hpp>

#include <stdio.h>

NTEST("fail/death") { NTEST_EXPECT_DEATH((void)0, ""); }

NTEST("fail/long_stderr") {
  NTEST_EXPECT_DEATH(
      {
        for (int i = 0; i < 3000; ++i) {
          fputc('x', stderr);
        }
        _exit(1);
      },
      "never");
}

NTEST_MAIN();
