//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// A freestanding build on Linux (NTEST_FREESTANDING, -ffreestanding,
// linked -nostdlib -static): no C library at all, and no hooks. ntest
// writes and reads the clock by its own system calls; the program gives
// only what any program without the C library gives: the start (_start:
// argc and argv, the static objects' constructors of .init_array, which
// register the tests, main, exit_group) and memcpy, memmove, memset and
// memcmp, which GCC and Clang call. x86_64 and aarch64. With
// tests/self.cpp, its tests.
#include <ntest/test.hpp>

#include <stddef.h>
#include <stdint.h>

// Loops that the compiler would make a call of the function they are in:
// the empty asm in each is a side effect of every iteration.
extern "C" void *memcpy(void *to, const void *from, size_t n) {
  auto *d = static_cast<unsigned char *>(to);
  const auto *s = static_cast<const unsigned char *>(from);
  for (size_t i = 0; i < n; ++i) {
    d[i] = s[i];
    asm volatile("" ::: "memory");
  }
  return to;
}

extern "C" void *memmove(void *to, const void *from, size_t n) {
  auto *d = static_cast<unsigned char *>(to);
  const auto *s = static_cast<const unsigned char *>(from);
  if (d < s) {
    return memcpy(to, from, n);
  }
  for (size_t i = n; i > 0; --i) {
    d[i - 1] = s[i - 1];
    asm volatile("" ::: "memory");
  }
  return to;
}

extern "C" void *memset(void *to, int c, size_t n) {
  auto *d = static_cast<unsigned char *>(to);
  for (size_t i = 0; i < n; ++i) {
    d[i] = static_cast<unsigned char>(c);
    asm volatile("" ::: "memory");
  }
  return to;
}

extern "C" int memcmp(const void *a, const void *b, size_t n) {
  const auto *x = static_cast<const unsigned char *>(a);
  const auto *y = static_cast<const unsigned char *>(b);
  for (size_t i = 0; i < n; ++i) {
    if (x[i] != y[i]) {
      return x[i] < y[i] ? -1 : 1;
    }
  }
  return 0;
}

extern "C" int main(int argc, char **argv);

typedef void (*Constructor)(void);
extern "C" Constructor __init_array_start[], __init_array_end[];

// exit_group(status), by its system call.
[[noreturn]] static void exit_group(long status) {
  for (;;) {
#if defined(__x86_64__)
    asm volatile("syscall" : : "a"(231L), "D"(status) : "rcx", "r11", "memory");
#else
    register long x8 asm("x8") = 94;
    register long x0 asm("x0") = status;
    asm volatile("svc 0" : : "r"(x8), "r"(x0) : "memory");
#endif
  }
}

// From _start, the stack as the kernel left it: argc, then argv. Runs the
// constructors, main, and exits with what it returns.
extern "C" [[noreturn]] void ntest_start(long *stack) {
  const int argc = static_cast<int>(stack[0]);
  char **argv = reinterpret_cast<char **>(stack + 1);
  for (Constructor *c = __init_array_start; c != __init_array_end; ++c) {
    (*c)();
  }
  exit_group(main(argc, argv));
}

// The stack pointer, aligned to 16 bytes, to ntest_start, the frame
// pointer and return address zero: the outermost frame.
#if defined(__x86_64__)
asm(".text\n"
    ".globl _start\n"
    ".type _start, @function\n"
    "_start:\n"
    "  xor %ebp, %ebp\n"
    "  mov %rsp, %rdi\n"
    "  and $-16, %rsp\n"
    "  call ntest_start\n"
    "  hlt\n");
#elif defined(__aarch64__)
asm(".text\n"
    ".globl _start\n"
    ".type _start, %function\n"
    "_start:\n"
    "  mov x29, #0\n"
    "  mov x30, #0\n"
    "  mov x0, sp\n"
    "  and x1, x0, #-16\n"
    "  mov sp, x1\n"
    "  bl ntest_start\n"
    "  brk #0\n");
#else
#error "tests/freestanding_linux.cpp starts on x86_64 and aarch64"
#endif

NTEST("freestanding_linux/clock") {
  int x = 0;
  NTEST_CHECK_NE(&x, nullptr);
}

NTEST("freestanding_linux/fails") { NTEST_CHECK_EQ(0.25, 0.5); }

NTEST_MAIN();
