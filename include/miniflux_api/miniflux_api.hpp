#pragma once

#include <string>
#include <string_view>

namespace miniflux_api {

/**
 * @brief Main class for interacting with the Miniflux API
 */
class MinifluxApi {
  public:
    /**
     * @brief Construct a new Miniflux API client
     * @param baseUrl The base URL of the Miniflux instance
     * @param apiToken The API token for authentication
     */
    MinifluxApi(std::string_view baseUrl, std::string_view apiToken);

    /**
     * @brief Check if the client currently has an API token set (local authentication state)
     * @return True if a non-empty API token is present, false otherwise
     */
    [[nodiscard]] auto isAuthenticated() const -> bool;

  private:
    std::string baseUrl_;
    std::string apiToken_;
};

} // namespace miniflux_api
