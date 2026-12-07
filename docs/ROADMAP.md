# testcoe Roadmap

## Version History

### [v0.3.0 - Skipped Tests](https://github.com/nircoe/testcoe/releases/tag/v0.3.0)
- Skipped tests get their own status, grid letter and summary section instead of showing as failed
- `TESTCOE_SKIPPED_AS_FAILED` env var to fail the run on any skip
- Linking `testcoe` raises your target to C++23
- Breaking: names are now snake_case (e.g. `isInitialized()` is now `is_initialized()`)
- Require CMake 3.22
- Fix standalone example builds failing on duplicate targets

### [v0.2.0 - std::stacktrace](https://github.com/nircoe/testcoe/releases/tag/v0.2.0)

### [v0.1.2 - MSVC Cache Compatibility](https://github.com/nircoe/testcoe/releases/tag/v0.1.2)

### [v0.1.1 - CMake 4 Compatibility](https://github.com/nircoe/testcoe/releases/tag/v0.1.1)

### [v0.1.0 - Initial Release](https://github.com/nircoe/testcoe/releases/tag/v0.1.0)

## Future Plans

- Customizable grid layout and colors
- JSON/XML test report generation
- Test execution time tracking and reporting

## Feature Requests

Have an idea for testcoe? Please open an issue on GitHub with the "enhancement" label.
And of course, feel free to reach out at nircoe@gmail.com

## Versioning

testcoe follows [Semantic Versioning](https://semver.org/):
- MAJOR version for incompatible API changes
- MINOR version for backwards-compatible functionality additions
- PATCH version for backwards-compatible bug fixes