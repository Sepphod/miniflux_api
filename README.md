# Miniflux API C++ Library

A modern C++23 library for interacting with the Miniflux API.

## Features

- 🚀 Modern C++23 standards
- 🔧 CMake build system
- 🎨 clang-format for code formatting
- ✅ clang-tidy for static analysis
- 📦 Built with Clang from Homebrew

## Prerequisites

On macOS, install the required tools using Homebrew:

```bash
# Install LLVM (includes clang, clang-format, clang-tidy)
brew install llvm cmake

# Add LLVM to your PATH (add to ~/.zshrc for persistence)
export PATH="/opt/homebrew/opt/llvm/bin:$PATH"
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
- **57.6% line coverage** (268/480 executable lines)
- **88.5% function coverage** (23/26 functions)
- **29.9% branch coverage** (684/2284 branches)

#### Functions Without Test Coverage (0% coverage)

The following functions are not covered by any tests:

1. **`executeHttpsRequest`** (line 230)
   - Handles HTTPS requests with SSL/TLS encryption
   - Current tests only use HTTP, not HTTPS connections

2. **`parseFeed`** (line 652)
   - Parses JSON data to create Feed objects
   - Not reached because tests don't call methods returning Feed structures

3. **`parseEntry`** (line 791)
   - Parses JSON data to create Entry objects
   - Not reached because tests don't call methods returning Entry structures

#### Functions With Low Coverage (<20% block coverage)

These functions have tests but most code paths remain untested:

- **`healthCheck`** (9% coverage) - Health check endpoint; error paths untested
- **`getFeedCounters`** (10% coverage) - Feed counter retrieval; error handling untested
- **`getFeedEntries`** (10% coverage) - Entry fetching with filters; most parameters untested
- **`getFeeds`** (17% coverage) - Feed list retrieval; error scenarios untested
- **`getCategoryFeeds`** (17% coverage) - Category feed fetching; error paths untested

These gaps represent opportunities for improving test coverage by adding tests for HTTPS connections, JSON parsing paths, and error handling scenarios.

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

```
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
└── build/                      # Build artifacts (generated)
    ├── lib/                    # Compiled libraries
    ├── bin/                    # Executable binaries
    ├── tests/                  # Test executables
    └── coverage/               # Coverage reports (if enabled)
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
