//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// Optional death-test checks for hosted POSIX systems. A statement runs in a
// forked child; its stderr is captured and matched against a regular
// expression, and how it ended is checked against the expected outcome.
//
//   NTEST_EXPECT_DEATH(statement, pattern)
//       the statement ends the child abnormally (a signal or a non-zero exit)
//       and its stderr matches pattern (empty: any output); see died().
//   NTEST_EXPECT_EXIT(statement, outcome, pattern)
//       as above, with outcome died(), exited(code) or killed(signal).
//
// A failing check records an ordinary ntest failure at the macro's line. The
// child runs without the C++ library; the header includes the C library
// headers that fork, pipe, waitpid and stderr use. It is not available in a
// freestanding program or on Windows.
#ifndef NTEST_DEATH_HPP
#define NTEST_DEATH_HPP

#include <ntest/test.hpp>

#if defined(NTEST_FREESTANDING) || defined(_WIN32)
#error "ntest/death.hpp needs a hosted POSIX system (fork and wait)"
#endif

#include <errno.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

namespace ntest {
inline namespace NTEST_ABI {
namespace death {

// How the child must end. died(): abnormally (a signal or a non-zero exit);
// exited(code): exit(code); killed(signal): a signal.
struct Outcome {
  enum Kind { any, exited, signaled } kind;
  int value;
  bool matches(int status) const {
    if (kind == exited) {
      return WIFEXITED(status) && WEXITSTATUS(status) == value;
    }
    if (kind == signaled) {
      return WIFSIGNALED(status) && WTERMSIG(status) == value;
    }
    return !(WIFEXITED(status) && WEXITSTATUS(status) == 0);
  }
};

inline Outcome died() { return {Outcome::any, 0}; }
inline Outcome exited(int code) { return {Outcome::exited, code}; }
inline Outcome killed(int signal) { return {Outcome::signaled, signal}; }

namespace detail {

inline void describe(Out &out, int status) {
  if (WIFEXITED(status)) {
    out << "exited with code " << WEXITSTATUS(status);
  } else if (WIFSIGNALED(status)) {
    out << "killed by signal " << WTERMSIG(status);
  } else {
    out << "ended abnormally";
  }
}

template <class F>
void expect(const char *file, int line, F &&run, Outcome expected,
            const char *pattern) {
  int fds[2];
  if (::pipe(fds) != 0) {
    ::ntest::detail::fail(file, line, "death test: pipe failed");
    return;
  }
  const pid_t child = ::fork();
  if (child < 0) {
    ::close(fds[0]);
    ::close(fds[1]);
    ::ntest::detail::fail(file, line, "death test: fork failed");
    return;
  }
  if (child == 0) {
    ::close(fds[0]);
    if (::dup2(fds[1], STDERR_FILENO) < 0) {
      ::_exit(125);
    }
    ::close(fds[1]);
    run();
    ::_exit(0);
  }
  ::close(fds[1]);
  char output[2048];
  size_t length = 0;
  for (;;) {
    char chunk[256];
    const ssize_t got = ::read(fds[0], chunk, sizeof chunk);
    if (got > 0) {
      const size_t room = sizeof output - 1 - length;
      const size_t copy = static_cast<size_t>(got) < room
                              ? static_cast<size_t>(got)
                              : room;
      for (size_t i = 0; i < copy; ++i) {
        output[length + i] = chunk[i];
      }
      length += copy;
    } else if (got < 0 && errno == EINTR) {
      continue;
    } else {
      break;
    }
  }
  ::close(fds[0]);
  int status = 0;
  while (::waitpid(child, &status, 0) < 0 && errno == EINTR) {
  }
  output[length] = '\0';

  char message[1024];
  Out out(message, sizeof message - 1, 0);
  bool failed = false;
  if (!expected.matches(status)) {
    out << "death test: child ";
    describe(out, status);
    failed = true;
  } else if (pattern != nullptr && pattern[0] != '\0') {
    const char *error = ntest::regex_error(pattern);
    if (error != nullptr) {
      out << "death test: bad stderr pattern: " << error;
      failed = true;
    } else if (ntest::regex_search(pattern, output) != 1) {
      out << "death test: child stderr did not match \"" << pattern << "\"";
      failed = true;
    }
  }
  if (failed) {
    if (length != 0) {
      out << "; stderr: " << output;
    }
    message[out.size] = '\0';
    ::ntest::detail::fail(file, line, message);
  } else {
    ::ntest::detail::passed();
  }
}

} // namespace detail
} // namespace death
} // namespace NTEST_ABI
} // namespace ntest

#define NTEST_EXPECT_DEATH(statement, pattern)                                 \
  ::ntest::death::detail::expect(__FILE__, __LINE__,                           \
                                 [&]() { statement; },                         \
                                 ::ntest::death::died(), pattern)
#define NTEST_EXPECT_EXIT(statement, outcome, pattern)                         \
  ::ntest::death::detail::expect(__FILE__, __LINE__,                           \
                                 [&]() { statement; }, outcome, pattern)

#endif
