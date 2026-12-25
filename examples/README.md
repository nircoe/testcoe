# testcoe Examples

Examples demonstrating testcoe usage:

- `api/` - Calling the API the wrong way
- `basic/` - Grid visualization with multiple test files
- `crash/` - Crash handling and stack traces
- `default_main/` - Tests with no `main.cpp`
- `filter/` - Running specific tests or suites

## Quick Start

From the repo root:

```bash
mkdir build && cd build
cmake -DTESTCOE_BUILD_EXAMPLES=ON .. && cmake --build .

# Run examples
./examples/basic/basic_example
./examples/crash/crash_example
./examples/default_main/default_main_example --help
./examples/filter/filter_example --help
```

See each example's README for more details.
