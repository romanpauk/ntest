//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// ntest platform layer: the forms of the library, the program's hooks, and
// what the runner asks of the system (output and a clock), declared here
// and defined in detail/platform_impl.hpp, which alone includes a system
// header.
//
// Hosted by default: on POSIX systems <unistd.h>'s write and read and
// <time.h>'s clock_gettime, no <stdio.h> and no iostreams. With
// NTEST_FREESTANDING (and -ffreestanding) ntest includes no C library header
// and calls nothing of it; one thread then. Where the compiler targets Linux
// on x86_64, aarch64 or riscv64 (NTEST_RAW_SYSCALLS) it makes its system
// calls itself, by their instruction (write, to 1 and 2, clock_gettime, and
// read, of 0, for --run-stdin alone), and includes the kernel's
// <asm/unistd.h> only. The program may supply
//   extern "C" long ntest_write(const void *data, unsigned long size);
//   extern "C" uint64_t ntest_now_ns(void);
// which are used where it does (ntest_write then takes standard error too).
// Else, on bare metal, other systems or architectures, or with
// NTEST_NO_SYSCALLS (bare metal built by a compiler that targets Linux), it
// must supply ntest_write and may supply ntest_now_ns: without it no time
// is printed, and --shuffle's seed is 1 unless given; there is no standard
// input (--run-stdin is an error). As of any
// freestanding program, GCC and Clang expect memcpy, memmove, memset and
// memcmp, and the start code constructs the static objects (the tests)
// before main, which NTEST_MAIN gives C linkage.
// tests/freestanding.cpp is such a program, with the hooks;
// tests/freestanding_linux.cpp one without, nor the C library.
//
// Windows (_WIN32: MinGW-w64's GCC or Clang, or MSVC) by Win32 alone,
// without <windows.h>: the few functions are declared in
// detail/platform_impl.hpp, with the types and attributes <windows.h> gives
// them, so that a program may include it before or after.
//
// GCC and Clang are supported for every form, freestanding included; MSVC is
// supported for hosted Windows only (freestanding, its raw system calls and
// weak hooks remain GCC/Clang, on Linux).
//
// Nothing here allocates, throws or uses RTTI.
#ifndef NTEST_PLATFORM_HPP
#define NTEST_PLATFORM_HPP

#include <stddef.h>
#include <stdint.h>

#if defined(_MSC_VER)
#include <intrin.h>
#endif

// NTEST_RAW_SYSCALLS: Linux on x86_64 (not x32), aarch64 or riscv64, whose
// system calls ntest makes by the instruction itself; not with
// NTEST_NO_SYSCALLS. Only the test of <asm/unistd.h> is here: the
// definitions include it.
#if defined(__linux__) && !defined(NTEST_NO_SYSCALLS) &&                       \
    ((defined(__x86_64__) && !defined(__ILP32__)) || defined(__aarch64__) ||   \
     (defined(__riscv) && __riscv_xlen == 64))
#if defined(__has_include)
#if __has_include(<asm/unistd.h>)
#define NTEST_RAW_SYSCALLS 1
#endif
#else
#define NTEST_RAW_SYSCALLS 1
#endif
#endif
// NTEST_FREESTANDING_LINUX: freestanding, and those system calls in place of
// the C library's.
#if defined(NTEST_FREESTANDING) && defined(NTEST_RAW_SYSCALLS)
#define NTEST_FREESTANDING_LINUX 1
#endif
#if defined(_WIN32) && !defined(NTEST_FREESTANDING)
#define NTEST_WINDOWS 1
#endif

// The forms. Header-only by default: the headers define everything, the
// definitions of what they declare in detail/*_impl.hpp, which test.hpp
// includes at its end. With NTEST_LINKED, a library the program links
// defines those, once (src/ntest.cpp: static, or shared with NTEST_SHARED),
// and a test's unit holds only what its checks and registration need.
// NTEST_API marks what the headers declare, exported from a shared
// library; NTEST_OUTLINE its definitions, inline in a header-only build but
// not inlined into the checks that call them, which stay as small as a
// linked form's (and compile as fast); NTEST_IMPL what only the
// definitions call, and their variables.
#if !defined(NTEST_LINKED)
#define NTEST_API
#if defined(_MSC_VER)
#define NTEST_OUTLINE __declspec(noinline) inline
#else
#define NTEST_OUTLINE __attribute__((noinline)) inline
#endif
#define NTEST_IMPL inline
#else
#if defined(NTEST_SHARED) && defined(_WIN32) && defined(NTEST_BUILDING)
#define NTEST_API __declspec(dllexport)
#elif defined(NTEST_SHARED) && defined(_WIN32)
#define NTEST_API __declspec(dllimport)
#elif defined(NTEST_SHARED)
#define NTEST_API __attribute__((visibility("default")))
#else
#define NTEST_API
#endif
#define NTEST_OUTLINE
#define NTEST_IMPL
#endif

// The version of ntest's interface (test.hpp).
#define NTEST_VERSION 1

// Every name of ntest is in an inline namespace that says the version and
// what changes its layout or what it does: header-only or linked; hosted,
// freestanding, or freestanding by system calls of its own
// (ntest::v1_linked_hosted::Case, which ntest::Case names). A program
// compiled for one does not link with a library built for another.
#if defined(NTEST_LINKED)
#define NTEST_ABI_FORM linked
#else
#define NTEST_ABI_FORM header
#endif
#if defined(NTEST_FREESTANDING_LINUX)
#define NTEST_ABI_HOST freestanding_linux
#elif defined(NTEST_FREESTANDING)
#define NTEST_ABI_HOST freestanding
#else
#define NTEST_ABI_HOST hosted
#endif
#define NTEST_ABI_JOIN2(n, f, h) v##n##_##f##_##h
#define NTEST_ABI_JOIN(n, f, h) NTEST_ABI_JOIN2(n, f, h)
#define NTEST_ABI NTEST_ABI_JOIN(NTEST_VERSION, NTEST_ABI_FORM, NTEST_ABI_HOST)

#if defined(__GNUC__) || defined(__clang__)
#define NTEST_WEAK __attribute__((weak))
#else
#define NTEST_WEAK
#endif
#if defined(NTEST_FREESTANDING_LINUX)
// The program's, where it has them; else the system calls.
extern "C" long ntest_write(const void *data, unsigned long size) NTEST_WEAK;
extern "C" uint64_t ntest_now_ns(void) NTEST_WEAK;
#elif defined(NTEST_FREESTANDING)
extern "C" long ntest_write(const void *data, unsigned long size);
extern "C" uint64_t ntest_now_ns(void) NTEST_WEAK;
#endif

namespace ntest {
inline namespace NTEST_ABI {
namespace platform {

// To standard output (1) or error (2), all of it; freestanding, the
// program's ntest_write, which takes both, where it has one.
NTEST_API void write(int to, const char *data, size_t size);

// A monotonic clock's nanoseconds; 0 where there is none (freestanding
// without ntest_now_ns, off Linux).
NTEST_API uint64_t now_ns();

// Of standard input, up to size bytes: how many it read, 0 at its end (or,
// on Windows, where reading failed), -1 where it failed or there is none
// (freestanding off Linux).
NTEST_API long read(char *data, size_t size);

} // namespace platform
} // namespace NTEST_ABI
} // namespace ntest

#endif
