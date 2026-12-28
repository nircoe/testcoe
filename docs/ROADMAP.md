# testcoe Roadmap

## Version History

### [v0.4.0 - Default main()](https://github.com/nircoe/testcoe/releases/tag/v0.4.0)
- Breaking: linking `testcoe` now gives you its own `main()` in place of the one from `gtest_main`, which refuses
  `--gtest_*` flags
- Breaking: wrong API calls print the reason and return 1 instead of throwing
- Breaking: a run that selects no tests now fails
- Breaking: `testcoe` is now an interface target and the library file is `testcoe_core`
- Breaking: the CMake install rules are removed
- Breaking: `<testcoe/terminal_utils.hpp>` is now `<testcoe/utils/terminal.hpp>`
- `--help`, `--list`, `--suite=`, `--test=` and `--repeat=` flags, `run_main()` and `TESTCOE_DESCRIBE_SUITE`
- `testcoe_discover_tests()` adds each test to CTest
- `printf` and `std::print` output from tests stays out of the grid
- The grid shows only the tests that will run
- Fix the crash on `--gtest_repeat`
- Suite and global setup or teardown failures are listed and fail the run
- A crash report on Linux and macOS ends after 30 seconds instead of hanging
- Fix the missing source snippet in some Clang builds
- On web outside a terminal, the grid prints once

### [v0.3.0 - Skipped Tests](https://github.com/nircoe/testcoe/releases/tag/v0.3.0)

### [v0.2.0 - std::stacktrace](https://github.com/nircoe/testcoe/releases/tag/v0.2.0)

### [v0.1.2 - MSVC Cache Compatibility](https://github.com/nircoe/testcoe/releases/tag/v0.1.2)

### [v0.1.1 - CMake 4 Compatibility](https://github.com/nircoe/testcoe/releases/tag/v0.1.1)

### [v0.1.0 - Initial Release](https://github.com/nircoe/testcoe/releases/tag/v0.1.0)

## Future Plans

- Customizable grid layout and colors
- JSON/XML test report generation
- Test execution time tracking and reporting

## Feature Requests

Have an idea for testcoe?\
Please open an issue on GitHub with the "enhancement" label, or email games@nircoe.com.

## Versioning

testcoe follows [Semantic Versioning](https://semver.org/):
- MAJOR version for incompatible API changes
- MINOR version for backwards-compatible functionality additions
- PATCH version for backwards-compatible bug fixes
