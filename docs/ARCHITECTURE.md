# testcoe Architecture

testcoe hooks [Google Test](https://github.com/google/googletest)'s events to draw a test grid, and reports crashes
with a stack trace.\
The API and when a run fails are described in [`include/testcoe.hpp`](../include/testcoe.hpp).

## Public API (`src/testcoe.cpp`)

`init()` applies the `TESTCOE_*` variables, initializes Google Test, installs the grid listener and registers the signal
handlers.\
A variable changes a flag only while the flag holds what Google Test set from its own environment variables, so a value
set in code stays.\
The command line is parsed after, so it wins.\
`init(argc, argv)` also makes `threadsafe` the default death test style.\
In a death test child it skips the listener and the signal handlers.\
On Windows, `init()` without arguments reads the child's filter and death test flag from the command line.\
There, `run()` with a filter leaves Google Test's own filter in place, and `run_main()` accepts the `--gtest_*` flags
that Google Test starts the child with.

## Default main() (`src/testcoe/main.cpp`)

It builds into its own `testcoe_main` library, and everything else into `testcoe_core`.\
`testcoe` is an interface target that links `testcoe_main`, which links `testcoe_core`.\
That puts `main()` after a project's libraries on the link line, so a `main()` of theirs is used.\
Keep `main.cpp` alone in that library.

## CTest Discovery (`cmake/discover_tests.cmake`, `cmake/discover_tests_script.cmake`)

`testcoe_discover_tests(<target>)` needs testcoe's `main()` or `run_main()` in the target.\
`ctest` finds the tests from the build directory where testing is enabled.

- After each link, the script runs the target with `--list` and writes one `add_test()` per name, run with `--test=`
- A cross-compiling emulator (e.g. Node on web) runs both the `--list` call and the tests
- The build fails if `--list` fails, times out or prints no test name
- A name that `--test=` refuses (`:`, `*`, `?` or `-` from a typed test name generator) fails in `ctest`
- `DISABLED_` tests are marked disabled, and tests that skip (or a global environment that does) are reported as
  skipped
- With `TESTCOE_SKIPPED_AS_FAILED` set, a skipped test fails
- Before the target is built, and with a multi-config generator (e.g. Visual Studio) without `ctest -C <config>`,
  CTest has one `<target>_NOT_BUILT` test

## Grid Listener (`src/testcoe/grid_listener.cpp`)

- Tracks each test that will run (filtered, disabled and other-shard tests are left out)
- Redraws the grid as tests start and end on interactive terminals.\
  When output is piped or redirected (e.g. CI logs), draws it only once, in the final summary
- Shows the execution time in the summary, with failure output and skip messages in their own sections
- A failure outside any test is listed under the suite or `Global environment`
- A test that fails and then skips counts as failed
- If a global environment skips and no test runs, every test counts as skipped
- Hides stdout from the start of the run until the summary, and shows it only to draw the grid.\
  It points the file descriptor at the null device and swaps the `std::cout` buffer, which still hides `std::cout`
  if the redirect fails
- Swaps the `std::cerr` buffer for the whole run

## Signal Handler (`src/testcoe/signal_handler.cpp`)

On a crash it restores the `std::cout` and `std::cerr` buffers and prints the report to `std::cerr`.\
The stdout file descriptor stays on the null device, so hidden output never follows the report.

- Linux and macOS: `sigaction` handlers (SIGSEGV, SIGABRT, SIGFPE, SIGILL, SIGTERM, SIGINT) read the faulting PC from
  `ucontext`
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

## Stack Traces (`src/testcoe/stack_trace.cpp`)

When the fault address is known, the trace starts at the faulting frame and testcoe's own handler frames are dropped.\
A warm-up capture in `init()` sets up the backend before any crash.\
Each frame is one line, `#N 0xADDR in <function> at <file>:<line> [<object>]`, with empty fields dropped.

A link probe at CMake configure time (`cmake/stacktrace.cmake`) picks the backend and logs
`[testcoe] Stack trace backend: <name>`.\
The cache variable `TESTCOE_STACKTRACE_BACKEND` (`std`, `execinfo`, `none`) overrides it.

| Backend | Chosen when | Output |
|---------|-------------|--------|
| `std` | `std::stacktrace` links (GCC 13+ with `stdc++exp` or `stdc++_libbacktrace`, MSVC) | function, file:line, and a source snippet (+-2 lines around the crash line) on the first frame with a readable source file |
| `execinfo` | the std probe fails, but a `backtrace` + `dladdr` link probe passes (non-Windows, e.g. macOS or Linux Clang with libc++) | addresses, object, function names via `dladdr` |
| `none` | both probes fail | on Windows, addresses and module via `CaptureStackBackTrace`. Elsewhere, "stack trace unavailable" |

With `std`, libbacktrace can return `<build dir>//<absolute path>` for Clang builds.\
testcoe takes the absolute part when only that file opens.

## Terminal (`src/testcoe/utils/terminal.cpp`)

ANSI color detection, screen clearing and hiding stdout.\
On web, `is_interactive()` asks Node, so the grid updates live only under Node in a terminal.
