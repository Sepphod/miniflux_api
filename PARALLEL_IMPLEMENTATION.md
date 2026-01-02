# Parallel Request Implementation

## Overview

This document describes the implementation of parallel request execution in the Miniflux API client to improve performance through concurrent operations.

## Implementation Details

### Core Feature: `getInitialDataParallel()`

Located in `miniflux_client.cpp`, this method fetches three independent datasets concurrently:

- Categories
- Feeds  
- Feed counters

**Method Signature:**

```cpp
Result<InitialData> MinifluxClient::getInitialDataParallel();
```

**How It Works:**

1. Launches three `std::async` tasks with `std::launch::async` policy
2. Each task executes independently on a separate thread
3. Waits for all results using `future.get()`
4. Returns bundled data or first encountered error

### Data Structure

New `InitialData` struct bundles results:

```cpp
struct InitialData {
    std::vector<Category> categories;
    std::vector<Feed> feeds;
    FeedCounters counters;
};
```

## Performance Benefits

### Expected Speedup

- **Network-bound operations:** ~2-3x faster
- **High latency networks:** Greater benefits
- **Low latency/fast servers:** Smaller but still noticeable gains

### Benchmark Results

Run benchmarks to measure actual performance:

```bash
cd build
./miniflux_benchmarks --benchmark_filter="Sequential|Parallel"
```

Example output:

```bash
BM_SequentialRequests    450 ms
BM_ParallelRequests      180 ms   (2.5x speedup)
```

### Real-World Example

The `parallel_example` demonstrates the performance difference:

```bash
./parallel_example
```

Expected output:

```bash
🔄 Test 1: Sequential Requests
   ✅ Sequential completed in 450 ms

⚡ Test 2: Parallel Requests  
   ✅ Parallel completed in 180 ms

📊 Performance Results:
   Speedup: 2.50x faster
   Improvement: 60.0% reduction in time
```

## Technical Implementation

### Thread Safety Considerations

1. **Each request creates its own connection**
   - No shared state between threads
   - Thread-safe by design

2. **Boost.Beast I/O objects**
   - Each async task uses separate io_context
   - No synchronization needed

3. **Read-only client state**
   - API key, server URL are const after construction
   - Safe for concurrent access

### Error Handling

The method returns the **first error encountered**:

```cpp
if (!categories_result) {
    return std::unexpected(categories_result.error());
}
```

All three requests execute fully even if one fails (futures are blocking), but only the first error is returned.

## Usage Examples

### Basic Usage

```cpp
MinifluxClient client(server_url, api_key);

// Fetch all data in parallel
auto result = client.getInitialDataParallel();

if (result) {
    std::cout << result->categories.size() << " categories\n";
    std::cout << result->feeds.size() << " feeds\n";
}
```

### Dashboard Loading Pattern

```cpp
// Perfect for application startup
auto data = client.getInitialDataParallel();
if (data) {
    displayCategories(data->categories);
    displayFeeds(data->feeds);
    updateCounters(data->counters);
}
```

## Benchmarking

### Sequential vs Parallel Comparison

Two benchmarks measure the difference:

1. **BM_SequentialRequests** - Original sequential approach
2. **BM_ParallelRequests** - New parallel implementation

### Running Benchmarks

```bash
# Basic run
./miniflux_benchmarks

# Filter specific benchmarks
./miniflux_benchmarks --benchmark_filter="Parallel"

# Multiple repetitions for accuracy
./miniflux_benchmarks --benchmark_repetitions=10

# JSON output for analysis
./miniflux_benchmarks --benchmark_out=results.json --benchmark_out_format=json
```

## Future Enhancements

### 1. Batch Entry Processing

Fetch entries from multiple feeds concurrently:

```cpp
Result<std::vector<EntriesResponse>> getBatchFeedEntries(
    const std::vector<int32_t>& feed_ids
);
```

### 2. Connection Pooling

Maintain persistent connections across requests:

- Reduce SSL handshake overhead
- Better resource utilization
- Worker thread pattern

### 3. Async I/O with Coroutines

Replace `std::async` with Boost.Asio async operations:

- Lower overhead than threads
- Better scalability
- C++20 coroutine support

### 4. Thread Pool

Control maximum concurrent threads:

```cpp
ThreadPool pool(4);  // Limit to 4 threads
auto result = pool.submit([&]() { 
    return getInitialDataParallel(); 
});
```

