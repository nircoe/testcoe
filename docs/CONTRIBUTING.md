# Contributing to testcoe

## Development Setup

### Prerequisites
- CMake 3.22+
- C++23 compatible compiler

### Building from Source

```bash
git clone https://github.com/nircoe/testcoe.git
cd testcoe
mkdir build && cd build
cmake -DTESTCOE_BUILD_EXAMPLES=ON -DTESTCOE_BUILD_TESTS=ON ..
cmake --build .
```

When fetching testcoe from another CMake project, set the same options with
`set(TESTCOE_BUILD_EXAMPLES ON)` / `set(TESTCOE_BUILD_TESTS ON)` before FetchContent_MakeAvailable
(tests require examples ON).

### Running Tests

```bash
# Run the integration tests
./tests/testcoe_tests

# Run examples
./examples/api/api_example
./examples/basic/basic_example
./examples/crash/crash_example
./examples/filter/filter_example
```

## Project Structure

```
testcoe/
├── .clang-format         # Formatting rules
├── cmake/                # CMake helpers
├── docs/                 # Architecture, contributing and roadmap
├── include/              # Public headers
├── src/                  # Implementation files
├── examples/             # Example programs
├── tests/                # Integration tests (they run the example binaries)
└── .github/workflows/    # CI configuration
```

## Continuous Integration

All pull requests are automatically tested on:

- **Windows**: MSVC and MinGW
- **Linux**: GCC and Clang (Clang builds with libc++), plus a GCC coverage job
- **macOS**: Apple Clang

### CI Pipeline Details

The CI runs the following checks:
1. Build the library
2. Build all examples
3. Run the integration tests (they run the example binaries)
4. Check formatting with `clang-format` (Linux job)

### Coverage

The Linux coverage job builds with GCC Debug and `--coverage`, runs `testcoe_tests`, and reports with `gcovr`.
The tests run the example binaries as subprocesses, so their coverage of `src/` counts too.
The report covers `src/` and `include/` only. The job fails below a floor: lines 95%, functions 97%, branches 90%.
The floor sits just under the current numbers. Raise it when coverage goes up.

- The job summary has a per-file table of line, function and branch coverage.
- The full HTML report is one file with per-line detail and opens in the browser.
- On PRs from this repo, a comment shows the totals and links the report. It updates in place on each push.
  PRs from forks and from Dependabot get no comment, their token is read-only.

Check that the lines you add or change are covered by your tests, or say why not in the PR.

Some paths can't be reached by running an example, such as the elapsed-time wording for runs over a minute or a
failed symbol lookup in a crash report. For those, `src/testcoe/test_hooks.hpp` reads the env var
`TESTCOE_TEST_HOOK` (`name` or `name=value`). It is compiled in only when `TESTCOE_BUILD_TESTS` is ON, so
shipped builds ignore it. Current hooks: `elapsed_seconds=<n>` and `dladdr_fail`.

## Making Changes

### Code Style
- Keep lines under 120 characters
- Formatting follows `.clang-format`. CI checks it, and `git clang-format` formats your changed lines
  if you want to check before pushing

### Testing
- The stack trace backend is chosen at configure time (look for `[testcoe] Stack trace backend:`
  in CMake output). Override via `set(TESTCOE_STACKTRACE_BACKEND "execinfo" CACHE STRING "")`
  before fetching, or `-DTESTCOE_STACKTRACE_BACKEND=...` standalone.
- Each CI job pins its backend this way (`std` on GCC, MinGW and MSVC, `execinfo` on Linux Clang and macOS), so a
  failed probe fails the configure step instead of falling back. When you add a CI job, set its backend too.

### Pull Request Process

Open a PR from a feature branch against `main`. CI must pass.

### Commit Messages
- Use prefix for PR title `[Subject]: <PR title>`
- PR description should describe the major changes in bullet-points
- Squashed commit title should be the PR title, and the message should be PR description

## Adding New Features

When adding features:
1. Update the public API in `include/testcoe.hpp` if needed
2. Add implementation in appropriate source file
3. Create example demonstrating the feature
4. Add tests covering the new functionality
5. Update documentation

## Questions?

Email games@nircoe.com

Open an issue on GitHub for bug reports, feature requests or questions.
