//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// ntest platform layer: the definitions of what platform.hpp declares, and
// the thread's notes (NTEST_INFO), which test_impl.hpp includes
// (header-only) or the library compiles once (NTEST_LINKED). The only
// file of ntest that includes a system header.
#ifndef NTEST_DETAIL_PLATFORM_IMPL_HPP
#define NTEST_DETAIL_PLATFORM_IMPL_HPP

#include <ntest/test.hpp>

#if defined(NTEST_FREESTANDING_LINUX)
#include <asm/unistd.h>
#endif
#if defined(NTEST_WINDOWS)
// The tags of <windows.h>'s types, which its declarations below take.
struct _OVERLAPPED;
union _LARGE_INTEGER;
namespace ntest {
inline namespace NTEST_ABI {
namespace platform {
namespace win {
// As <windows.h> declares them: HANDLE void *, DWORD unsigned long (32
// bits), BOOL int; kernel32's, imported.
extern "C" {
__declspec(dllimport) int __stdcall QueryPerformanceCounter(_LARGE_INTEGER *);
__declspec(dllimport) int __stdcall QueryPerformanceFrequency(_LARGE_INTEGER *);
__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long);
__declspec(dllimport) int __stdcall
WriteFile(void *, const void *, unsigned long, unsigned long *, _OVERLAPPED *);
__declspec(dllimport) int __stdcall ReadFile(void *, void *, unsigned long,
                                             unsigned long *, _OVERLAPPED *);
__declspec(dllimport) unsigned long __stdcall TlsAlloc(void);
__declspec(dllimport) int __stdcall TlsFree(unsigned long);
__declspec(dllimport) void *__stdcall TlsGetValue(unsigned long);
__declspec(dllimport) int __stdcall TlsSetValue(unsigned long, void *);
}
} // namespace win
} // namespace platform
} // namespace NTEST_ABI
} // namespace ntest
#elif !defined(NTEST_FREESTANDING)
#include <errno.h>
#include <time.h>
#include <unistd.h>
#endif

