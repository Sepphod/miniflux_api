/**
 * @file benchmark_requests.cpp
 * @brief Performance benchmarks for Miniflux API client requests
 *
 * This file contains Google Benchmark tests for measuring the runtime
 * of various Miniflux API requests. Benchmarks are only compiled when
 * the ENABLE_BENCHMARKING CMake option is set to ON.
 *
 * Build:
 *   cmake -DENABLE_BENCHMARKING=ON ..
 *   make miniflux_benchmarks
 *
 * Run:
 *   ./benchmarks/miniflux_benchmarks
 *   ./benchmarks/miniflux_benchmarks --benchmark_filter=BM_GetFeeds
 *   ./benchmarks/miniflux_benchmarks --benchmark_repetitions=10
 *   ./benchmarks/miniflux_benchmarks --benchmark_out=results.json --benchmark_out_format=json
 */

#include <benchmark/benchmark.h>

#include <memory>
#include <stdexcept>

#include "config_manager.hpp"
#include "logger.hpp"
#include "miniflux_client.hpp"

// Global client instance (reused across benchmarks for consistency)
namespace {
std::unique_ptr<miniflux::MinifluxClient> g_client;

/**
 * @brief Initialize the Miniflux client from config file
 *
 * This function is called once to set up the client for all benchmarks.
 * It loads the configuration from config.json in the benchmark directory.
 */
void SetupClient() {
    if (!g_client) {
        // Disable logging for benchmarks to avoid overhead and clutter
        miniflux::Logger::disable();

        miniflux::ConfigManager config_mgr;
        if (!config_mgr.load("config.json")) {
            throw std::runtime_error(
                "Failed to load config.json. Make sure it exists in the benchmark directory.");
        }

        const auto& config = config_mgr.get();
        g_client =
            std::make_unique<miniflux::MinifluxClient>(config.server.url, config.server.api_key);

        // Optionally disable SSL verification for local testing
        // g_client->disableSSLVerification();
    }
}

/**
 * @brief Benchmark: Health Check Endpoint
 *
 * Measures the performance of the /healthcheck endpoint, which is
 * typically the fastest endpoint as it doesn't require authentication
 * or database queries.
 */
void BM_HealthCheck(benchmark::State& state) {
    SetupClient();

    for (auto _ : state) {
        auto result = g_client->healthCheck();
        benchmark::DoNotOptimize(result); // Prevent compiler optimization

        if (!result) {
            state.SkipWithError("Health check failed");
            break;
        }
    }
}
BENCHMARK(BM_HealthCheck)->Unit(benchmark::kMillisecond);

/**
 * @brief Benchmark: Get Categories
 *
 * Measures the performance of fetching all categories from the server.
 */
void BM_GetCategories(benchmark::State& state) {
    SetupClient();

    for (auto _ : state) {
        auto result = g_client->getCategories();
        benchmark::DoNotOptimize(result);

        if (!result) {
            state.SkipWithError("Get categories failed");
            break;
        }
    }
}
BENCHMARK(BM_GetCategories)->Unit(benchmark::kMillisecond);

/**
 * @brief Benchmark: Get All Feeds
 *
 * Measures the performance of fetching all feeds from the server.
 */
void BM_GetFeeds(benchmark::State& state) {
    SetupClient();

    for (auto _ : state) {
        auto result = g_client->getFeeds();
        benchmark::DoNotOptimize(result);

        if (!result) {
            state.SkipWithError("Get feeds failed");
            break;
        }
    }
}
BENCHMARK(BM_GetFeeds)->Unit(benchmark::kMillisecond);

/**
 * @brief Benchmark: Get Feed Counters
 *
 * Measures the performance of fetching read/unread counters for all feeds.
 */
void BM_GetFeedCounters(benchmark::State& state) {
    SetupClient();

    for (auto _ : state) {
        auto result = g_client->getFeedCounters();
        benchmark::DoNotOptimize(result);

        if (!result) {
            state.SkipWithError("Get feed counters failed");
            break;
        }
    }
}
BENCHMARK(BM_GetFeedCounters)->Unit(benchmark::kMillisecond);

/**
 * @brief Benchmark: Get Current User
 *
 * Measures the performance of fetching the current user's information.
 */
void BM_GetCurrentUser(benchmark::State& state) {
    SetupClient();

    for (auto _ : state) {
        auto result = g_client->getCurrentUser();
        benchmark::DoNotOptimize(result);

        if (!result) {
            state.SkipWithError("Get current user failed");
            break;
        }
    }
}
BENCHMARK(BM_GetCurrentUser)->Unit(benchmark::kMillisecond);

/**
 * @brief Benchmark: Get Feed Entries with Varying Limits
 *
 * Measures how the performance scales with different entry limits.
 * This benchmark requires at least one feed to exist in your Miniflux instance.
 *
 * Note: The feed_id is hardcoded to 1. You may need to adjust this
 * based on your Miniflux setup.
 */
void BM_GetFeedEntriesVaryingSize(benchmark::State& state) {
    SetupClient();

    const int32_t feed_id = 110; // Adjust this based on your setup
    const auto limit = static_cast<std::int32_t>(state.range(0));

    for (auto _ : state) {
        auto result = g_client->getFeedEntries(feed_id, "unread", limit);
        benchmark::DoNotOptimize(result);

        if (!result) {
            // Feed might not exist, skip with message
            state.SkipWithError("Get feed entries failed - check if feed_id=1 exists");
            break;
        }
    }
}
// Test with different entry limits: 10, 50, 100, 200
BENCHMARK(BM_GetFeedEntriesVaryingSize)
    ->Args({10})
    ->Args({50})
    ->Args({100})
    ->Args({200})
    ->Unit(benchmark::kMillisecond);

/**
 * @brief Benchmark: Get Category Feeds
 *
 * Measures the performance of fetching feeds for a specific category.
 *
 * Note: The category_id is hardcoded to 1. You may need to adjust this
 * based on your Miniflux setup.
 */
void BM_GetCategoryFeeds(benchmark::State& state) {
    SetupClient();

    const int32_t category_id = 7; // Adjust this based on your setup

    for (auto _ : state) {
        auto result = g_client->getCategoryFeeds(category_id);
        benchmark::DoNotOptimize(result);

        if (!result) {
            state.SkipWithError("Get category feeds failed - check if category_id=1 exists");
            break;
        }
    }
}
BENCHMARK(BM_GetCategoryFeeds)->Unit(benchmark::kMillisecond);

/**
 * @brief Benchmark: Sequential Requests
 *
 * Simulates a typical application workflow by making multiple
 * sequential requests (categories, feeds, counters).
 */
void BM_SequentialRequests(benchmark::State& state) {
    SetupClient();

    for (auto _ : state) {
        auto categories = g_client->getCategories();
        benchmark::DoNotOptimize(categories);

        auto feeds = g_client->getFeeds();
        benchmark::DoNotOptimize(feeds);

        auto counters = g_client->getFeedCounters();
        benchmark::DoNotOptimize(counters);

        if (!categories || !feeds || !counters) {
            state.SkipWithError("One or more sequential requests failed");
            break;
        }
    }
}
BENCHMARK(BM_SequentialRequests)->Unit(benchmark::kMillisecond);

/**
 * @brief Benchmark: Parallel Requests (std::async)
 *
 * Fetches categories, feeds, and counters in parallel using std::async.
 * Compare this with BM_SequentialRequests to measure the speedup from
 * concurrent execution.
 *
 * Expected speedup: ~2-3x for network-bound operations.
 */
void BM_ParallelRequests(benchmark::State& state) {
    SetupClient();

    for (auto _ : state) {
        auto result = g_client->getInitialDataParallel();
        benchmark::DoNotOptimize(result);

        if (!result) {
            state.SkipWithError("Parallel request failed");
            break;
        }
    }
}
BENCHMARK(BM_ParallelRequests)->Unit(benchmark::kMillisecond);

/**
 * @brief Benchmark: Parallel Requests (Boost.Asio thread pool)
 *
 * Fetches categories, feeds, and counters in parallel using Boost.Asio thread pool.
 * Compare this with BM_ParallelRequests to measure performance difference between
 * std::async and thread pool implementations.
 *
 * Thread pool provides better resource management for high-concurrency scenarios.
 */
void BM_ParallelRequestsThreadPool(benchmark::State& state) {
    SetupClient();

    for (auto _ : state) {
        auto result = g_client->getInitialDataParallelThreadPool();
        benchmark::DoNotOptimize(result);

        if (!result) {
            state.SkipWithError("Thread pool parallel request failed");
            break;
        }
    }
}
BENCHMARK(BM_ParallelRequestsThreadPool)->Unit(benchmark::kMillisecond);

/**
 * @brief Benchmark: Sequential Batch Entry Fetching
 *
 * Fetches entries from multiple feeds sequentially (one after another).
 * This represents the traditional approach without parallelization.
 */
void BM_BatchEntriesSequential(benchmark::State& state) {
    SetupClient();

    // Adjust these feed IDs based on your Miniflux setup
    const std::vector<int32_t> feed_ids = {110, 111, 112, 113, 114};
    const auto num_feeds = static_cast<int>(state.range(0));
    const auto feeds_to_fetch = std::vector<int32_t>(
        feed_ids.begin(),
        feed_ids.begin() + std::min(num_feeds, static_cast<int>(feed_ids.size())));

    for (auto _ : state) {
        std::vector<miniflux::EntriesResponse> results;
        bool failed = false;

        for (const auto feed_id : feeds_to_fetch) {
            auto result = g_client->getFeedEntries(feed_id, "unread", 10);
            benchmark::DoNotOptimize(result);

            if (!result) {
                state.SkipWithError("Sequential batch fetch failed");
                failed = true;
                break;
            }
            results.push_back(*result);
        }

        if (failed) {
            break;
        }
        benchmark::DoNotOptimize(results);
    }
}
BENCHMARK(BM_BatchEntriesSequential)
    ->Args({2}) // 2 feeds
    ->Args({3}) // 3 feeds
    ->Args({5}) // 5 feeds
    ->Unit(benchmark::kMillisecond);

/**
 * @brief Benchmark: Parallel Batch Entry Fetching
 *
 * Fetches entries from multiple feeds in parallel using std::async.
 * Compare with BM_BatchEntriesSequential to measure speedup.
 *
 * Expected speedup: ~Nx where N is the number of feeds (for network-bound ops).
 */
void BM_BatchEntriesParallel(benchmark::State& state) {
    SetupClient();

    // Adjust these feed IDs based on your Miniflux setup
    const std::vector<int32_t> feed_ids = {110, 111, 112, 113, 114};
    const auto num_feeds = static_cast<int>(state.range(0));
    const auto feeds_to_fetch = std::vector<int32_t>(
        feed_ids.begin(),
        feed_ids.begin() + std::min(num_feeds, static_cast<int>(feed_ids.size())));

    for (auto _ : state) {
        auto result = g_client->getBatchFeedEntriesParallel(feeds_to_fetch, "unread", 10);
        benchmark::DoNotOptimize(result);

        if (!result) {
            state.SkipWithError("Parallel batch fetch failed");
            break;
        }
    }
}
BENCHMARK(BM_BatchEntriesParallel)
    ->Args({2}) // 2 feeds
    ->Args({3}) // 3 feeds
    ->Args({5}) // 5 feeds
    ->Unit(benchmark::kMillisecond);

// The main() function is provided by benchmark::benchmark_main

} // namespace