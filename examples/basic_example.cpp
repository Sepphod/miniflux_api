#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <format>
#include <iostream>
#include <memory>
#include <tuple>

#include "config_manager.hpp"
#include "logger.hpp"
#include "miniflux_client.hpp"
#include "ui_manager.hpp"

using namespace std::chrono;

namespace {
// Signal handling for graceful shutdown
std::atomic<bool> g_running{true};

void signalHandler(int signal) {
    if (signal == SIGINT || signal == SIGTERM) {
        std::cout << "\nReceived shutdown signal, stopping..." << '\n';
        g_running.store(false);
        std::exit(0);
    }
}
} // namespace

int main() {
    // Set up signal handlers
    std::ignore = std::signal(SIGINT, signalHandler);
    std::ignore = std::signal(SIGTERM, signalHandler);

    // Initialize logging system
    // Use debug level for development, info for production
    // miniflux::Logger::init(boost::log::trivial::debug, false);
    // miniflux::Logger::disable();
    miniflux::Logger::init(boost::log::trivial::info, true, "miniflux_client.log");
    miniflux::Logger::enable();

    std::cout << "╔════════════════════════════════════════╗" << '\n';
    std::cout << "║   Miniflux Terminal Client v1.1        ║" << '\n';
    std::cout << "║   (with Parallel & Auto-Refresh)       ║" << '\n';
    std::cout << "╚════════════════════════════════════════╝" << '\n';
    std::cout << '\n';

    // Load configuration
    std::cout << "Loading configuration..." << '\n';
    miniflux::ConfigManager config_mgr;
    if (!config_mgr.load()) {
        LOG_ERROR << "Configuration loading failed";
        std::cerr << "\nPlease configure your Miniflux server:" << '\n';
        std::cerr << "\nOption 1 - Create config.json:" << '\n';
        std::cerr << "  {" << '\n';
        std::cerr << "    \"server\": {" << '\n';
        std::cerr << R"(      "url": "https://your-miniflux-server.com",)" << '\n';
        std::cerr << R"(      "api_key": "your-api-key-here")" << '\n';
        std::cerr << "    }" << '\n';
        std::cerr << "  }" << '\n';
        std::cerr << "\nOption 2 - Use environment variables:" << '\n';
        std::cerr << "  export MINIFLUX_URL=\"https://your-server.com\"" << '\n';
        std::cerr << "  export MINIFLUX_API_KEY=\"your-api-key\"" << '\n';
        return 1;
    }

    const auto& config = config_mgr.get();
    std::cout << "✓ Configuration loaded" << '\n';
    std::cout << "  Server: " << config.server.url << '\n';
    std::cout << "  Auto-refresh interval: " << config.preferences.refresh_interval << " seconds"
              << '\n';

    // Create Miniflux client with refresh interval
    std::cout << "\nCreating Miniflux client..." << '\n';
    auto client = std::make_shared<miniflux::MinifluxClient>(
        config.server.url, config.server.api_key, config.preferences.refresh_interval);

    // Uncomment if you have SSL certificate issues
    // client->disableSSLVerification();

    // Test authentication
    std::cout << "Authenticating..." << '\n';
    auto user_result = client->getCurrentUser();
    if (!user_result) {
        std::cerr << "\n❌ Authentication failed: " << user_result.error().message << '\n';
        std::cerr << "Check your API key and try again." << '\n';
        return 1;
    }

    auto& user = user_result.value();
    LOG_INFO << "Logged in as: " << user["username"].get<std::string>();
    std::cout << "✓ Logged in as: " << user["username"].get<std::string>() << '\n';

    // Pre-load data using parallel requests for faster startup
    std::cout << "\n⚡ Loading initial data (parallel)..." << '\n';
    auto start = high_resolution_clock::now();

    auto data_result = client->getInitialDataParallel();

    auto end = high_resolution_clock::now();
    auto duration_ms = duration_cast<milliseconds>(end - start).count();

    if (!data_result) {
        std::cerr << "❌ Failed to load data: " << data_result.error().message << '\n';
        return 1;
    }

    std::cout << std::format("✓ Data loaded in {} ms\n", duration_ms);
    std::cout << std::format("  • {} categories\n", data_result->categories.size());
    std::cout << std::format("  • {} feeds\n", data_result->feeds.size());
    std::cout << std::format("  • {} counters\n", data_result->counters.reads.size());

    // Start auto-refresh before UI
    // The UIManager will automatically apply refreshed data in the background
    std::cout << "\n⚡ Starting auto-refresh..." << '\n';
    std::cout << "  • Data will be updated every " << config.preferences.refresh_interval
              << " seconds in the background" << '\n';
    std::cout << "  • UI will automatically update without user interaction" << '\n';

    // Empty callback - UIManager handles the updates automatically
    auto refresh_callback = [](const miniflux::RefreshData&) {};
    client->startAutoRefresh(refresh_callback);
    std::cout << "✓ Auto-refresh active" << '\n';

    std::cout << "\nStarting interactive UI..." << '\n';
    std::cout << "Press any key to continue..." << '\n';
    std::cin.get();

    // Create and run UI
    miniflux::UIManager ui(client);
    ui.run();

    // Graceful shutdown
    std::cout << "\n🛑 Stopping auto-refresh..." << '\n';
    client->stopAutoRefresh();
    std::cout << "✓ Auto-refresh stopped" << '\n';

    std::cout << "\n✓ Goodbye!" << '\n';

    return 0;
}