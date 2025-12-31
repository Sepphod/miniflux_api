# Miniflux API C++ Library

A modern C++23 library for interacting with the Miniflux API.

## Features

- 🚀 Modern C++23 standards
- 🔧 CMake build system with flexible options
- 🎨 clang-format for code formatting
- ✅ clang-tidy for static analysis
- 🧪 Comprehensive unit tests with Google Test
- 📊 Performance benchmarking with Google Benchmark
- 📈 Code coverage reporting with gcovr
- 🔒 HTTPS/TLS support with OpenSSL
- 📦 Built with Clang from Homebrew

## Prerequisites

On macOS, install the required tools using Homebrew:

```bash
# Install LLVM (includes clang, clang-format, clang-tidy)
brew install llvm cmake

# Add LLVM to your PATH (add to ~/.zshrc for persistence)
export PATH="/opt/homebrew/opt/llvm/bin:$PATH"
```

## CMake Build Options

The project supports several build options that can be enabled/disabled:

| Option | Default | Description |
| ------ | ------- | ----------- |
| `BUILD_EXAMPLES` | `ON` | Build example programs |
| `BUILD_TESTS` | `ON` | Build unit tests (Google Test) |
| `ENABLE_COVERAGE` | `OFF` | Enable code coverage reporting |
| `ENABLE_BENCHMARKING` | `OFF` | Build performance benchmarks (Google Benchmark) |
| `ENABLE_CLANG_TIDY` | `OFF` | Enable clang-tidy static analysis |

**Example usage:**

```bash
cmake -DENABLE_BENCHMARKING=ON -DENABLE_CLANG_TIDY=ON -DCMAKE_BUILD_TYPE=Release ..
```

## Building

### Standard Build

```bash
# Create build directory
mkdir build && cd build

# Configure with CMake
cmake ..

# Build the library
cmake --build .

# Run the example
./basic_example
```

### Build with clang-tidy Analysis

```bash
mkdir build && cd build
cmake -DENABLE_CLANG_TIDY=ON ..
cmake --build .
```

### Build without Examples

```bash
mkdir build && cd build
cmake -DBUILD_EXAMPLES=OFF ..
cmake --build .
```

## Testing

### Running Unit Tests

The project includes comprehensive unit tests using Google Test:

```bash
# Build with tests (enabled by default)
mkdir build && cd build
cmake ..
cmake --build .

# Run all tests
ctest

# Or use the test executable directly
./tests/miniflux_tests

# Run tests with verbose output
ctest --output-on-failure

# Run specific tests by name
./tests/miniflux_tests --gtest_filter=ConfigManagerTest.*
```

### Build without Tests

```bash
mkdir build && cd build
cmake -DBUILD_TESTS=OFF ..
cmake --build .
```

### Code Coverage

Generate code coverage reports to see which lines are tested:

```bash
# 1. Install gcovr (one-time setup)
brew install gcovr

# 2. Configure with coverage enabled
mkdir build && cd build
cmake -DENABLE_COVERAGE=ON -DCMAKE_BUILD_TYPE=Debug ..
cmake --build .

# 3. Run tests and generate HTML coverage report
make coverage

# 4. Open the report in your browser
open coverage/index.html

# Alternative: Generate text summary only
make coverage-text
```

The coverage report will show:

- **Line coverage**: Percentage of code lines executed by tests
- **Function coverage**: Percentage of functions called by tests
- **Branch coverage**: Percentage of conditional branches tested

Coverage reports are filtered to show only project source code (`src/` and `include/`), excluding tests and dependencies.

### Current Coverage Status

As of the latest test run, the `miniflux_client.cpp` implementation has:

- **85.0% line coverage** (398/468 executable lines)
- **100.0% function coverage** (30/30 functions) ✅
- **43.3% branch coverage** (1046/2416 branches)

#### Coverage Highlights

🎉 **All functions are now covered by tests!** The test suite includes:

