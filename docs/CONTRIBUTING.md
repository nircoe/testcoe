# Contributing to testcoe

## Build and Test

You need CMake 3.22+ and a C++23 compiler.

```bash
cmake -B build -DTESTCOE_BUILD_EXAMPLES=ON -DTESTCOE_BUILD_TESTS=ON
cmake --build build
./build/tests/testcoe_tests
```

With MSVC the binary is `build/tests/Debug/testcoe_tests.exe`.\
The tests run the example binaries as subprocesses, so tests require examples ON.

## Coverage

The Linux coverage job (GCC Debug) fails below these floors for `src/` and `include/`: lines 95%, functions 97%,
branches 89%.\
Raise a floor when coverage improves.\
Check that the lines you add or change are covered by your tests, or say why not in the PR.

Some paths can't be reached by running an example, such as a failed symbol lookup in a crash report.\
For those, `src/testcoe/test_hooks.hpp` reads the env var `TESTCOE_TEST_HOOK` (`name` or `name=value`).\
It is compiled in only when `TESTCOE_BUILD_TESTS` is ON.\
Current hooks: `elapsed_seconds=<n>`, `dladdr_fail` and `crash_timeout=<n>`.

## Code Style

- Keep lines under 120 characters
- `.clang-format` holds the formatting rules, and CI checks them.\
  `git clang-format` formats your changed lines

## Tests

- A new feature gets an example that shows it and an integration test that runs that example
- Each CI job pins its stack trace backend with `-DTESTCOE_STACKTRACE_BACKEND=...` (`std` on GCC, MinGW and MSVC,
  `execinfo` on Linux Clang and macOS), so a failed probe fails the configure step.\
  When you add a CI job, set its backend too

## Pull Requests

PRs are squash-merged, with the PR title and description as the commit message.\
The title is `[Subject]: <title>` and the description is bullet points of the major changes.\
Update the docs in the same PR.
