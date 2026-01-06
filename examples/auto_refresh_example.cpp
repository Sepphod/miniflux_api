/**
 * @file auto_refresh_example.cpp
 * @brief Demonstrates auto-refresh functionality with periodic data fetching
 *
 * This example shows how to:
 * - Configure auto-refresh settings
 * - Start background auto-refresh with a callback
 * - Process refreshed data in a thread-safe manner
 * - Stop auto-refresh gracefully
 */

#include <chrono>
#include <csignal>
#include <iostream>
#include <thread>

#include "config_manager.hpp"
#include "logger.hpp"
#include "miniflux_client.hpp"

namespace {
// Signal handling for graceful shutdown
std::atomic<bool> g_running{true};

void signalHandler(int signal) {
    if (signal == SIGINT || signal == SIGTERM) {
        std::cout << "\nReceived shutdown signal, stopping..." << std::endl;
        g_running.store(false);
    }
}
} // namespace

int main() {
    using namespace miniflux;

    // Set up signal handlers
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    try {
        // Load configuration
        ConfigManager config_mgr;
        if (!config_mgr.load("config.json")) {
            std::cerr << "Failed to load configuration" << std::endl;
            return 1;
        }

        const auto& config = config_mgr.get();
        std::cout << "=== Miniflux Auto-Refresh Example ===" << std::endl;
        std::cout << "Server: " << config.server.url << std::endl;
        std::cout << "Refresh interval: " << config.preferences.refresh_interval << " seconds"
                  << std::endl;
        std::cout << "Press Ctrl+C to stop..." << std::endl << std::endl;

        // Create client with refresh interval from config
        MinifluxClient client(config.server.url, config.server.api_key,
                              config.preferences.refresh_interval);

        // Define callback for refresh updates
        auto refresh_callback = [](const RefreshData& data) {
            auto now = std::chrono::system_clock::now();
            auto time = std::chrono::system_clock::to_time_t(now);
            std::cout << "\n=== Refresh Update at " << std::ctime(&time);
            std::cout << "Categories: " << data.categories.size() << std::endl;
            std::cout << "Feeds: " << data.feeds.size() << std::endl;

            // Display category information
            std::cout << "\nCategory Details:" << std::endl;
            for (const auto& category : data.categories) {
                std::cout << "  - " << category.title << " (ID: " << category.id
                          << ", Feeds: " << category.feed_count
                          << ", Unread: " << category.total_unread << ")" << std::endl;
            }

            // Display feed information
            std::cout << "\nFeed Details:" << std::endl;
            for (const auto& feed : data.feeds) {
                std::cout << "  - " << feed.title << " (ID: " << feed.id << ")" << std::endl;
            }

            // Display entries summary
            std::cout << "\nEntries Summary:" << std::endl;
            std::int32_t total_entries = 0;
            for (const auto& batch : data.entries) {
                total_entries += static_cast<std::int32_t>(batch.entries.entries.size());
                if (!batch.entries.entries.empty()) {
                    std::cout << "  Feed " << batch.feed_id << ": " << batch.entries.entries.size()
                              << " unread entries" << std::endl;
                }
            }
            std::cout << "Total unread entries across all feeds: " << total_entries << std::endl;

            // Display counters
            std::cout << "\nFeed Counters:" << std::endl;
            std::cout << "  Read: " << data.counters.reads.size() << " feeds" << std::endl;
            std::cout << "  Unread: " << data.counters.unreads.size() << " feeds" << std::endl;

            std::cout << std::string(60, '-') << std::endl;
        };

        // Start auto-refresh
        client.startAutoRefresh(refresh_callback);

        std::cout << "Auto-refresh started. Monitoring for updates..." << std::endl;

        // Main loop - keep running until signal received
        while (g_running.load()) {
            std::this_thread::sleep_for(std::chrono::seconds(1));

            // Optionally process queued data in main thread
            if (client.hasQueuedRefreshData()) {
                // Data is already processed in callback, but you could
                // retrieve it here for main thread processing if needed
                // auto data = client.getQueuedRefreshData();
            }
        }

        // Graceful shutdown
        std::cout << "\nShutting down auto-refresh..." << std::endl;
        client.stopAutoRefresh();
        std::cout << "Auto-refresh stopped successfully." << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
