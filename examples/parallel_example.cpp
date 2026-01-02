/**
 * @file parallel_example.cpp
 * @brief Example demonstrating parallel request execution with performance comparison
 *
 * This example compares sequential vs parallel execution of multiple API requests
 * to showcase the performance benefits of concurrent request handling.
 *
 * Build:
 *   cmake -DBUILD_EXAMPLES=ON ..
 *   make
 *
 * Run:
 *   ./examples/parallel_example
 */

#include <chrono>
#include <format>
#include <iostream>

#include "config_manager.hpp"
#include "logger.hpp"
#include "miniflux_client.hpp"

using namespace miniflux;
using namespace std::chrono;
namespace logging = boost::log;

/**
 * @brief Measures execution time of a callable
 */
template <typename Func> auto measureTime(Func&& func) {
    auto start = high_resolution_clock::now();
    auto result = func();
    auto end = high_resolution_clock::now();
    auto duration = duration_cast<milliseconds>(end - start);
    return std::make_pair(result, duration);
}

int main() {
    // Enable logging to see what's happening
    Logger::setLevel(logging::trivial::info);

    // Load configuration
    ConfigManager config_mgr;
    if (!config_mgr.load("../config/config.json")) {
        std::cerr << "Error: Failed to load config.json\n";
        std::cerr << "Make sure config/config.json exists with your Miniflux credentials\n";
        return 1;
    }

    const auto& config = config_mgr.get();
    MinifluxClient client(config.server.url, config.server.api_key);

    std::cout << "\n=== Miniflux API: Sequential vs Parallel Request Comparison ===\n\n";

    // Test 1: Sequential requests
    std::cout << "🔄 Test 1: Sequential Requests\n";
    std::cout << "   Fetching categories, feeds, and counters one after another...\n";

    auto [seq_result, seq_time] = measureTime([&]() {
        struct SequentialResult {
            Result<std::vector<Category>> categories;
            Result<std::vector<Feed>> feeds;
            Result<FeedCounters> counters;
        };

        return SequentialResult{.categories = client.getCategories(),
                                .feeds = client.getFeeds(),
                                .counters = client.getFeedCounters()};
    });

    bool seq_success = seq_result.categories && seq_result.feeds && seq_result.counters;

    if (seq_success) {
        std::cout << std::format("   ✅ Sequential completed in {} ms\n", seq_time.count());
        std::cout << std::format("      - {} categories\n", seq_result.categories->size());
        std::cout << std::format("      - {} feeds\n", seq_result.feeds->size());
        std::cout << std::format("      - {} feed counters\n", seq_result.counters->reads.size());
    } else {
        std::cout << "   ❌ Sequential requests failed\n";
        return 1;
    }

    // Test 2: Parallel requests
    std::cout << "\n⚡ Test 2: Parallel Requests\n";
    std::cout << "   Fetching categories, feeds, and counters concurrently...\n";

    auto [par_result, par_time] = measureTime([&]() { return client.getInitialDataParallel(); });

    if (par_result) {
        std::cout << std::format("   ✅ Parallel completed in {} ms\n", par_time.count());
        std::cout << std::format("      - {} categories\n", par_result->categories.size());
        std::cout << std::format("      - {} feeds\n", par_result->feeds.size());
        std::cout << std::format("      - {} feed counters\n", par_result->counters.reads.size());
    } else {
        std::cout << "   ❌ Parallel requests failed\n";
        std::cout << std::format("      Error: {}\n", par_result.error().message);
        return 1;
    }

    // Performance comparison
    std::cout << "\n📊 Performance Results:\n";
    std::cout << std::format("   Sequential: {} ms\n", seq_time.count());
    std::cout << std::format("   Parallel:   {} ms\n", par_time.count());

    if (par_time < seq_time) {
        auto speedup = static_cast<double>(seq_time.count()) / par_time.count();
        auto improvement = ((seq_time.count() - par_time.count()) * 100.0) / seq_time.count();
        std::cout << std::format("   Speedup:    {:.2f}x faster\n", speedup);
        std::cout << std::format("   Improvement: {:.1f}% reduction in time\n", improvement);
        std::cout << "\n✨ Parallel execution is faster! ✨\n";
    } else {
        std::cout << "\n⚠️  Sequential was faster (network conditions may vary)\n";
    }

    std::cout << "\nℹ️  Note: Performance gains depend on network latency and server load.\n";
    std::cout << "   Higher network latency = more benefit from parallel execution.\n";

    return 0;
}
