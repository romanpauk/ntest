// The consumer's tests, of ntest::main.
#include <ntest/test.hpp>

NTEST("consumer/sum") { NTEST_CHECK_EQ(2 + 2, 4); }