- **105 test cases** covering HTTP and HTTPS connections
- **Mock server testing** for controlled API response testing
- **HTTPS testing** with self-signed certificates and SSL/TLS validation
- **Error handling tests** for various HTTP status codes (401, 404, 500, 503)
- **Edge case coverage** including empty responses, large payloads, and malformed data

#### Remaining Improvement Opportunities

While function coverage is complete, there are still opportunities to improve line and branch coverage:

- **Error paths**: Some error handling branches (SSL errors, connection timeouts) are not fully tested
- **Edge cases**: Additional tests for unusual input combinations and boundary conditions
- **Exception paths**: Some error recovery code paths remain untested

The current coverage provides a solid foundation with all critical functionality tested through both unit tests and integration tests with a mock server.

## Performance Benchmarking

Measure the runtime performance of API requests using Google Benchmark:

```bash
# 1. Configure with benchmarking enabled
mkdir build && cd build
cmake -DENABLE_BENCHMARKING=ON ..
cmake --build .

# 2. Run all benchmarks
./benchmarks/miniflux_benchmarks

# Or use the convenience script
../benchmarks/run_benchmarks.sh

# 3. Run specific benchmarks
./benchmarks/miniflux_benchmarks --benchmark_filter=BM_GetFeeds

# 4. Run with more repetitions for accuracy
./benchmarks/miniflux_benchmarks --benchmark_repetitions=10

# 5. Export results to JSON
./benchmarks/miniflux_benchmarks --benchmark_out=results.json --benchmark_out_format=json
```

**Available benchmarks:**

- `BM_HealthCheck` - Health check endpoint (fastest)
- `BM_GetCategories` - Fetch all categories
- `BM_GetFeeds` - Fetch all feeds
- `BM_GetFeedCounters` - Fetch read/unread counters
- `BM_GetCurrentUser` - Fetch current user info
- `BM_GetFeedEntriesVaryingSize` - Feed entries with varying limits (10, 50, 100, 200)
- `BM_GetCategoryFeeds` - Fetch feeds for a specific category
- `BM_SequentialRequests` - Typical workflow with multiple requests

**💡 Tip:** For accurate production measurements, build in Release mode:

```bash
cmake -DENABLE_BENCHMARKING=ON -DCMAKE_BUILD_TYPE=Release ..
```

See [benchmarks/README.md](benchmarks/README.md) for detailed documentation.

### Current benchmarks

```bash
➜ ~/projects/miniflux_api/benchmarks git:(runtime_measurement) ✗ ./run_benchmarks.sh
Running all benchmarks...
Unable to determine clock rate from sysctl: hw.cpufrequency: No such file or directory
This does not affect benchmark measurements, only the metadata output.
***WARNING*** Failed to set thread affinity. Estimated CPU frequency may be incorrect.
2025-12-31T09:24:59+01:00
Running ./miniflux_benchmarks
Run on (10 X 23.9997 MHz CPU s)
CPU Caches:
  L1 Data 64 KiB
  L1 Instruction 128 KiB
  L2 Unified 4096 KiB (x10)
Load Average: 4.41, 3.96, 3.90
***WARNING*** Library was built as DEBUG. Timings may be affected.
---------------------------------------------------------------------------
Benchmark                                 Time             CPU   Iterations
---------------------------------------------------------------------------
BM_HealthCheck                         3691 ms         5.64 ms            1
BM_GetCategories                       98.4 ms         4.76 ms          100
BM_GetFeeds                             152 ms         26.5 ms           30
BM_GetFeedCounters                      103 ms         6.31 ms          129
BM_GetCurrentUser                      97.1 ms         5.45 ms          111
BM_GetFeedEntriesVaryingSize/10         125 ms         10.3 ms           65
BM_GetFeedEntriesVaryingSize/50         181 ms         23.6 ms           31
BM_GetFeedEntriesVaryingSize/100        211 ms         36.9 ms           18
BM_GetFeedEntriesVaryingSize/200        214 ms         43.2 ms           17
BM_GetCategoryFeeds                     135 ms         10.2 ms           74
BM_SequentialRequests                   354 ms         36.1 ms           10
```

