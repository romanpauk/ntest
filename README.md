# ntest

ntest is a small C++17 unit-testing library that does not use the heap,
exceptions, RTTI or the C++ standard library.

It supports GCC and Clang on Linux and on Windows (MinGW-w64), and MSVC on
Windows. It also works in freestanding programs, including bare metal. You
can use it as a header-only library or build it as a static or shared library. In the
library form, a test file includes only a small header plus `<stddef.h>` and
`<stdint.h>`, so it compiles about as fast as a file without tests.

ntest is a sibling of [nbench](https://github.com/romanpauk/nbench) and is
built the same way.

## Example

A shortened version of [examples/minimal/test.cpp](examples/minimal/test.cpp):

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

// A fixture. The constructor runs before each test that uses it.
struct Two {
  Ring<Point, 8> points;
  Two() { points.push({1, 2}); points.push({3, 4}); }
};

NTEST_F(Two, "ring/points") {
  Point p{0, 0};
  NTEST_REQUIRE(points.pop(p));
  NTEST_CHECK_EQ(p, (Point{1, 2}));
}

// A typed test. It registers ring/wrap<int>, ring/wrap<uint8_t> and
// ring/wrap<double>.
NTEST_T("ring/wrap", T, int, uint8_t, double) {
  Ring<T, 3> r;
  NTEST_CHECK(r.push(T{}));
}

NTEST_MAIN();
```

Running the full example:

```
$ ./ntest_example
8 tests, 8 passed, 0 failed, 0 skipped, 114 checks, 0.001 ms
$ ./ntest_example --list ring/wrap
ring/wrap<int>
ring/wrap<uint8_t>
ring/wrap<double>
```

## Getting started

With CMake, fetch ntest and link your test program against `ntest::main`,
which provides `main`:

```cmake
include(FetchContent)
FetchContent_Declare(ntest
  GIT_REPOSITORY https://github.com/romanpauk/ntest.git
  GIT_TAG master)
FetchContent_MakeAvailable(ntest)

add_executable(tests tests/parse.cpp tests/ring.cpp)
target_link_libraries(tests PRIVATE ntest::main)
add_test(NAME tests COMMAND tests)
```

[Building ntest](docs/building.md) covers the other ways to add ntest to a
project and the available build options.

## Documentation

- [Writing tests](docs/usage.md): checks, fixtures, typed and
  value-parameterized tests, death tests, and the macro reference.
- [Running tests](docs/command-line.md): command-line options, output
  formats, CTest integration, and limits.
- [Building ntest](docs/building.md): CMake options, installing,
  freestanding builds, and Windows.
- [Testing ntest](docs/tests.md): ntest's own test suite and CI.

The comment at the top of [include/ntest/test.hpp](include/ntest/test.hpp)
is the complete specification of the API, the output and the command line.

## License

MIT. See [LICENSE](LICENSE).
