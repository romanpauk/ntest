//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// The optional death-test checks (include/ntest/death.hpp).
#include <ntest/death.hpp>

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

NTEST("death/signal") { NTEST_EXPECT_DEATH(::raise(SIGABRT), ""); }

NTEST("death/stderr") {
  NTEST_EXPECT_DEATH({
    ::fputs("boom\n", stderr);
    ::abort();
  }, "bo+m");
}

NTEST("death/exit_code") {
  NTEST_EXPECT_EXIT(::_exit(42), ::ntest::death::exited(42), "");
}

NTEST("death/signal_outcome") {
  NTEST_EXPECT_EXIT(::raise(SIGSEGV), ::ntest::death::killed(SIGSEGV), "");
}

NTEST("death/plain_died") {
  NTEST_EXPECT_EXIT(::_exit(7), ::ntest::death::died(), "");
}

NTEST_MAIN();