## Code Formatting

Format all source files using clang-format:

```bash
# Format a single file
clang-format -i src/miniflux_api.cpp

# Format all C++ files in the project
find . -name "*.cpp" -o -name "*.hpp" | xargs clang-format -i
```

## Running clang-tidy

Run static analysis on the codebase:

```bash
# Run on a specific file
clang-tidy src/miniflux_api.cpp -- -I./include -std=c++23

# Run on all source files (from project root)
find src -name "*.cpp" -exec clang-tidy {} -- -I./include -std=c++23 \;
```

## Project Structure

```bash
miniflux_api/
├── CMakeLists.txt              # Main CMake configuration
├── README.md                   # Project documentation
├── .clang-format               # Code formatting rules
├── .clang-tidy                 # Static analysis rules
├── config/
│   └── config.json             # Example configuration file
├── include/                    # Public headers
│   ├── config_manager.hpp      # Configuration management
│   ├── logger.hpp              # Logging utilities
│   └── miniflux_client.hpp     # Main Miniflux API client
├── src/                        # Implementation files
│   ├── config_manager.cpp      # Configuration implementation
│   └── miniflux_client.cpp     # Client implementation
├── examples/                   # Example programs
│   ├── CMakeLists.txt          # Examples build configuration
│   ├── basic_example.cpp       # Basic usage example
│   ├── ui_manager.cpp          # UI manager example
│   └── include/
│       └── ui_manager.hpp      # UI manager header
├── tests/                      # Unit tests
│   ├── CMakeLists.txt          # Tests build configuration
│   ├── test_config_manager.cpp # Config manager tests
│   ├── test_miniflux_client.cpp # Client tests
│   ├── test_miniflux_client_with_mock.cpp # Mock server tests
│   ├── mock_server.cpp         # Mock HTTP server implementation
│   ├── mock_server.hpp         # Mock server header
│   ├── test_config.json        # Test configuration
│   └── TESTING_STRATEGIES.md   # Testing documentation
├── benchmarks/                 # Performance benchmarks (Google Benchmark)
│   ├── CMakeLists.txt          # Benchmarks build configuration
│   ├── benchmark_requests.cpp  # Benchmark implementations
│   ├── run_benchmarks.sh       # Convenience runner script
│   ├── README.md               # Detailed benchmarking guide
│   └── IMPLEMENTATION.md       # Implementation summary
└── build/                      # Build artifacts (generated)
    ├── lib/                    # Compiled libraries
    ├── bin/                    # Executable binaries
    ├── examples/               # Example executables
    ├── tests/                  # Test executables
    ├── benchmarks/             # Benchmark executables
    │   └── miniflux_benchmarks # Benchmark binary (when enabled)
    └── coverage/               # Coverage reports (when enabled)
```

## Usage

```cpp
#include "miniflux_api/miniflux_api.hpp"
#include <iostream>

int main() {
    miniflux_api::MinifluxApi api("https://miniflux.example.com", "your-api-token");
    

    std::cout << "Authenticated: " << (api.isAuthenticated() ? "Yes" : "No") << '\n';
    
    return 0;
}
```

## Development

### Compiler Configuration

The project is configured to use Clang from Homebrew. The CMakeLists.txt file sets:

- C++23 standard (`-std=c++23`)
- Warning flags: `-Wall -Wextra -Wpedantic`
- Debug flags: `-g -O0`
- Release flags: `-O3`

If CMake doesn't automatically find your Clang installation, you can specify it:

```bash
cmake -DCMAKE_C_COMPILER=/opt/homebrew/opt/llvm/bin/clang \
      -DCMAKE_CXX_COMPILER=/opt/homebrew/opt/llvm/bin/clang++ \
      ..
```

### Code Style

The project uses a clang-format configuration based on LLVM style with:

- 4 spaces indentation
- 100 character line limit
- Left pointer/reference alignment
- Automatic include sorting

## License

[Add your license here]

## Contributing

[Add contribution guidelines here]
