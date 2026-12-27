# testcoe Default main() Example

Runs tests with the `main()` that testcoe provides, so the project has no `main.cpp`.

## Files

- `default_main_tests.cpp` - Seven test suites, four of them with a description for `--help`

## How to Build

```bash
# Run from the repo root
cmake -S . -B build -DTESTCOE_BUILD_EXAMPLES=ON
cmake --build build
```

## How to Run

```bash
cd build/examples/default_main

# Run all tests
./default_main_example

# List the flags and the test suites
./default_main_example --help

# List every test
./default_main_example --list

# Run one suite, or one test
./default_main_example --suite=GreetingTests
./default_main_example --test=GreetingTests.SaysHello

# Run the tests 3 times
./default_main_example --repeat=3
```

## Run with CTest

`testcoe_discover_tests(default_main_example)` adds each test to CTest.\
It needs testcoe's `main()` or `run_main()`.\
`ctest` finds the tests from the example's build directory, where testing is enabled, not from the build root:

```bash
cd build/examples/default_main
ctest
```

With Visual Studio or another multi-config generator, run `ctest -C Debug`.

Set `DEFAULT_MAIN_NO_DEVICE=1` to make a global environment skip every test, `ctest` reports them as skipped.

## Key Points

1. Linking `testcoe` is enough.\
   A project that has its own `main()`, in its sources or in a library, keeps using it.
2. `TESTCOE_DESCRIBE_SUITE(GreetingTests, "Builds greeting messages");` in a test file adds a description to the suite
   list in `--help`.\
   For `TEST_P` and typed suites, use the plain suite name, without a prefix or index.
3. An argument that isn't a known flag is an error, and no test runs.\
   This includes Google Test's `--gtest_*` flags, its `GTEST_*` environment variables work.
