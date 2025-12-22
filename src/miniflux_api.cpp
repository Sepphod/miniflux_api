#include "miniflux_api/miniflux_api.hpp"

namespace miniflux_api {

MinifluxApi::MinifluxApi(std::string_view baseUrl, std::string_view apiToken)
    : baseUrl_(baseUrl), apiToken_(apiToken) {
}


// Note: This is a local check that only verifies that an API token is present.
// It does not perform any remote authentication or validate the token.
auto MinifluxApi::isAuthenticated() const -> bool {
    return !apiToken_.empty();
}

} // namespace miniflux_api
