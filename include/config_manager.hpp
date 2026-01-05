#ifndef CONFIG_MANAGER_HPP
#define CONFIG_MANAGER_HPP

#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>

namespace miniflux {
struct ServerConfig {
    std::string url;
    std::string api_key;
};

struct Preferences {
    std::int32_t refresh_interval{300};
    std::int32_t max_concurrent_requests{5};
    bool auto_refresh_enabled{false};
    bool refresh_on_startup{false};
};

struct Config {
    ServerConfig server;
    Preferences preferences;
};

class ConfigManager {
public:
    // Load configuration with priority: env vars > file > defaults
    bool load(const std::filesystem::path& config_path = "config.json");

    [[nodiscard]] const Config& get() const& {
        return config_;
    }
    [[nodiscard]] const Config& get() const&& = delete;

private:
    Config config_{};

    void loadFromFile(const std::filesystem::path& path);

    [[nodiscard]] bool validate() const;
};
} // namespace miniflux

#endif // CONFIG_MANAGER_HPP
