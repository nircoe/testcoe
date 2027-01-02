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

Run these from the `build` folder above.\
In a repo root build the binary is
`./examples/filter/filter_example`.

### Run all tests:
```bash
./filter_example --all
```

### Run a specific test suite:
```bash
./filter_example --suite=MathSuite
```

### Run a specific test:
```bash
./filter_example --test=StringSuite.Length
```

### Make skips fail the run:
```bash
TESTCOE_SKIPPED_AS_FAILED=1 ./filter_example --suite=SkipSuite
```
Exits non-zero because `SkipSuite.MissingDevice` skips itself.\
Without the variable it exits 0.

### Skip every test from a global environment:
```bash
TESTCOE_SKIPPED_AS_FAILED=1 ./filter_example --skip-global-setup
```
No test runs, and the summary shows the skip message.\
Exits non-zero with the variable set, 0 without it.

### Catch what a test throws:
```bash
./filter_example --catch-throw
```
`MathSuite.Addition` throws and `main()` catches it.\
What `main()` prints after that shows, and it exits 1.

### Fail a suite setup:
```bash
./filter_example --fail-suite-setup --suite=SetupSuite
```
`SetupSuite`'s `SetUpTestSuite()` fails, so its test shows as failed, not skipped.

### Fail a global setup:
```bash
./filter_example --fail-global-setup --suite=MathSuite
```
A global environment's `SetUp()` fails, so every test shows as failed, not skipped.

### Fail a suite teardown:
```bash
./filter_example --fail-suite-teardown --suite=SetupSuite
```
`SetupSuite`'s `TearDownTestSuite()` fails.\
Every test passes, but the failure is listed and the run exits non-zero.

### Fail a global teardown:
```bash
./filter_example --fail-global-teardown --suite=MathSuite
```
A global environment's `TearDown()` fails.\
It's listed under `Global environment` and the run exits non-zero.

### Match no tests:
```bash
./filter_example --suite=NoSuchSuite
```
Exits non-zero and prints `No tests match the filter "NoSuchSuite.*"`.

### Fail only the first round:
```bash
./filter_example --fail-first-round --suite=MathSuite --gtest_repeat=2
```
`MathSuite.Addition` fails in round 1 and passes in round 2.\
The failure is still listed and the run exits non-zero.

### Skip only the first round:
```bash
TESTCOE_SKIPPED_AS_FAILED=1 ./filter_example --skip-first-round --suite=MathSuite --gtest_repeat=2
```
`MathSuite.Subtraction` skips in round 1 and passes in round 2.\
With the variable set the run still exits non-zero.

### Run several suites one by one:
```bash
./filter_example --suites=StringSuite,MathSuite
```
Each suite is a separate run in the same process.\
The exit code is the last run's.

### Run a suite twice:
```bash
./filter_example --fail-first-round --suites=MathSuite,MathSuite
```
The first run fails.\
The second run reports only its own results and exits 0.

### Time each run on its own:
```bash
./filter_example --slow-first-round --suites=MathSuite,MathSuite
```
The first run takes over a second.\
The second run's `Time Elapsed` doesn't include it.

### Filter with a variable:
```bash
TESTCOE_FILTER="StringSuite.*" ./filter_example
```
`--suite`, `--test` and `--gtest_filter` win over it.

### Set a filter in code before init:
```bash
TESTCOE_FILTER="MathSuite.*" ./filter_example --filter-before-init
```
Runs `StringSuite`, the filter set in code wins.

### Init without arguments:
```bash
./filter_example --init-without-arguments --suite=DeathSuite
```
`testcoe::init()` leaves the death test style as it is.\
Don't run a death test this way on Windows, the child never learns it's a child and starts another one.

### Check the death test style:
```bash
./filter_example --expect-fast-style --suite=DeathSuite --gtest_death_test_style=fast
```
Without the flag the style is `threadsafe` and the run fails.

### Show help message:
```bash
./filter_example --help
```

## Test Suites Available

The example contains seven test suites:

1. **MathSuite** - Basic mathematical operations:
   - Addition
   - DISABLED_Modulo (disabled, so it doesn't run)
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

5. **SkipManySuite** - Two tests that skip themselves with `GTEST_SKIP()`:
   - MissingDevice
   - MissingNetwork

6. **SetupSuite** - A suite whose hooks fail with `--fail-suite-setup` and `--fail-suite-teardown`:
   - NeedsSetup

7. **DeathSuite** - A death test:
   - Exit

## Key Points

1. testcoe can run specific tests:
   - `testcoe::run()` - Run all tests
   - `testcoe::run_suite("SuiteName")` - Run a specific test suite
   - `testcoe::run_test("SuiteName", "TestName")` - Run a specific test
