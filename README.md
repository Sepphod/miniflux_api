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
├── CMakeLists.txt          # Main CMake configuration
├── .clang-format           # Code formatting rules
├── .clang-tidy             # Static analysis rules
├── include/
│   └── miniflux_api/
│       └── miniflux_api.hpp    # Public API header
├── src/
│   └── miniflux_api.cpp        # Implementation
└── examples/
    ├── CMakeLists.txt
    └── basic_example.cpp       # Example usage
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
