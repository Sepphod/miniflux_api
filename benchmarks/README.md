# Miniflux API Benchmarks

This directory contains Google Benchmark performance tests for the Miniflux API client.

## Building

To build the benchmarks, enable the `ENABLE_BENCHMARKING` CMake option:

```bash
cd build
cmake -DENABLE_BENCHMARKING=ON ..
make miniflux_benchmarks
```

## Running

### Basic Usage

```bash
# Run all benchmarks
./benchmarks/miniflux_benchmarks

# Run with specific filter
./benchmarks/miniflux_benchmarks --benchmark_filter=BM_GetFeeds

# Run with repetitions for more accurate results
./benchmarks/miniflux_benchmarks --benchmark_repetitions=10

# Show help
./benchmarks/miniflux_benchmarks --help
```

### Output Formats

```bash
# JSON output
./benchmarks/miniflux_benchmarks --benchmark_out=results.json --benchmark_out_format=json

# CSV output
./benchmarks/miniflux_benchmarks --benchmark_out=results.csv --benchmark_out_format=csv

# Console output (default, can also be saved)
./benchmarks/miniflux_benchmarks --benchmark_out=results.txt --benchmark_out_format=console
```

### Advanced Options

```bash
# Run only specific benchmarks
./benchmarks/miniflux_benchmarks --benchmark_filter=BM_Health.*

# Set minimum time per benchmark
./benchmarks/miniflux_benchmarks --benchmark_min_time=5.0

# Display CPU and memory info
./benchmarks/miniflux_benchmarks --benchmark_enable_random_interleaving=true

# Compare with baseline
./benchmarks/miniflux_benchmarks --benchmark_out=new.json
# ... make changes ...
./benchmarks/miniflux_benchmarks --benchmark_out=old.json
# Use compare.py from Google Benchmark tools to compare
```

## Benchmark Tests

| Benchmark | Description |
|-----------|-------------|
| `BM_HealthCheck` | Tests the `/healthcheck` endpoint (fastest, no auth) |
| `BM_GetCategories` | Fetches all categories |
| `BM_GetFeeds` | Fetches all feeds |
| `BM_GetFeedCounters` | Fetches read/unread counters |
| `BM_GetCurrentUser` | Fetches current user information |
| `BM_GetFeedEntriesVaryingSize` | Tests feed entries with different limits (10, 50, 100, 200) |
| `BM_GetCategoryFeeds` | Fetches feeds for a specific category |
| `BM_SequentialRequests` | Simulates typical workflow with multiple sequential requests |

## Configuration

The benchmarks use the `config.json` file from your project. Make sure it contains valid Miniflux server URL and API key:

```json
{
  "server_url": "https://your-miniflux-instance.com",
  "api_key": "your-api-key-here"
}
```

## Notes

- Some benchmarks (e.g., `BM_GetFeedEntriesVaryingSize`, `BM_GetCategoryFeeds`) use hardcoded IDs (feed_id=1, category_id=1). Adjust these in the source code if needed.
- Network latency significantly affects results. Run benchmarks against a consistent server environment.
- For accurate results, run multiple repetitions: `--benchmark_repetitions=10`
- Disable SSL verification for local testing by uncommenting the line in `SetupClient()`

## Example Output

```
Run on (8 X 2400 MHz CPU s)
CPU Caches:
  L1 Data 64 KiB (x4)
  L1 Instruction 128 KiB (x4)
  L2 Unified 4096 KiB (x4)
Load Average: 2.15, 2.30, 2.25
------------------------------------------------------------------
Benchmark                            Time        CPU   Iterations
------------------------------------------------------------------
BM_HealthCheck                    23.2 ms    8.12 ms          89
BM_GetCategories                  67.5 ms    24.3 ms          28
BM_GetFeeds                        127 ms    45.1 ms          15
BM_GetFeedCounters                89.3 ms    31.2 ms          22
BM_GetCurrentUser                 45.8 ms    16.7 ms          42
BM_GetFeedEntriesVaryingSize/10   98.1 ms    34.5 ms          20
BM_GetFeedEntriesVaryingSize/50    145 ms    51.2 ms          14
BM_GetFeedEntriesVaryingSize/100   198 ms    68.4 ms          10
BM_GetFeedEntriesVaryingSize/200   312 ms     108 ms           6
BM_GetCategoryFeeds                134 ms    47.3 ms          14
BM_SequentialRequests              289 ms     101 ms           7
```
