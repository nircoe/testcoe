# testcoe

Visual test progress and crash handling for Google Test.

[![Windows](https://github.com/nircoe/testcoe/actions/workflows/ci-windows.yml/badge.svg)](https://github.com/nircoe/testcoe/actions/workflows/ci-windows.yml)
[![Linux](https://github.com/nircoe/testcoe/actions/workflows/ci-linux.yml/badge.svg)](https://github.com/nircoe/testcoe/actions/workflows/ci-linux.yml)
[![macOS](https://github.com/nircoe/testcoe/actions/workflows/ci-macos.yml/badge.svg)](https://github.com/nircoe/testcoe/actions/workflows/ci-macos.yml)

## What is testcoe?

testcoe adds a real-time test grid and crash reports to [Google Test](https://github.com/google/googletest):

```
Running 12 tests... Completed: 6/12 (P: 4, F: 1, S: 1)
P - Passed, F - Failed, S - Skipped, R - Running, . - Not run yet

MathTests    PSF.. (3/5)
StringTests  PRPP. (3/5)
VectorTests  ..    (0/2)
```

When a test crashes, you get a stack trace instead of a silent failure.

## Quick Start

### 1. Add to your project (CMake)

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

### 2. Write your tests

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
./your_test_executable --list                     # every test name
./your_test_executable --suite=MathTests          # one suite
./your_test_executable --test=MathTests.Addition  # one test
./your_test_executable --repeat=3                 # 3 rounds
```

`--suite` and `--test` take exact names, use the `GTEST_FILTER` environment variable for patterns.\
An unknown argument or a bad value exits 1 before any test runs.\
This includes Google Test's `--gtest_*` flags.\
Its `GTEST_*` environment variables work.

### Your own main()

Write your own `main()` if you need setup before the tests run.\
`run_main()` keeps the flags:

```cpp
#include <testcoe.hpp>

int main(int argc, char** argv) {
    // Your setup
    return testcoe::run_main(argc, argv);
}
```

Don't call `::testing::InitGoogleTest()` before `run_main()`, it does that itself.\
A `main()` in your sources, in one of your libraries or from `GTest::gmock_main` replaces the one from testcoe.

`testcoe::init(&argc, argv)` followed by `testcoe::run()` works too, without `--help`, `--list`, `--suite`, `--test`
and `--repeat`.\
It takes Google Test's `--gtest_*` flags, which `gtest_discover_tests` and IDE test runners need.

### CTest

`testcoe_discover_tests()` adds each test to CTest as its own test:

```cmake
enable_testing()
testcoe_discover_tests(your_test_executable)
```

Call it in the `CMakeLists.txt` that defines the target.\
The target needs testcoe's `main()` or `run_main()`.\
`ctest` finds the tests from the build directory of the `CMakeLists.txt` that calls `enable_testing()`.\
Visual Studio and other multi-config generators need `ctest -C <config>`.

## Features

- Grid visualization: real-time progress on interactive terminals.\
  When output is piped or redirected (e.g. CI logs), a single summary is printed instead.\
  On web, the grid updates live only under Node in a terminal.
- Quiet grid: what tests write to stdout (`std::cout`, `printf`, `std::print`) is discarded while the grid runs.\
  Writes to `stderr` such as `fprintf(stderr, ...)` stay visible, `std::cerr` is hidden.
- Crash handling: stack traces when tests crash
- Skipped tests: shown apart from failures, see [Skipped Tests](#skipped-tests)
- Color support: automatic terminal detection
- Test filtering: run specific tests or suites, the grid shows only the tests that will run
- Default `main()`: flags to run one suite or one test, repeat, and list the tests
- No configuration needed

## Examples

See the [examples/](examples/) directory for demonstrations:
- [API misuse](examples/api/) - How wrong calls are rejected
- [Basic usage](examples/basic/) - Grid visualization
- [Crash handling](examples/crash/) - Stack traces on crashes
- [Default main()](examples/default_main/) - Tests with no `main.cpp`
- [Test filtering](examples/filter/) - Running specific tests

## Requirements

- C++23 or later.\
  Linking `testcoe` raises your target to C++23 if it is set lower.
- CMake 3.22+
- [Google Test](https://github.com/google/googletest) v1.16.0 (fetched automatically)
- Stack traces use `std::stacktrace` where the toolchain supports it (GCC 13+, MSVC), or
  `<execinfo.h>` otherwise (macOS, Clang with libc++).
- File:line and source snippets in crash reports need the `std::stacktrace` backend.\
  The fallback shows function names and addresses.

## API Reference

```cpp
// Initialize testcoe
testcoe::init(&argc, argv);

// Initialize without arguments (uses Google Test's own init)
testcoe::init();

// Check if testcoe was initialized
testcoe::is_initialized();

// Run all tests
testcoe::run();

// Run tests matching a Google Test filter string
testcoe::run("MathTests.*");

// Run specific suite
testcoe::run_suite("MathTests");

// Run specific test
testcoe::run_test("MathTests", "Addition");

// Handle the command line flags and run the tests. Call it instead of init() and run()
testcoe::run_main(argc, argv);

// Describe a suite in the --help list. Goes at file scope in a test file
TESTCOE_DESCRIBE_SUITE(MathTests, "Arithmetic operations");
```

A wrong call, such as `run()` before `init()` or an empty name, prints `Error: <reason>` and returns 1.\
`init()` with a null `argc` or `argv` prints the reason and leaves testcoe uninitialized.

For `TEST_P` and typed suites, `TESTCOE_DESCRIBE_SUITE` takes the plain suite name, without a prefix or index.

## Skipped Tests

Tests that call `GTEST_SKIP()` show as `S` in the grid and get their own section in the final summary, with the skip
message.\
Skips don't change the exit code, same as plain Google Test.

To make skips fail the run (e.g. on a CI machine that should have every device), set `TESTCOE_SKIPPED_AS_FAILED`:

```bash
TESTCOE_SKIPPED_AS_FAILED=1 ./your_tests
```

Any value other than empty or `0` turns it on.\
A `GTEST_SKIP()` in a global environment counts too.\
It runs no test, so every test shows as skipped, with the message in the summary.

A test that Google Test skips because its suite setup failed shows as failed, not skipped.

## Setup and Teardown Failures

A failure in `SetUpTestSuite()`, `TearDownTestSuite()` or a global environment is listed in the summary and fails the
run.

## Empty Selection

A run that selects no tests fails with exit code 1.\
It prints a message naming the filter and a red `NO TESTS RAN. RUN FAILED.` line.\
Plain Google Test exits 0 here, which hides a stale suite or test name.

This also covers a run where every test is `DISABLED_` and a shard that gets no tests (`GTEST_TOTAL_SHARDS` above
the test count).\
With your own `main()` and `init()`, `--gtest_help` and `--gtest_list_tests` run no tests and still exit 0.

## Repeated Runs

With `--gtest_repeat` or `GTEST_REPEAT`, the grid and counts show the last round.\
Test failures from every round are listed with their round number, and any of them fails the run.\
With `TESTCOE_SKIPPED_AS_FAILED`, a skip in any round fails the run too.\
`--repeat=N` (N is 1 or more) does the same through `run_main()` and wins over `GTEST_REPEAT`.

## Documentation

- [Architecture](docs/ARCHITECTURE.md) - How testcoe works internally
- [Contributing](docs/CONTRIBUTING.md) - Development setup and guidelines
- [Roadmap](docs/ROADMAP.md) - Version history and future plans

## License

MIT License - see [LICENSE](LICENSE) file for details.
