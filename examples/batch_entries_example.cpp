/**
 * @file batch_entries_example.cpp
 * @brief Example demonstrating parallel batch entry fetching
 *
 * This example shows how to fetch entries from multiple feeds concurrently
 * and compares it with sequential fetching to demonstrate performance benefits.
 *
 * Build:
 *   cmake -DBUILD_EXAMPLES=ON ..
 *   make
 *
 * Run:
 *   ./examples/batch_entries_example
 */

#include <chrono>
#include <format>
#include <iostream>

#include "config_manager.hpp"
#include "logger.hpp"
#include "miniflux_client.hpp"

using namespace miniflux;
using namespace std::chrono;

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

    std::cout << "\n=== Batch Entry Fetching: Sequential vs Parallel ===\n\n";

    // First, get all feeds to select some for testing
    std::cout << "📋 Loading feeds...\n";
    auto feeds_result = client.getFeeds();
    if (!feeds_result || feeds_result->empty()) {
        std::cerr << "❌ No feeds found. Please add some feeds to your Miniflux instance.\n";
        return 1;
    }

    // Select first N feeds (or all if less than N)
    const size_t num_feeds_to_test = std::min(size_t(5), feeds_result->size());
    std::vector<std::int32_t> feed_ids;
    feed_ids.reserve(num_feeds_to_test);

    std::cout << std::format("\n✅ Found {} feeds, testing with first {}:\n", feeds_result->size(),
                             num_feeds_to_test);

    for (size_t i = 0; i < num_feeds_to_test; ++i) {
        const auto& feed = (*feeds_result)[i];
        feed_ids.push_back(feed.id);
        std::cout << std::format("  • Feed {}: {} (ID: {})\n", i + 1, feed.title, feed.id);
    }

    // Test 1: Sequential fetching
    std::cout << "\n🔄 Test 1: Sequential Fetching\n";
    std::cout << "   Fetching entries from each feed one by one...\n";

    auto [seq_results, seq_time] = measureTime([&]() {
        std::vector<EntriesResponse> results;
        for (const auto feed_id : feed_ids) {
            auto result = client.getFeedEntries(feed_id, "unread", 10);
            if (result) {
                results.push_back(*result);
            }
        }
        return results;
    });

    std::cout << std::format("   ✅ Sequential completed in {} ms\n", seq_time.count());
    std::cout << std::format("      Fetched entries from {} feeds\n", seq_results.size());

    size_t total_seq_entries = 0;
    for (const auto& res : seq_results) {
        total_seq_entries += res.entries.size();
    }
    std::cout << std::format("      Total entries: {}\n", total_seq_entries);

    // Test 2: Parallel fetching
    std::cout << "\n⚡ Test 2: Parallel Fetching\n";
    std::cout << "   Fetching entries from all feeds concurrently...\n";

    auto [par_result, par_time] =
        measureTime([&]() { return client.getBatchFeedEntriesParallel(feed_ids, "unread", 10); });

    if (!par_result) {
        std::cerr << "❌ Parallel fetch failed: " << par_result.error().message << '\n';
        return 1;
    }

    std::cout << std::format("   ✅ Parallel completed in {} ms\n", par_time.count());
    std::cout << std::format("      Fetched entries from {} feeds\n", par_result->size());

    size_t total_par_entries = 0;
    for (const auto& batch_result : *par_result) {
        total_par_entries += batch_result.entries.entries.size();
    }
    std::cout << std::format("      Total entries: {}\n", total_par_entries);

    // Show detailed results per feed
    std::cout << "\n📊 Detailed Results:\n";
    for (size_t i = 0; i < par_result->size(); ++i) {
        const auto& batch_result = (*par_result)[i];
        const auto& feed = (*feeds_result)[i];
        std::cout << std::format("   Feed {}: {} entries from '{}'\n", batch_result.feed_id,
                                 batch_result.entries.entries.size(), feed.title);
    }

    // Performance comparison
    std::cout << "\n📈 Performance Comparison:\n";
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

    std::cout << "\nℹ️  Use Case: This parallel approach is ideal when:\n";
    std::cout << "   • Loading dashboard showing entries from multiple feeds\n";
    std::cout << "   • Refreshing all subscriptions at once\n";
    std::cout << "   • Bulk operations on feed entries\n";
    std::cout << "   • High network latency scenarios\n";

    return 0;
}
