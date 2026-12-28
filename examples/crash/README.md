# testcoe Crash Handling Example

Shows how testcoe catches crashes and prints a stack trace.

## Files

- `main.cpp` - Main program that initializes testcoe and runs the tests
- `crash_tests.cpp` - Various tests demonstrating different types of crashes
- `crash_source_tests.cpp` - Crashes with a wrong file name or line in the debug info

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
In a repo root build the binary is `./examples/crash/crash_example`.

By default only the non-crashing `BasicTests` and `DeathFilterTests` run.\
The `CrashTests` suite is excluded:

```bash
./crash_example
```

To run crash tests, pass one of these flags as the first argument.\
`--gtest_filter` has no effect here, because `main.cpp` always runs with its own filter.

- `--run-segfault` - `CrashTests.SegmentationFault`
- `--run-abort` - `CrashTests.Abort`
- `--run-divbyzero` - `CrashTests.DivideByZero`
- `--run-sigfpe`, `--run-sigill`, `--run-sigterm`, `--run-sigint` - `CrashTests.RaiseSigfpe`, `RaiseSigill`,
  `RaiseSigterm` and `RaiseSigint`, each raises its signal with `raise()`
- `--run-short-source`, `--run-missing-source` - `CrashTests.ShortSourceFile` and `MissingSourceFile`, crashes
  whose source file is too short or doesn't exist
- `--run-joined-source` - `CrashTests.JoinedSourcePath`, a crash whose source path has a directory joined in front
- `--run-heap-corruption` - `CrashTests.HeapCorruption`
- `--run-crash-suite` - the whole `CrashTests` suite
- `--run-death-test` - `CrashTests.AbortDeathTest`
- `--run-exit-death-test` - `CrashTests.ExitDeathTest`
- `--run-death-suite` - the whole `DeathFilterTests` suite, a threadsafe death test run with `run_suite()`

```bash
# Run only the segmentation fault test
./crash_example --run-segfault
```

The process ends at the first crash, so `--run-crash-suite` stops at `SegmentationFault`.

Or use the provided CMake targets:

```bash
# Run only the divide by zero test
cmake --build . --target run_crash_example_DivideByZero
```

The targets are `run_crash_example_SegmentationFault`, `run_crash_example_DivideByZero`,
`run_crash_example_Abort`, `run_crash_example_RaiseSigfpe`, `run_crash_example_RaiseSigill`,
`run_crash_example_RaiseSigterm`, `run_crash_example_RaiseSigint`, `run_crash_example_ShortSourceFile`,
`run_crash_example_MissingSourceFile`, `run_crash_example_JoinedSourcePath`, `run_crash_example_HeapCorruption`,
`run_crash_example_AbortDeathTest` and `run_crash_example_ExitDeathTest`.

## Available Crash Tests

- `SegmentationFault` - null pointer dereference
- `DivideByZero` - division by zero
- `Abort` - program abort
- `RaiseSigfpe`, `RaiseSigill`, `RaiseSigterm`, `RaiseSigint` - a signal raised with `raise()`
- `StackOverflow` - stack overflow
- `OutOfBounds` - out-of-bounds access
- `StreamRedirection` - crashes with redirected streams
- `ShortSourceFile`, `MissingSourceFile` - crash with a source file that is too short or doesn't exist, so the
  stack trace has no snippet
- `JoinedSourcePath` - crash with a broken source path.\
  With the std::stacktrace backend on Linux, testcoe repairs it and prints the snippet
- `HeapCorruption` - writes past a heap block while a second thread is running.\
  On Linux the crash report can hang, and testcoe ends the process after 30 seconds
- `AbortDeathTest` - Regression test for gtest's `EXPECT_DEATH` under testcoe (never skipped, only runs with
  `--run-death-test`)
- `ExitDeathTest` - Same check with gtest's threadsafe death test style, where the child ends with `exit()`
  (only runs with `--run-exit-death-test`)

`StackOverflow`, `OutOfBounds` and `StreamRedirection` skip themselves with `GTEST_SKIP()` and have no flag yet.

## Death Test Regression Check

Unlike the crash tests above, `AbortDeathTest` doesn't crash the whole binary.\
It uses gtest's
`EXPECT_DEATH` to assert a child process aborts as expected, and must pass cleanly:

```bash
./crash_example --run-death-test
```

Guards against a signal-handler/death-test collision on Windows: testcoe must not intercept the
child's abort before gtest's own death-test protocol can observe it.

## Running a Test Without a Flag

To run `StackOverflow`, `OutOfBounds` or `StreamRedirection`:
1. Remove the `GTEST_SKIP()` line in the test in `crash_tests.cpp`
2. Call `testcoe::run_test("CrashTests", "<Name>")` from `main.cpp`

## Key Points

1. When a crash occurs, testcoe shows the signal type and a stack trace
2. testcoe restores `std::cout` and `std::cerr` even when a crash occurs with redirected streams.\
   What the crashing test wrote with `printf` stays hidden
3. Trace detail depends on the platform backend:
   - File:line and source snippets with the std::stacktrace backend
   - Function names and addresses with the `<execinfo.h>` fallback (macOS, Clang with libc++)
