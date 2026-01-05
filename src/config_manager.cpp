#include "config_manager.hpp"

#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

#include "logger.hpp"

namespace miniflux {

bool ConfigManager::load(const std::filesystem::path& config_path) {
    // 2. Load from file if exists
    if (std::filesystem::exists(config_path)) {
        loadFromFile(config_path);
    } else {
        LOG_INFO << "Config file " << config_path << " does not exist. Using environment variables "
                 << "and defaults.";
        return false;
    }

    // 4. Validate
    return validate();
}

void ConfigManager::loadFromFile(const std::filesystem::path& path) {
    try {
        std::ifstream file(path);
        if (!file.is_open()) {
            return;
        }

        nlohmann::json j;
        file >> j;

        // Parse server config
        if (j.contains("server")) {
            auto& server = j["server"];
            if (server.contains("url")) {
                config_.server.url = server["url"].get<std::string>();
            }
            if (server.contains("api_key")) {
                config_.server.api_key = server["api_key"].get<std::string>();
            }
        }

        // Parse preferences
        if (j.contains("preferences")) {
            auto& prefs = j["preferences"];
            if (prefs.contains("refresh_interval")) {
                config_.preferences.refresh_interval = prefs["refresh_interval"].get<int>();
            }
            if (prefs.contains("max_concurrent_requests")) {
                config_.preferences.max_concurrent_requests =
                    prefs["max_concurrent_requests"].get<int>();
            }
            if (prefs.contains("auto_refresh_enabled")) {
                config_.preferences.auto_refresh_enabled =
                    prefs["auto_refresh_enabled"].get<bool>();
            }
            if (prefs.contains("refresh_on_startup")) {
                config_.preferences.refresh_on_startup = prefs["refresh_on_startup"].get<bool>();
            }
        }
    } catch (const std::exception& e) {
        LOG_ERROR << "Error loading config file: " << e.what();
    }
}

bool ConfigManager::validate() const {
    if (config_.server.url.empty()) {
        LOG_ERROR << "Server URL is required. Set MINIFLUX_URL environment variable or add to "
                     "config.json";
        return false;
    }

    if (config_.server.api_key.empty()) {
        LOG_ERROR << "API key is required. Set MINIFLUX_API_KEY environment variable or add to "
                     "config.json";
        return false;
    }

    // Validate URL format
    if (!config_.server.url.starts_with("http://") && !config_.server.url.starts_with("https://")) {
        LOG_ERROR << "Server URL must start with http:// or https://";
        return false;
    }

    return true;
}

} // namespace miniflux