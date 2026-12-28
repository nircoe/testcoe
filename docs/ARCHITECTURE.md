# testcoe Architecture

## Overview

testcoe hooks Google Test's events to draw a test grid, and reports crashes with a stack trace.\
It builds as static libraries: link the `testcoe` target.\
It provides a `main()`, and `<testcoe.hpp>` declares the API.

## Component Architecture

<div align="center"><table><tr><td align="left">

```
                ┌─────────────────────────────────────┐
                │           Test Application          │
                │         (Your Google Tests)         │
                └──────────────────┬──────────────────┘
                                   │
                ┌──────────────────▼──────────────────┐
                │               testcoe               │
                │        (Main Interface & API)       │
                └──────────────────┬──────────────────┘
                                   │
           ┌───────────────────────│───────────────────────┐
           │                       │                       │
┌──────────▼──────────┐   ┌────────▼────────┐   ┌──────────▼──────────┐
│  grid_test_listener │   │  signal_handler │   │       terminal      │
│    (Visual Grid)    │   │    (Crashes)    │   │       (Output)      │
└─────────────────────┘   └────────┬────────┘   └─────────────────────┘
                                   │
                         ┌─────────▼─────────┐
                         │    stack_trace    │
                         │     (internal)    │
                         └───────────────────┘
```

</td></tr></table></div>

## Core Components

### testcoe (`include/testcoe.hpp`, `src/testcoe.cpp`)

The public API.

- `init()` initializes Google Test and installs the custom listener
- `run()` executes all tests, `run_suite()` and `run_test()` a single suite or test
- `run_main()` handles `--help`, `--list`, `--suite=`, `--test=` and `--repeat=`, then calls `init()` and `run()`
- `run_main()` rejects `--gtest_*` flags, except in a death test child, which Google Test starts with them
- On a bad argument, a null `argv` or an earlier `init()`, `run_main()` prints the reason and returns 1
- In a death test child, `run()` with a filter leaves Google Test's own filter in place
- `describe_suite()` (behind `TESTCOE_DESCRIBE_SUITE`) stores the suite descriptions that `--help` prints
- All run functions return 1 if no test was selected (a shard with no tests counts as none selected), or if any
  test or a global environment skipped and `TESTCOE_SKIPPED_AS_FAILED` is set
- `run()`, `run_suite()` and `run_test()` print the reason and return 1 before `init()` or on an empty filter or name
- `init()` with a null `argc` or `argv` prints the reason and does nothing

### Default main() (`src/testcoe/main.cpp`)

Returns `testcoe::run_main(argc, argv)`.\
It builds into its own `testcoe_main` library, and everything else into `testcoe_core`.\
`testcoe` is an interface target that links `testcoe_main`, which links `testcoe_core`.\
That puts `main()` after a project's libraries on the link line, so a `main()` of theirs (or `gmock_main`) is used.\
Keep `main.cpp` alone in that library.

### CTest discovery (`cmake/discover_tests.cmake`, `cmake/discover_tests_script.cmake`)

`testcoe_discover_tests(<target>)` adds each test of the target to CTest.\
The target needs testcoe's `main()` or `run_main()`, and the call goes in the directory that defines it.\
`ctest` finds the tests from the directory where testing is enabled.

- After each link, the script runs the target with `--list` and writes one `add_test()` per name, run with `--test=`
- A cross-compiling emulator (e.g. Node on web) runs both the `--list` call and the tests
- The build fails if `--list` fails, times out or prints no test name
- A name that `--test=` refuses (`:`, `*`, `?` or `-` from a typed test name generator) fails in `ctest`
- `DISABLED_` tests are marked disabled, and tests that skip (or a global environment that does) are reported as
  skipped
- With `TESTCOE_SKIPPED_AS_FAILED` set, a skipped test fails
- Before the target is built, and with a multi-config generator without `ctest -C`, CTest has one
  `<target>_NOT_BUILT` test

### grid_test_listener (`include/testcoe/grid_listener.hpp`, `src/testcoe/grid_listener.cpp`)

A Google Test event listener that draws the grid.

- Tracks the state of each test that will run (filtered, disabled and other-shard tests are left out)
- Redraws the grid in real time on interactive terminals
- When output is piped or redirected (e.g. CI logs), draws it only once, in the final summary
- Collects failure output and skip messages, each shown in its own summary section
- Hides stdout from the start of the run until the summary, and shows it only to draw the grid.\
  It redirects the file descriptor to the null device and swaps the `std::cout` buffer, which still hides
  `std::cout` if the redirect fails
- Swaps the `std::cerr` buffer for the whole run, `stderr` writes such as `fprintf` stay visible
- Shows execution time

### signal_handler (`include/testcoe/signal_handler.hpp`, `src/testcoe/signal_handler.cpp`)

Catches crashes and prints a stack trace, using the stack_trace module below.

