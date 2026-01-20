# Miniflux API C++ Library

A modern C++23 library for interacting with the Miniflux API.

## Features

- 🚀 Modern C++23 standards
- ⚡ Parallel request execution for improved performance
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
brew install llvm cmake google-benchmark gcovr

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

### Platform Notes (macOS vs Linux)

**macOS (Apple):** The project defaults to Homebrew Clang as configured in CMake. After installing LLVM, configure and build normally:

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

**Linux:** You can use GCC by enabling the Linux compiler option:

```bash
mkdir build && cd build
cmake -DUSE_GCC_ON_LINUX=ON ..
cmake --build .
```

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

- **84.0% line coverage** ((509 out of 606) executable lines)
- **83,1% function coverage** (74 out of 89) ✅
- **44,7% branch coverage** ((1240 out of 2771) branches)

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

## Sanitizers

Sanitizers are runtime analysis tools that detect bugs like memory leaks, data races, undefined behavior, and memory corruption. They help catch issues during development before they reach production.

### Available Sanitizers

| Sanitizer | Option | Detects | Overhead |
| --------- | ------ | ------- | -------- |
| AddressSanitizer | `ENABLE_ASAN` | Memory leaks, buffer overflows, use-after-free | ~2x |
| ThreadSanitizer | `ENABLE_TSAN` | Data races, deadlocks | 5-15x |
| UndefinedBehaviorSanitizer | `ENABLE_UBSAN` | Undefined behavior, integer overflow | Minimal |
| MemorySanitizer | `ENABLE_MSAN` | Uninitialized memory reads | 3x (requires recompiled deps) |

### Building with Sanitizers

```bash
# AddressSanitizer (recommended for everyday testing)
cmake -B build -DENABLE_ASAN=ON
cmake --build build

# ThreadSanitizer (for parallel_example and threading bugs)
cmake -B build_tsan -DENABLE_TSAN=ON
cmake --build build_tsan

# UndefinedBehaviorSanitizer (minimal overhead)
cmake -B build -DENABLE_UBSAN=ON
cmake --build build

# Combine multiple sanitizers (ASan + UBSan is a common combo)
cmake -B build -DENABLE_ASAN=ON -DENABLE_UBSAN=ON
cmake --build build
```

### Running Tests and Examples with Sanitizers

```bash
# Run tests with AddressSanitizer
cd build
./tests/miniflux_tests

# Run examples to test with real network I/O
./basic_example
./parallel_example
```

If sanitizers detect issues, they will print detailed error reports with stack traces directly to the terminal.

### Logging Sanitizer Output

To save sanitizer output to files:

```bash
# Method 1: Redirect all output to file
cd build
./basic_example 2>&1 | tee sanitizer_output.log

# Method 2: Use environment variables for structured logs
export ASAN_OPTIONS="log_path=./logs/asan:print_summary=1"
mkdir -p logs
./basic_example

# For ThreadSanitizer
export TSAN_OPTIONS="log_path=./logs/tsan:second_deadlock_stack=1"
./parallel_example

# More verbose output
export ASAN_OPTIONS="log_path=./logs/asan:verbosity=1:print_stats=1"
```

### Recommended Testing Strategy

1. **Daily Development**: Use AddressSanitizer + UndefinedBehaviorSanitizer

   ```bash
   cmake -B build -DENABLE_ASAN=ON -DENABLE_UBSAN=ON
   cmake --build build
   cd build && ./tests/miniflux_tests
   ```

2. **Threading Tests**: Use ThreadSanitizer on parallel code

   ```bash
   cmake -B build_tsan -DENABLE_TSAN=ON
   cmake --build build_tsan
   cd build_tsan && ./parallel_example
   ```

3. **CI/CD Pipeline**: Run all sanitizers in separate build configurations

   ```bash
   # In your CI script
   cmake -B build_asan -DENABLE_ASAN=ON -DENABLE_UBSAN=ON
   cmake --build build_asan
   cd build_asan && ctest --output-on-failure
   ```

