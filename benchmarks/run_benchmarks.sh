#!/bin/bash
# Quick benchmark runner script for Miniflux API
# Usage: ./run_benchmarks.sh [options]

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/../build"
BENCHMARK_EXEC="$BUILD_DIR/benchmarks/miniflux_benchmarks"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Check if benchmarks are built
if [ ! -f "$BENCHMARK_EXEC" ]; then
    echo -e "${RED}Error: Benchmarks not found!${NC}"
    echo "Please build with: cmake -DENABLE_BENCHMARKING=ON .. && make miniflux_benchmarks"
    exit 1
fi

# Default to running all benchmarks if no arguments
if [ $# -eq 0 ]; then
    echo -e "${GREEN}Running all benchmarks...${NC}"
    cd "$BUILD_DIR/benchmarks"
    ./miniflux_benchmarks
else
    # Pass all arguments to benchmark executable
    echo -e "${GREEN}Running benchmarks with custom options...${NC}"
    cd "$BUILD_DIR/benchmarks"
    ./miniflux_benchmarks "$@"
fi
