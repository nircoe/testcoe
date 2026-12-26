# testcoe API Misuse Example

Calls the testcoe API the wrong way and prints how each call is rejected.\
It registers no tests.

## Files

- `main.cpp` - Calls the API before `init()`, with null or empty arguments, and with nothing registered

## How to Build

```bash
# Build using CMake
mkdir -p build
cd build
cmake ..
cmake --build .
```

## How to Run

Run this from the `build` folder above.\
In a repo root build the binary is `./examples/api/api_example`.

```bash
./api_example
```

## What It Shows

- `run()`, `run(filter)`, `run_suite()` and `run_test()` print `Error: <reason>` and return 1 before `init()`
- `init()` with a null `argc` or `argv` prints the reason and leaves testcoe uninitialized
- A second `init()` is ignored
- `run_main()` prints the reason and returns 1 on a null `argv`, or after `init()`
- `run(filter)`, `run_suite()` and `run_test()` print the reason and return 1 on an empty filter or name
- A run with no tests prints `No tests to run` and exits non-zero
