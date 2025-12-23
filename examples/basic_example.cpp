#include <iostream>

#include "miniflux_api/miniflux_api.hpp"

auto main() -> int {
    try {
        miniflux_api::MinifluxApi api("https://miniflux.example.com", "your-api-token");

        std::cout << "Authenticated: " << (api.isAuthenticated() ? "Yes" : "No") << '\n';

        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
}