namespace ntest {
inline namespace NTEST_ABI {
namespace platform {

#if defined(NTEST_FREESTANDING_LINUX)
// A system call of up to three arguments by its instruction alone, no C
// library; the kernel's result: -errno where it failed.
NTEST_IMPL long system_call(long number, long a, long b, long c) {
#if defined(__x86_64__)
  long result;
  asm volatile("syscall"
               : "=a"(result)
               : "0"(number), "D"(a), "S"(b), "d"(c)
               : "rcx", "r11", "memory");
  return result;
#elif defined(__aarch64__)
  register long x8 asm("x8") = number;
  register long x0 asm("x0") = a;
  register long x1 asm("x1") = b;
  register long x2 asm("x2") = c;
  asm volatile("svc 0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2) : "memory");
  return x0;
#else
  register long a7 asm("a7") = number;
  register long a0 asm("a0") = a;
  register long a1 asm("a1") = b;
  register long a2 asm("a2") = c;
  asm volatile("ecall" : "+r"(a0) : "r"(a7), "r"(a1), "r"(a2) : "memory");
  return a0;
#endif
}
#endif

#if defined(NTEST_FREESTANDING_LINUX)
NTEST_OUTLINE void write(int to, const char *data, size_t size) {
  while (size > 0) {
    const long done =
        ntest_write ? ntest_write(data, size)
                    : system_call(__NR_write, to, reinterpret_cast<long>(data),
                                  static_cast<long>(size));
    if (done <= 0) {
      return;
    }
    data += done;
    size -= static_cast<size_t>(done);
  }
}
NTEST_OUTLINE uint64_t now_ns() {
  if (ntest_now_ns) {
    return ntest_now_ns();
  }
  long time[2] = {0, 0}; // a timespec; 1: CLOCK_MONOTONIC
  if (system_call(__NR_clock_gettime, 1, reinterpret_cast<long>(time), 0) !=
      0) {
    return 0;
  }
  return static_cast<uint64_t>(time[0]) * 1000000000u +
         static_cast<uint64_t>(time[1]);
}
NTEST_OUTLINE long read(char *data, size_t size) {
  long done;
  do { // again when interrupted (-EINTR)
    done = system_call(__NR_read, 0, reinterpret_cast<long>(data),
                       static_cast<long>(size));
  } while (done == -4);
  return done < 0 ? -1 : done;
}
#elif defined(NTEST_FREESTANDING)
NTEST_OUTLINE void write(int, const char *data, size_t size) {
  while (size > 0) {
    // what an unsigned long holds where it has 32 bits
    const unsigned long part =
        size < 0x40000000u ? static_cast<unsigned long>(size) : 0x40000000ul;
    const long done = ntest_write(data, part);
    if (done <= 0) {
      return;
    }
    data += done;
    size -= static_cast<size_t>(done);
  }
}
NTEST_OUTLINE uint64_t now_ns() { return ntest_now_ns ? ntest_now_ns() : 0; }
NTEST_OUTLINE long read(char *, size_t) { return -1; }
#elif defined(NTEST_WINDOWS)
// To a standard handle (-11 output, -12 error): bytes as they are, to a
// pipe, a file or a console.
NTEST_OUTLINE void write(int to, const char *data, size_t size) {
  void *handle = win::GetStdHandle(to == 2 ? static_cast<unsigned long>(-12)
                                           : static_cast<unsigned long>(-11));
  while (size > 0) {
    const unsigned long part =
        size < 0x40000000u ? static_cast<unsigned long>(size) : 0x40000000ul;
    unsigned long done = 0;
    if (win::WriteFile(handle, data, part, &done, nullptr) == 0 || done == 0) {
      return;
    }
    data += done;
    size -= done;
  }
}
NTEST_OUTLINE uint64_t now_ns() {
  int64_t count = 0, f = 0;
  win::QueryPerformanceFrequency(reinterpret_cast<_LARGE_INTEGER *>(&f));
  win::QueryPerformanceCounter(reinterpret_cast<_LARGE_INTEGER *>(&count));
  if (f <= 0) {
    return 0;
  }
  // in two parts, which do not overflow below 18 GHz
  const auto c = static_cast<uint64_t>(count), hz = static_cast<uint64_t>(f);
  return c / hz * 1000000000u + c % hz * 1000000000u / hz;
}
// Of the standard handle -10; a pipe's end fails (ERROR_BROKEN_PIPE): 0.
NTEST_OUTLINE long read(char *data, size_t size) {
  void *handle = win::GetStdHandle(static_cast<unsigned long>(-10));
  const unsigned long part =
      size < 0x40000000u ? static_cast<unsigned long>(size) : 0x40000000ul;
  unsigned long done = 0;
  if (win::ReadFile(handle, data, part, &done, nullptr) == 0) {
    return 0;
  }
  return static_cast<long>(done);
}
#else
NTEST_OUTLINE void write(int to, const char *data, size_t size) {
  while (size > 0) {
    const ssize_t done = ::write(to, data, size);
    if (done <= 0) {
      return;
    }
    data += done;
    size -= static_cast<size_t>(done);
  }
}
NTEST_OUTLINE uint64_t now_ns() {
  timespec ts{};
  if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
    return 0;
  }
  return static_cast<uint64_t>(ts.tv_sec) * 1000000000u +
         static_cast<uint64_t>(ts.tv_nsec);
}
NTEST_OUTLINE long read(char *data, size_t size) {
  ssize_t done;
  do {
    done = ::read(0, data, size);
  } while (done < 0 && errno == EINTR);
  return done < 0 ? -1 : static_cast<long>(done);
}
#endif

// The calling thread's innermost note: a thread-local variable (__thread,
// of a constant: no C++ runtime), freestanding a plain one, and on Windows a
// TLS slot (MinGW's GCC makes __thread emulated TLS, which allocates; MSVC
// has no __thread).
#if defined(NTEST_WINDOWS)
NTEST_IMPL unsigned long tls_index = 0xffffffffu; // TLS_OUT_OF_INDEXES
NTEST_IMPL unsigned long tls() {
#if defined(_MSC_VER)
  volatile long *slot = reinterpret_cast<volatile long *>(&tls_index);
  unsigned long index =
      static_cast<unsigned long>(::_InterlockedCompareExchange(slot, 0, 0));
  if (index == 0xffffffffu) {
    const unsigned long made = win::TlsAlloc();
    const long old =
        ::_InterlockedCompareExchange(slot, static_cast<long>(made), -1L);
    if (old == -1) {
      return made;
    }
    win::TlsFree(made);
    index = static_cast<unsigned long>(old);
  }
  return index;
#else
  unsigned long index = __atomic_load_n(&tls_index, __ATOMIC_ACQUIRE);
  if (index == 0xffffffffu) {
    unsigned long made = win::TlsAlloc(), none = 0xffffffffu;
    if (__atomic_compare_exchange_n(&tls_index, &none, made, false,
                                    __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
      return made;
    }
    win::TlsFree(made);
    index = none;
  }
  return index;
#endif
}
NTEST_IMPL detail::Note *note() {
  return static_cast<detail::Note *>(win::TlsGetValue(tls()));
}
NTEST_IMPL void set_note(detail::Note *n) { win::TlsSetValue(tls(), n); }
#else
#if defined(NTEST_FREESTANDING)
NTEST_IMPL detail::Note *top_note = nullptr;
#else
NTEST_IMPL __thread detail::Note *top_note = nullptr;
#endif
NTEST_IMPL detail::Note *note() { return top_note; }
NTEST_IMPL void set_note(detail::Note *n) { top_note = n; }
#endif

} // namespace platform
} // namespace NTEST_ABI
} // namespace ntest

#endif