**Note:** MemorySanitizer (`ENABLE_MSAN`) requires all dependencies (OpenSSL, Boost, GoogleTest) to be compiled with MSan, which is impractical for most projects. Use AddressSanitizer instead for memory issue detection.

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
Running all benchmarks...
Unable to determine clock rate from sysctl: hw.cpufrequency: No such file or directory
This does not affect benchmark measurements, only the metadata output.
***WARNING*** Failed to set thread affinity. Estimated CPU frequency may be incorrect.
2026-01-02T18:24:56+01:00
Running ./miniflux_benchmarks
Run on (10 X 24 MHz CPU s)
CPU Caches:
  L1 Data 64 KiB
  L1 Instruction 128 KiB
  L2 Unified 4096 KiB (x10)
Load Average: 6.26, 4.09, 3.90
---------------------------------------------------------------------------
Benchmark                                 Time             CPU   Iterations
---------------------------------------------------------------------------
BM_HealthCheck                         3692 ms         6.70 ms            1
BM_GetCategories                        103 ms         4.35 ms          100
BM_GetFeeds                             125 ms         6.75 ms           98
BM_GetFeedCounters                      101 ms         3.81 ms          100
BM_GetCurrentUser                      95.4 ms         4.02 ms          100
BM_GetFeedEntriesVaryingSize/10         119 ms         5.44 ms          124
BM_GetFeedEntriesVaryingSize/50         156 ms         8.69 ms           71
BM_GetFeedEntriesVaryingSize/100        177 ms         14.0 ms           50
BM_GetFeedEntriesVaryingSize/200        196 ms         16.9 ms           42
BM_GetCategoryFeeds                     125 ms         5.47 ms          135
BM_SequentialRequests                   327 ms         15.8 ms           10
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

### Basic Example

The project includes an interactive terminal client that demonstrates the API's capabilities. To use it:

1. **Build the example:**

   ```bash
   cd build
   make basic_example
   ```

2. **Configure your Miniflux server:**

   **Option 1 - Create a config.json file:**

   ```json
   {
     "server": {
       "url": "https://your-miniflux-server.com",
       "api_key": "your-api-key-here"
      },
      "preferences": {
        "refresh_interval": 300,
        "max_concurrent_requests": 5
      }
   }
   ```

   Place this file in the same directory where you'll run the example.

   **Option 2 - Use environment variables:**

   ```bash
   export MINIFLUX_URL="https://your-server.com"
   export MINIFLUX_API_KEY="your-api-key"
   ```

3. **Run the example:**

   ```bash
   ./basic_example
   ```

The basic example ([examples/basic_example.cpp](examples/basic_example.cpp)) provides:

- Configuration loading from file or environment variables
- Authentication verification
- Interactive terminal UI powered by [`UIManager`](examples/include/ui_manager.hpp)
- Real-time feed browsing and entry management

![tui_example](./images/tui_example.jpg)

#### Keyboard Shortcuts

The interactive terminal UI supports the following keyboard shortcuts:

| Key | Action |
| --- | ------ |
| `Tab` | Switch between panes (Categories → Feeds → Entries → Entry Detail) |
| `↑` / `↓` | Navigate up/down in current pane |
| `Enter` | Load entries for selected feed |
| `Space` | Mark current entry as read |
| `r` / `R` | Refresh all data |
| `s` / `S` | Toggle star/bookmark on current entry |
| `a` / `A` | Mark all entries as read |
| `Page Up` | Scroll up in entry detail (10 lines) |
| `Page Down` | Scroll down in entry detail (10 lines) |
| `Home` | Jump to top of entry detail |
| `q` / `Q` | Quit the application |

**Note:** If you encounter SSL certificate issues with self-hosted instances, you can disable SSL verification by uncommenting the relevant line in [basic_example.cpp](examples/basic_example.cpp):

```cpp
client->disableSSLVerification();
```

### API Usage in Your Code

```cpp
#include "miniflux_client.hpp"
#include <iostream>

int main() {
    miniflux::MinifluxClient client("https://miniflux.example.com", "your-api-token");
    

    std::cout << "Authenticated: " << (client.isAuthenticated() ? "Yes" : "No") << '\n';
    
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

Miniflux API C++ Library is distributed under the terms of the Apache License 2.0. See [LICENSE](LICENSE) for the full text.

## Version

0.2.0

## Contributing

[Add contribution guidelines here]
