# ntest

A small C++17 test library: tests registered in static storage, selected by
regular expression or by name, run by one call. No heap, exceptions, RTTI or
C++ library; GCC and Clang (Linux and MinGW-w64 on Windows), and MSVC on hosted
Windows; hosted, or freestanding down to bare metal. Header-only, or a static
or shared library, in which case a test's unit includes one small header and
`<stddef.h>` and `<stdint.h>`, and compiles about as fast as a unit without it.
The sibling of [nbench](https://github.com/romanpauk/nbench), and built the
same way.

```cpp
#include <ntest/test.hpp>

NTEST("ring/order") {
  Ring<int, 4> r;
  for (int i = 1; i <= 3; ++i) NTEST_REQUIRE(r.push(i * 10));
  for (int i = 1; i <= 3; ++i) {
    NTEST_INFO("i=", i);
    int value = 0;
    NTEST_REQUIRE(r.pop(value));
    NTEST_CHECK_EQ(value, i * 10);
  }
}

struct Two {                       // a fixture: set-up and tear-down
  Ring<Point, 8> points;
  Two() { points.push({1, 2}); points.push({3, 4}); }
};
NTEST_F(Two, "ring/points") {
  Point p{0, 0};
  NTEST_REQUIRE(points.pop(p));
  NTEST_CHECK_EQ(p, (Point{1, 2}));
}

NTEST_T("ring/wrap", T, int, uint8_t, double) {   // ring/wrap<int> ...
  Ring<T, 3> r;
  NTEST_CHECK(r.push(T{}));
}

NTEST_MAIN();
```

```
$ ./ntest_example
8 tests, 8 passed, 0 failed, 0 skipped, 114 checks, 0.001 ms
$ ./ntest_example --list ring/wrap
ring/wrap<int>
ring/wrap<uint8_t>
ring/wrap<double>
```

`examples/minimal/test.cpp` is a whole program. The comment at the top of
`include/ntest/test.hpp` specifies the API, the output and the command line.

## Documentation

- [Using ntest](docs/usage.md): macros, value printing, fixtures, typed
  tests, registration order, CTest
- [Command line](docs/command-line.md): options, selection, JSON lines,
  regular expressions, limits
- [Building ntest](docs/building.md): CMake options, add_subdirectory and
  FetchContent, install, freestanding, Windows
- [Testing ntest](docs/tests.md): ntest's own tests and CI