- Linux and macOS: `sigaction` handlers (SIGSEGV, SIGABRT, etc.) read the faulting PC from `ucontext`
- Linux and macOS: the handler first starts a 30 second `alarm()`, so a report that hangs still ends the process
  (a crash inside `malloc` leaves the heap lock held).\
  The 30 seconds cover the report and the cleanup that `exit()` runs after it.\
  It drops the program's own `SIGALRM` handler and unblocks the signal.\
  Code that still runs, including that cleanup, can cancel the limit with `alarm()` or `SIGALRM`.\
  On Linux, a `timer_create()` timer of the program that sends `SIGALRM` keeps running, and its next tick ends the
  process during the report
- Windows: `signal()` handlers, which also cover `raise()`
- MSVC registers all six signals this way, and takes the fault address for SIGSEGV/SIGFPE/SIGILL from the CRT
  exception pointers
- MinGW registers only SIGABRT, SIGTERM and SIGINT, its hardware faults go through the SEH filter
  (`windows_exception_handler`), which reads the address from the exception record

### Stack traces (`include/testcoe/stack_trace.hpp`, `src/testcoe/stack_trace.cpp`)

Internal (namespace `testcoe::internal`), captures and formats stack traces on crash.\
Each frame is one plain text line, `#N 0xADDR in <function> at <file>:<line> [<object>]`, with empty fields dropped.

A link probe at CMake configure time (`cmake/stacktrace.cmake`) picks the backend and logs
`[testcoe] Stack trace backend: <name>`.\
The cache variable `TESTCOE_STACKTRACE_BACKEND` (`std`, `execinfo`, `none`) overrides it.

| Backend | Chosen when | Output |
|---------|-------------|--------|
| `std` | GCC 13+, MSVC, anything where `std::stacktrace` links | function, file:line, and a source snippet (+-2 lines around the crash line) on the first frame with a readable source file |
| `execinfo` | the std probe fails, but a `backtrace` + `dladdr` link probe passes (non-Windows, e.g. macOS or Linux Clang with libc++, which have no `<stacktrace>`) | addresses, object, function names via `dladdr`. No file:line or snippets |
| `none` | both probes fail | on Windows, addresses and module via `CaptureStackBackTrace`. On other platforms, just "stack trace unavailable" |

With `std`, libbacktrace can return `<build dir>//<absolute path>` for Clang builds.\
testcoe takes the absolute part when only that file opens.

### terminal (`include/testcoe/utils/terminal.hpp`, `src/testcoe/utils/terminal.cpp`)

Cross-platform terminal operations.

- `is_ansi_enabled()` detects ANSI color support
- `clear()` clears the screen
- `is_interactive()` tells a terminal (TTY) from piped or redirected output.\
  On web it asks Node, so a browser never counts as a terminal
- `hide_stdout()` points the stdout file descriptor at the null device, `show_stdout()` restores it

## Data Flow

1. **Initialization**:
   - The default `main()`, or the user's own, calls `testcoe::run_main()`, which parses the flags and calls `init()`
   - A user's `main()` can call `testcoe::init()` directly
   - Google Test is initialized
   - `grid_test_listener` is installed
   - Signal handlers are registered
   - A one-time warm-up capture runs to initialize stack trace state

2. **Test Execution**:
   - `run_main()` or the user calls `testcoe::run()`
   - Google Test begins execution
   - `grid_test_listener` receives events:
     - `OnTestProgramStart` - Reset counts, build the grid from the tests that will run, hide stdout and redirect
       `std::cerr`, so test output doesn't break it
     - `OnTestIterationStart` - Reset counts, grid and skip messages for a new round, keep failure messages and
       whether any round skipped (`--gtest_repeat`)
     - `OnTestStart` - Mark test as running (redraws the grid only when output is interactive)
     - `OnTestPartResult` - Record failure and skip messages.\
       A failure outside any test (suite or global setup and teardown) is listed under the suite or
       `Global environment` and fails the run.\
       A skip outside any test is listed the same way, and doesn't fail the run
     - `OnTestEnd` - Mark test as passed/failed/skipped (redraws the grid only when output is interactive).\
       A test that fails and then skips counts as failed,
       and so does a test that Google Test skips because its suite or global setup failed
     - `OnTestProgramEnd` - Show final summary.\
       If a global environment skipped and no test ran, every test counts as skipped

3. **Crash Handling**:
   - If a test crashes, signal handler is triggered
   - Stack trace is generated by the stack_trace module
     - The handler passes the fault PC to the stack_trace module, which drops testcoe's own handler frames so the
       trace starts at the faulting frame
   - The `std::cout` and `std::cerr` buffers are restored, the report goes to `std::cerr`
   - The stdout file descriptor stays on the null device, so hidden output never follows the report
   - Detailed crash report is displayed

## Dependencies

### Build-time Dependencies
- [**Google Test**](https://github.com/google/googletest) (v1.16.0) - Test framework (always fetched via FetchContent)

### Platform Dependencies
- **Windows**: DbgEng (auto-linked by the MSVC STL) for the std backend, kernel32 only for the
  none backend.
- **Linux**: libstdc++ backtrace library (`stdc++exp` or `stdc++_libbacktrace`, found by the
  probe) or `<execinfo.h>` fallback (Clang with libc++), plus POSIX signal handling.
- **macOS**: `<execinfo.h>` plus POSIX signal handling.
