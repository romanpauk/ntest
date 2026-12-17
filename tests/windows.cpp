//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// ntest's declarations of Win32 agree with <windows.h>'s: the headers and
// their definitions before <windows.h>, and, compiled with -include
// windows.h, after it. Compiled, not linked (the definitions are the
// library's in a linked form).
#include <ntest/test.hpp>

#include <ntest/detail/test_impl.hpp>

#include <windows.h>

NTEST("windows/tick") { NTEST_CHECK_GT(GetTickCount64(), 0u); }