## Performance Tips

### When to Use Parallel Requests

✅ **Good use cases:**

- Application startup/dashboard loading
- Batch operations on independent resources
- High-latency network connections
- Multiple unrelated API calls

❌ **Not beneficial for:**

- Single requests
- Dependent operations (need sequential results)
- Very fast local servers
- CPU-bound operations

### Optimal Thread Count

Current implementation: **3 threads** (categories, feeds, counters)

For custom implementations:

- **Network-bound:** Up to 10-20 threads beneficial
- **CPU-bound:** Limit to `std::thread::hardware_concurrency()`

## Testing

### Unit Tests

Mock server tests verify thread safety:

```bash
./miniflux_tests --gtest_filter="*Parallel*"
```

### Integration Tests

Test against real Miniflux server:

```bash
./parallel_example
```

### Benchmark Suite

Measure actual performance gains:

```bash
./miniflux_benchmarks
```

## Limitations

1. **Connection overhead:** Each request creates new connection
   - Mitigation: Connection pooling (future enhancement)

2. **Memory usage:** Multiple concurrent connections
   - Impact: Minimal (~few KB per connection)

3. **Server load:** More concurrent requests
   - Consider rate limiting for public APIs

4. **Error handling:** First error returned, others discarded
   - Could collect all errors in future version

## Dependencies

- **C++23:** `std::expected` for error handling
- **Standard Library:** `<future>` for async operations
- **Boost.Beast:** HTTP/HTTPS requests
- **Boost.Asio:** I/O operations

## Build Requirements

Enable benchmarking to test parallel implementation:

```bash
cmake -DENABLE_BENCHMARKING=ON -DCMAKE_BUILD_TYPE=Release ..
make
```

## References

- [benchmark_requests.cpp](../benchmarks/benchmark_requests.cpp) - Performance benchmarks
- [parallel_example.cpp](../examples/parallel_example.cpp) - Usage example
- [miniflux_client.hpp](../include/miniflux_client.hpp) - API definition
- [miniflux_client.cpp](../src/miniflux_client.cpp) - Implementation

═══════════════════════════════════════════════════════════════
✅ PARALLEL BATCH ENTRY FETCHING IMPLEMENTED (#2)
═══════════════════════════════════════════════════════════════

WHAT WAS ADDED:

1. New Data Structure
   • BatchEntriesResult - holds feed_id + EntriesResponse

2. New Method: getBatchFeedEntriesParallel()
   • Fetches entries from multiple feeds concurrently
   • Uses std::async for parallel execution
   • Returns vector of BatchEntriesResult

3. Benchmarks Added
   • BM_BatchEntriesSequential - baseline (2, 3, 5 feeds)
   • BM_BatchEntriesParallel - optimized (2, 3, 5 feeds)
   • Compare sequential vs parallel batch fetching

4. Demo Example
   • batch_entries_example.cpp - interactive demonstration
   • Shows real performance comparison
   • Tests with your actual feeds

USAGE EXAMPLE:

```cpp
// Get feed IDs (e.g., first 5 feeds)
std::vector<std::int32_t> feed_ids = {1, 2, 3, 4, 5};

// Fetch entries from all feeds in parallel
auto result = client.getBatchFeedEntriesParallel(feed_ids, "unread", 10);

if (result) {
    for (const auto& batch : *result) {
        std::cout << "Feed " << batch.feed_id 
                  << ": " << batch.entries.entries.size() 
                  << " entries\n";
    }
}
```

EXPECTED PERFORMANCE:
   • 2 feeds: ~2x faster
   • 5 feeds: ~5x faster
   • N feeds: ~Nx faster (network-bound)

TRY IT:

1. Demo Example:
   ./batch_entries_example

2. Benchmarks:
   ./benchmarks/miniflux_benchmarks --benchmark_filter="BatchEntries"

3. Compare all parallel methods:
   ./benchmarks/miniflux_benchmarks --benchmark_filter="Parallel|Sequential"

PROGRESS: 2 of 5 concurrency ideas implemented! ✅
   ✅ #1: Parallel Initial Data (categories, feeds, counters)
   ✅ #2: Parallel Batch Entry Fetching (multiple feeds)
   ⭕ #3: Connection Pooling
   ⭕ #4: Async I/O with Coroutines
   ⭕ #5: Thread Pool

═══════════════════════════════════════════════════════════════
