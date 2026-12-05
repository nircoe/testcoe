# testcoe Test Filtering Example

Runs all tests, a single test suite or a single test with testcoe.

## Files

- `main.cpp` - Main program that initializes testcoe and handles test filtering
- `test_suites.cpp` - Multiple test suites for demonstration

## How to Build

```bash
# Build using CMake
mkdir -p build
cd build
cmake ..
cmake --build .
```

## How to Run

### Run all tests:
```bash
./examples/filter/filter_example --all
```

### Run a specific test suite:
```bash
./examples/filter/filter_example --suite=MathSuite
```

### Run a specific test:
```bash
./examples/filter/filter_example --test=StringSuite.Length
```

### Make skips fail the run:
```bash
TESTCOE_SKIPPED_AS_FAILED=1 ./examples/filter/filter_example --suite=SkipSuite
```
Exits non-zero because `SkipSuite.MissingDevice` skips itself. Without the variable it exits 0.

### Skip every test from a global environment:
```bash
TESTCOE_SKIPPED_AS_FAILED=1 ./examples/filter/filter_example --skip-global-setup
```
No test runs. Exits non-zero with the variable set, 0 without it.

### Fail a suite setup:
```bash
./examples/filter/filter_example --fail-suite-setup --suite=SetupSuite
```
`SetupSuite`'s `SetUpTestSuite()` fails, so its test shows as failed, not skipped.

### Show help message:
```bash
./examples/filter/filter_example --help
```

## Test Suites Available

The example contains five test suites:

1. **MathSuite** - Basic mathematical operations:
   - Addition
   - Subtraction
   - Multiplication
   - Division

2. **StringSuite** - String operations:
   - Length
   - Concatenation
   - Comparison

3. **VectorSuite** - Vector operations:
   - Size
   - PushBack
   - Clear

4. **SkipSuite** - A test that skips itself with `GTEST_SKIP()`:
   - MissingDevice

5. **SetupSuite** - A suite with a `SetUpTestSuite()` that fails with `--fail-suite-setup`:
   - NeedsSetup

## Key Points

1. testcoe provides a simple API for running specific tests:
   - `testcoe::run()` - Run all tests
   - `testcoe::run_suite("SuiteName")` - Run a specific test suite
   - `testcoe::run_test("SuiteName", "TestName")` - Run a specific test

2. This example demonstrates how to build a command-line interface around these methods

3. The grid visualization adapts to show only the tests that are being run