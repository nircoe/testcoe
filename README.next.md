> [!IMPORTANT]
> **This is the README of the next version, which is not released yet.**\
> For the latest release, read [README.md](README.md).

# testcoe

Visual test progress and crash handling for Google Test.

[![Windows](https://github.com/nircoe/testcoe/actions/workflows/ci-windows.yml/badge.svg)](https://github.com/nircoe/testcoe/actions/workflows/ci-windows.yml)
[![Linux](https://github.com/nircoe/testcoe/actions/workflows/ci-linux.yml/badge.svg)](https://github.com/nircoe/testcoe/actions/workflows/ci-linux.yml)
[![macOS](https://github.com/nircoe/testcoe/actions/workflows/ci-macos.yml/badge.svg)](https://github.com/nircoe/testcoe/actions/workflows/ci-macos.yml)

testcoe adds a real-time test grid and crash reports to [Google Test](https://github.com/google/googletest):

```
Running 12 tests... Completed: 6/12 (P: 4, F: 1, S: 1)
P - Passed, F - Failed, S - Skipped, R - Running, . - Not run yet

MathTests    PSF.. (3/5)
StringTests  PRPP. (3/5)
VectorTests  ..    (0/2)
```

When a test crashes, you get a stack trace instead of a silent failure.\
What your tests print to stdout or `std::cerr` is hidden while the grid runs.

## Requirements

- C++23 or later, linking `testcoe` raises your target to C++23 if it is set lower
- CMake 3.22+
- [Google Test](https://github.com/google/googletest) v1.16.0, fetched automatically
- File:line and source snippets in crash reports need `std::stacktrace` (GCC 13+, MSVC).\
  Elsewhere the report has less detail

## Install

```cmake
include(FetchContent)
FetchContent_Declare(
    testcoe
    # Use one of the two options below, not both.
    # Option 1: the release archive
    URL https://github.com/nircoe/testcoe/archive/refs/tags/v0.4.0.tar.gz
    # Option 2: git clone. Delete the URL line above and uncomment the next two lines
    # GIT_REPOSITORY https://github.com/nircoe/testcoe.git
    # GIT_TAG v0.4.0
)
FetchContent_MakeAvailable(testcoe)

target_link_libraries(your_test_executable PRIVATE testcoe)
```

## Example

```cpp
#include <gtest/gtest.h>

TEST(MathTests, Addition)
{
    EXPECT_EQ(2 + 2, 4);
}
```

testcoe provides `main()`, so linking it is enough.\
Run your tests to see the grid:

```bash
./your_test_executable                            # all tests
./your_test_executable --help                     # flags and test suites
./your_test_executable --suite=MathTests          # one suite
./your_test_executable --test=MathTests.Addition  # one test
./your_test_executable --filter='Math*'           # matching tests
```

If you need setup before the tests run, write your own `main()`:

```cpp
#include <testcoe.hpp>

int main(int argc, char** argv) {
    // Your setup
    return testcoe::run_main(argc, argv);
}
```

`TESTCOE_FILTER`, `TESTCOE_OUTPUT`, `TESTCOE_SHUFFLE`, `TESTCOE_RANDOM_SEED` and `TESTCOE_ALSO_RUN_DISABLED_TESTS`
work like Google Test's `GTEST_*` variables and win over them:

```bash
TESTCOE_FILTER="Math*" ./your_test_executable
```

There is no need to call `InitGoogleTest()`.

To add each test to CTest, call this in the `CMakeLists.txt` that defines the target:

```cmake
enable_testing()
testcoe_discover_tests(your_test_executable)
```

## Documentation

- [`include/testcoe.hpp`](include/testcoe.hpp): the API, including when a run fails
- [Examples](examples/): API misuse, grid, crash, filter and default `main()` programs
- [Architecture](docs/ARCHITECTURE.md): how testcoe works
- [Contributing](docs/CONTRIBUTING.md): build, test and PR rules
- [Roadmap](docs/ROADMAP.md): version history and planned features

## License

MIT License, see [LICENSE](LICENSE).
