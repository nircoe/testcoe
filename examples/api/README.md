# testcoe API Misuse Example

Calls the testcoe API the wrong way and prints how each call is rejected. It registers no tests.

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

Run this from the `build` folder above. In a repo root build the binary is
`./examples/api/api_example`.

```bash
./api_example
```

## What It Shows

- `run()`, `run(filter)`, `run_suite()` and `run_test()` throw `std::runtime_error` before `init()`
- `init()` with a null `argc` or `argv` throws `std::invalid_argument`
- A second `init()` is ignored
- `run_main()` throws `std::invalid_argument` on a null `argv`, and `std::runtime_error` after `init()`
- `run(filter)`, `run_suite()` and `run_test()` throw `std::invalid_argument` on an empty filter or name
- A run with no tests prints `No tests to run` and exits non-zero
