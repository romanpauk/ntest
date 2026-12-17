//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// A freestanding build (NTEST_FREESTANDING, -ffreestanding): ntest with no
// C library header, the program supplying the hooks platform.hpp names.
// Here they call the C library's write and clock_gettime, declared rather
// than included, and the C library gives memset and the start, so that the
// program runs where the tests run; a target without an operating system
// has its own. With tests/self.cpp, its tests.
#include <ntest/test.hpp>

#include <stdint.h>

namespace {
struct Time {
  long seconds, nanoseconds;
};
} // namespace

extern "C" int clock_gettime(int clock, Time *time);
extern "C" long write(int fd, const void *data, unsigned long size);

extern "C" uint64_t ntest_now_ns(void) {
  Time time{0, 0};
  clock_gettime(1, &time); // CLOCK_MONOTONIC
  return static_cast<uint64_t>(time.seconds) * 1000000000u +
         static_cast<uint64_t>(time.nanoseconds);
}

extern "C" long ntest_write(const void *data, unsigned long size) {
  return write(1, data, size);
}

NTEST("freestanding/hooks") {
  NTEST_CHECK_GT(ntest_now_ns(), 0u);
  NTEST_CHECK_EQ(1.5, 1.5);
}

// Selected by the test of a failure's line, freestanding.
NTEST("freestanding/fails") { NTEST_CHECK_EQ(0.25, 0.5); }

NTEST_MAIN();
