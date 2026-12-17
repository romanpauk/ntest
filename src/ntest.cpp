//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// ntest as a library, static or shared (ntest::ntest of
// NTEST_HEADER_ONLY=OFF): what the headers declare and do not define,
// compiled once. The programs that link it are compiled with NTEST_LINKED,
// as this is, and with its other definitions (NTEST_SHARED,
// NTEST_FREESTANDING), which ntest::ntest gives them.
#define NTEST_BUILDING 1

#if !defined(NTEST_LINKED)
#error "the library is compiled with NTEST_LINKED"
#endif

#include <ntest/test.hpp>

#include <ntest/detail/test_impl.hpp>
