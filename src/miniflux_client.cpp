#include "miniflux_client.hpp"

#include <boost/asio/post.hpp>
#include <boost/asio/thread_pool.hpp>
#include <format>
#include <future>
#include <regex>
#include <string>
#include <tuple>

#include "logger.hpp"

namespace beast = boost::beast;
namespace http = beast::http;
namespace net = boost::asio;
namespace ssl = net::ssl;
using tcp = net::ip::tcp;

namespace {

// HTTP status code constants
constexpr std::int32_t kHttpOk = 200;
constexpr std::int32_t kHttpNoContent = 204;
constexpr std::int32_t kHttpBadRequest = 400;
constexpr std::int32_t kHttpUnauthorized = 401;
constexpr std::int32_t kHttpNotFound = 404;
constexpr std::int32_t kHttpInternalServerError = 500;

// Timeout constants
constexpr auto kHealthCheckTimeout = std::chrono::seconds(10);
constexpr auto kStandardRequestTimeout = std::chrono::seconds(30);

/**
 * @brief Converts HTTP method string to Beast's http::verb enum
 * @param method HTTP method name (GET, POST, PUT, DELETE)
 * @return Optional http::verb, nullopt if method is unsupported
 */
std::optional<http::verb> parseHttpMethod(const std::string& method) noexcept {
    if (method == "GET") {
        return http::verb::get;
    }
    if (method == "POST") {
        return http::verb::post;
    }
    if (method == "PUT") {
        return http::verb::put;
    }
    if (method == "DELETE") {
        return http::verb::delete_;
    }
    return std::nullopt;
}

/**
 * @brief Executes HTTPS request with SSL/TLS (generic over request body type)
 * @tparam Body HTTP request body type (string_body, empty_body, etc.)
 * @param ioc I/O context for async operations
 * @param ssl_ctx SSL context for TLS connections
 * @param host Server hostname for SNI
 * @param req HTTP request to send
 * @param results DNS resolution results for connection
 * @param timeout Connection and operation timeout duration
 * @return Result containing HTTP response or error
 */
template <typename Body>
miniflux::Result<http::response<http::string_body>>
executeHttpsRequestImpl(net::io_context& ioc, ssl::context& ssl_ctx, const std::string& host,
                        const http::request<Body>& req, const tcp::resolver::results_type& results,
                        std::chrono::seconds timeout) {
    beast::ssl_stream<beast::tcp_stream> stream(ioc, ssl_ctx);

    // Set SNI Hostname (required for many servers)
    if (!SSL_set_tlsext_host_name(stream.native_handle(), host.c_str())) {
        beast::error_code ec{static_cast<int>(::ERR_get_error()), net::error::get_ssl_category()};
        return std::unexpected(
            miniflux::Error{.code = miniflux::ErrorCode::NetworkError,
                            .message = std::format("SSL SNI error: {}", ec.message()),
                            .http_status = 0});
    }

    // Connect with timeout
    beast::get_lowest_layer(stream).expires_after(timeout);
    beast::get_lowest_layer(stream).connect(results);

    LOG_DEBUG << "TCP connection established";

    // SSL handshake with timeout
    beast::get_lowest_layer(stream).expires_after(timeout);
    stream.handshake(ssl::stream_base::client);

    LOG_DEBUG << "SSL handshake completed";

    // Send request with timeout
    beast::get_lowest_layer(stream).expires_after(timeout);
    auto bytes_written = http::write(stream, req);
    LOG_DEBUG << "Request sent";
    LOG_DEBUG << "Bytes written: " << bytes_written;

    // Receive response
    beast::flat_buffer buffer;
    http::response<http::string_body> res;
    auto bytes_read = http::read(stream, buffer, res);
    LOG_DEBUG << "Bytes read: " << bytes_read;

    // Gracefully close the stream
    beast::error_code ec;
    [[maybe_unused]] auto shutdown_result = stream.shutdown(ec);
    // SSL shutdown can fail with "short read" which is normal
    if (ec && ec != net::ssl::error::stream_truncated) {
        LOG_DEBUG << "SSL shutdown: " << ec.message();
    }

    return res;
}

/**
 * @brief Executes plain HTTP request (generic over request body type)
 * @tparam Body HTTP request body type (string_body, empty_body, etc.)
 * @param ioc I/O context for async operations
 * @param req HTTP request to send
 * @param results DNS resolution results for connection
 * @param timeout Connection and operation timeout duration
 * @return Result containing HTTP response or error
 */
template <typename Body>
miniflux::Result<http::response<http::string_body>>
executeHttpRequestImpl(net::io_context& ioc, const http::request<Body>& req,
                       const tcp::resolver::results_type& results, std::chrono::seconds timeout) {
    beast::tcp_stream stream(ioc);

    // Connect with timeout
    stream.expires_after(timeout);
    stream.connect(results);

    LOG_DEBUG << "TCP connection established";

    // Send request with timeout
    stream.expires_after(timeout);
    auto bytes_written = http::write(stream, req);
    LOG_DEBUG << "Request sent";
    LOG_DEBUG << "Bytes written: " << bytes_written;

    // Receive response
    beast::flat_buffer buffer;
    http::response<http::string_body> res;
    auto bytes_read = http::read(stream, buffer, res);
    LOG_DEBUG << "Bytes read: " << bytes_read;

    // Gracefully close the socket
    beast::error_code ec;
    std::ignore = stream.socket().shutdown(tcp::socket::shutdown_both, ec);
    if (ec && ec != beast::errc::not_connected) {
        LOG_DEBUG << "Socket shutdown: " << ec.message();
    }

    return res;
}

} // anonymous namespace

namespace miniflux {

/**
 * @brief Constructs MinifluxClient and initializes connection to Miniflux server
 * @param server_url Full URL to Miniflux server (e.g., https://miniflux.example.com)
 * @param api_key Miniflux API authentication token
 * @throws std::runtime_error if URL parsing or SSL setup fails
 */
MinifluxClient::MinifluxClient(std::string server_url, std::string api_key,
                               std::int32_t refresh_interval)
    : server_url_(std::move(server_url)),
      api_key_(std::move(api_key)),
      refresh_interval_seconds_(refresh_interval) {
    LOG_DEBUG << "Initializing MinifluxClient with Boost.Beast";
    LOG_DEBUG << "Server URL: " << server_url_;
    LOG_DEBUG << "OpenSSL version: " << OPENSSL_VERSION_TEXT;

    try {
        setupClient();
    } catch (const std::runtime_error& e) {
        LOG_ERROR << "Failed to initialize MinifluxClient: " << e.what();
        throw; // Re-throw to prevent construction of invalid object
    } catch (const std::exception& e) {
        LOG_ERROR << "Unexpected error during MinifluxClient initialization: " << e.what();
        throw std::runtime_error(std::format("Failed to initialize MinifluxClient: {}", e.what()));
    }
}

/**
 * @brief Disables SSL certificate verification (use only for testing)
 * @warning This makes connections insecure - only use with self-signed certificates in dev/test
 * environments
 */
void MinifluxClient::disableSSLVerification() {
    verify_ssl_ = false;
    LOG_WARNING << "SSL verification disabled - use only for testing!";

    // Recreate SSL context without verification
    if (is_https_ && ssl_ctx_) {
        ssl_ctx_->set_verify_mode(ssl::verify_none);
    }
}

/**
 * @brief Parses server URL into host, port, and scheme components
 * @param url Full URL string to parse
 * @throws std::runtime_error if URL format is invalid
 */
void MinifluxClient::parseUrl(const std::string& url) noexcept(false) {
    // Remove trailing slash
    std::string clean_url = url;
    if (clean_url.ends_with('/')) {
        clean_url.pop_back();
    }

    // Parse URL using regex
    std::regex url_regex(R"(^(https?)://([^:/]+)(?::(\d+))?(.*)$)");
    std::smatch match;

    if (std::regex_match(clean_url, match, url_regex)) {
        std::string scheme = match[1].str();
        host_ = match[2].str();
        std::string port_str = match[3].str();

        is_https_ = (scheme == "https");

        if (port_str.empty()) {
            port_ = is_https_ ? "443" : "80";
        } else {
            port_ = port_str;
        }

        LOG_DEBUG << "Parsed URL:";
        LOG_DEBUG << "  Scheme: " << scheme;
        LOG_DEBUG << "  Host: " << host_;
        LOG_DEBUG << "  Port: " << port_;
        LOG_DEBUG << "  HTTPS: " << (is_https_ ? "yes" : "no");
    } else {
        throw std::runtime_error("Invalid URL format: " + url);
    }
}

/**
 * @brief Initializes I/O context and SSL context for HTTP/HTTPS connections
 * @throws std::runtime_error if URL parsing, I/O context creation, or SSL setup fails
 */
void MinifluxClient::setupClient() noexcept(false) {
    // Parse the URL
    try {
        parseUrl(server_url_);
    } catch (const std::regex_error& e) {
        std::string error_msg =
            std::format("Regex error while parsing URL '{}': {}", server_url_, e.what());
        LOG_ERROR << error_msg;
        throw std::runtime_error(error_msg);
    } catch (const std::runtime_error& e) {
        std::string error_msg =
            std::format("Failed to parse server URL '{}': {}", server_url_, e.what());
        LOG_ERROR << error_msg;
        throw std::runtime_error(error_msg);
    } catch (const std::exception& e) {
        std::string error_msg =
            std::format("Unexpected error parsing URL '{}': {}", server_url_, e.what());
        LOG_ERROR << error_msg;
        throw std::runtime_error(error_msg);
    }

    // Create io_context
    try {
        ioc_ = std::make_unique<net::io_context>();
    } catch (const std::exception& e) {
        std::string error_msg = std::format("Failed to create I/O context: {}", e.what());
        LOG_ERROR << error_msg;
        throw std::runtime_error(error_msg);
    }

    // Setup SSL context for HTTPS
    if (is_https_) {
        try {
            ssl_ctx_ = std::make_unique<ssl::context>(ssl::context::tlsv12_client);

            // Load default CA certificates
            ssl_ctx_->set_default_verify_paths();

            if (verify_ssl_) {
                ssl_ctx_->set_verify_mode(ssl::verify_peer);
            } else {
                ssl_ctx_->set_verify_mode(ssl::verify_none);
            }
        } catch (const boost::system::system_error& e) {
            std::string error_msg = std::format("Failed to setup SSL context: {} (error code: {})",
                                                e.what(), e.code().value());
            LOG_ERROR << error_msg;
            throw std::runtime_error(error_msg);
        } catch (const std::exception& e) {
            std::string error_msg = std::format("Failed to setup SSL context: {}", e.what());
            LOG_ERROR << error_msg;
            throw std::runtime_error(error_msg);
        }
    }

    LOG_DEBUG << "Boost.Beast client configured successfully";
    LOG_DEBUG << "  Protocol: " << (is_https_ ? "HTTPS (SSL/TLS)" : "HTTP");
    LOG_DEBUG << "  Host: " << host_;
    LOG_DEBUG << "  Port: " << port_;
}

/**
 * @brief Builds HTTP request with headers and body
 * @param method HTTP verb (GET, POST, PUT, DELETE)
 * @param path API endpoint path
 * @param body Request body content
 * @return Configured HTTP request object
 */
MinifluxClient::HttpRequest MinifluxClient::buildHttpRequest(HttpVerb method, PathRef path,
                                                             BodyRef body) {
    HttpRequest req{method, path(), 11};
    req.set(http::field::host, host_);
    req.set(http::field::user_agent, "miniflux-tui/1.0 (Boost.Beast)");
    req.set("X-Auth-Token", api_key_);
    req.set(http::field::content_type, "application/json");
    req.set(http::field::accept, "application/json");

    if (!body().empty()) {
        req.body() = body();
        req.prepare_payload();
        LOG_DEBUG << "Request body: " << body();
    }

    LOG_DEBUG << "Request Headers:";
    LOG_DEBUG << "  X-Auth-Token: " << api_key_.substr(0, 8) << "...";
    LOG_DEBUG << "  Content-Type: application/json";
    LOG_DEBUG << "  User-Agent: miniflux-tui/1.0 (Boost.Beast)";

    return req;
}

/**
 * @brief Executes HTTPS request with SSL/TLS
 * @param req HTTP request to send
 * @param results DNS resolution results for connection
 * @return Result containing HTTP response or error
 */
Result<MinifluxClient::HttpResponse>
MinifluxClient::executeHttpsRequest(const HttpRequest& req, const TcpResults& results) {
    return executeHttpsRequestImpl(*ioc_, *ssl_ctx_, host_, req, results, kStandardRequestTimeout);
}

/**
 * @brief Executes plain HTTP request
 * @param req HTTP request to send
 * @param results DNS resolution results for connection
 * @return Result containing HTTP response or error
 */
Result<MinifluxClient::HttpResponse> MinifluxClient::executeHttpRequest(const HttpRequest& req,
                                                                        const TcpResults& results) {
    return executeHttpRequestImpl(*ioc_, req, results, kStandardRequestTimeout);
}

/**
 * @brief Validates HTTP status code and returns error if invalid
 * @param status HTTP status code
 * @param path Request path for error messages
 * @param res HTTP response for additional error context
 * @return Optional error if status indicates failure, nullopt if success
 */
std::optional<Error> MinifluxClient::validateHttpStatus(std::int32_t status, PathRef path,
                                                        const HttpResponse& res) noexcept {
    if (status == kHttpUnauthorized) {
        LOG_ERROR << "Authentication failed (401)";
        LOG_ERROR << "- Check if API key is correct";
        LOG_ERROR << "- API key starts with: " << api_key_.substr(0, 8) << "...";
        return createError(ErrorCode::AuthenticationError,
                           "Authentication failed. Check your API key.", kHttpUnauthorized);
    }

    if (status == kHttpNotFound) {
        LOG_ERROR << "Resource not found (404)";
        LOG_ERROR << "- Path: " << path();
        LOG_ERROR << "- Full URL: " << server_url_ << path();
        return createError(ErrorCode::NotFound, std::format("Resource not found: {}", path()),
                           kHttpNotFound);
    }

    if (status >= kHttpBadRequest && status < kHttpInternalServerError) {
        LOG_ERROR << "Client error (" << status << ")";
        LOG_ERROR << "Response body: " << res.body();
        return createError(ErrorCode::ServerError,
                           std::format("Client error ({}): {}", status, res.body()), status);
    }

    if (status >= kHttpInternalServerError) {
        LOG_ERROR << "Server error (" << status << ")";
        return createError(ErrorCode::ServerError, std::format("Server error: {}", status), status);
    }

    return std::nullopt;
}

/**
 * @brief Parses HTTP response body as JSON
 * @param res HTTP response to parse
 * @return Result containing parsed JSON or error
 */
Result<nlohmann::json> MinifluxClient::parseJsonResponse(const HttpResponse& res) {
    auto status = res.result_int();

    // Handle 204 No Content
    if (status == kHttpNoContent) {
        LOG_DEBUG << "No content response (204)";
        return nlohmann::json::object();
    }

    LOG_DEBUG << "Parsing JSON response...";

    try {
        auto json = nlohmann::json::parse(res.body());
        LOG_DEBUG << "JSON parsed successfully";
        return json;
    } catch (const nlohmann::json::exception& e) {
        LOG_ERROR << "JSON parse error: " << e.what();
        LOG_ERROR << "Response body: " << res.body().substr(0, 200);
        return std::unexpected(
            createError(ErrorCode::ParseError, std::format("JSON parse error: {}", e.what())));
    }
}

/**
 * @brief Generates troubleshooting message for common network errors
 * @param ec Boost error code from network operation
 * @return Formatted troubleshooting message string
 */
std::string MinifluxClient::generateTroubleshootingMessage(const BoostErrorCode& ec) const {
    if (ec.category() == net::error::get_ssl_category()) {
        return R"(
SSL/TLS Connection Failed - Possible causes:
  1. Server uses self-signed certificate
  2. Certificate has expired
  3. Hostname doesn't match certificate
  4. Unsupported TLS version

Solutions:
  - For testing with self-signed cert, disable verification:
    client.disableSSLVerification();

  - Check certificate manually:
    openssl s_client -connect <host>:<port> -showcerts
)";
    }

    if (ec == net::error::host_not_found) {
        return std::format(R"(
Host Not Found:
  - Verify the hostname is correct: {}
  - Check DNS settings
  - Try using IP address directly
)",
                           host_);
    }

    if (ec == net::error::connection_refused) {
        return std::format(R"(
Connection Refused:
  - Server may not be running
  - Check if port {} is correct
  - Firewall may be blocking connection
)",
                           port_);
    }

    if (ec == net::error::timed_out) {
        return R"(
Connection Timeout:
  - Server is not responding
  - Network is slow or unstable
  - Firewall is blocking connection
)";
    }

    return "";
}

/**
 * @brief Logs request start information
 * @param method HTTP method being used
 * @param path API endpoint path
 */
void MinifluxClient::logRequestStart(const std::string& method, PathRef path) const {
    LOG_DEBUG << "===== NEW REQUEST =====";
    LOG_DEBUG << "Method: " << method;
    LOG_DEBUG << "Path: " << path();
    LOG_DEBUG << "Full URL: " << server_url_ << path();
}

/**
 * @brief Logs response details
 * @param res HTTP response received
 */
void MinifluxClient::logResponseReceived(const HttpResponse& res) {
    LOG_DEBUG << "===== RESPONSE RECEIVED =====";
    LOG_DEBUG << "Status Code: " << res.result_int();
    LOG_DEBUG << "Status Reason: " << res.reason();
    LOG_DEBUG << "Body Length: " << res.body().length() << " bytes";

    LOG_TRACE << "Response Headers:";
    for (const auto& field : res) {
        LOG_TRACE << "  " << field.name_string() << ": " << field.value();
    }

    if (res.body().length() < 500) {
        LOG_TRACE << "Response Body: " << res.body();
    } else {
        LOG_TRACE << "Response Body (first 500 chars): " << res.body().substr(0, 500) << "...";
    }
}

/**
 * @brief Handles system errors and creates appropriate error response
 * @param e System error caught during request
 * @return Error object with diagnostic information
 */
Error MinifluxClient::handleSystemError(const boost::system::system_error& e) const {
    LOG_ERROR << "===== REQUEST FAILED =====";
    LOG_ERROR << "Boost.Beast error: " << e.what();
    LOG_ERROR << "Error code: " << e.code().value();
    LOG_ERROR << "Category: " << e.code().category().name();

    std::string troubleshooting = generateTroubleshootingMessage(e.code());
    if (!troubleshooting.empty()) {
        LOG_ERROR << troubleshooting;
    }

    return createError(ErrorCode::NetworkError, std::format("Connection error: {}", e.what()));
}

/**
 * @brief Sends HTTP request to Miniflux API and returns JSON response
 * @param method HTTP method (GET, POST, PUT, DELETE)
 * @param path API endpoint path (e.g., /v1/feeds)
 * @param body Request body for POST/PUT requests (empty for GET/DELETE)
 * @return Result containing JSON response or error details
 */
Result<nlohmann::json> MinifluxClient::makeRequest(const std::string& method, PathRef path,
                                                   BodyRef body) {
    logRequestStart(method, path);

    try {
        // Resolve DNS
        tcp::resolver resolver(*ioc_);
        auto const results = resolver.resolve(host_, port_);
        LOG_DEBUG << "DNS resolved successfully";

        // Parse HTTP method
        auto http_method_opt = parseHttpMethod(method);
        if (!http_method_opt.has_value()) {
            return std::unexpected(createError(ErrorCode::Unknown,
                                               std::format("Unsupported HTTP method: {}", method)));
        }

        // Build and execute HTTP request
        auto req = buildHttpRequest(http_method_opt.value(), path, body);
        auto res_result =
            is_https_ ? executeHttpsRequest(req, results) : executeHttpRequest(req, results);

        if (!res_result) {
            return std::unexpected(res_result.error());
        }

        auto& res = res_result.value();
        logResponseReceived(res);

        // Validate HTTP status
        if (auto error_opt = validateHttpStatus(static_cast<int>(res.result_int()), path, res)) {
            return std::unexpected(*error_opt);
        }

        // Parse and return JSON response
        return parseJsonResponse(res);

    } catch (const boost::system::system_error& e) {
        return std::unexpected(handleSystemError(e));
    } catch (const std::exception& e) {
        LOG_ERROR << "Exception during request: " << e.what();
        return std::unexpected(
            createError(ErrorCode::NetworkError, std::format("Network exception: {}", e.what())));
    }
}

/**
 * @brief Creates Error object with code, message, and optional HTTP status
 * @param code Error category code
 * @param message Descriptive error message
 * @param status HTTP status code (default: 0)
 * @return Constructed Error object
 */
Error MinifluxClient::createError(ErrorCode code, const std::string& message, std::int32_t status) {
    return Error{.code = code, .message = message, .http_status = status};
}

/**
 * @brief Checks if Miniflux server is reachable and healthy
 * @return Result containing true if server returns 200 OK, error otherwise
 */
Result<bool> MinifluxClient::healthCheck() {
    LOG_DEBUG << "Performing health check...";

    try {
        // Resolve server hostname to IP address
        tcp::resolver resolver(*ioc_);
        auto const results = resolver.resolve(host_, port_);

        // Build minimal GET request to /healthcheck endpoint (no authentication required)
        http::request<http::empty_body> req{http::verb::get, "/healthcheck", 11};
        req.set(http::field::host, host_);
        req.set(http::field::user_agent, "miniflux-tui/1.0 (Boost.Beast)");

        // Execute request using generic implementation with health check timeout
        Result<HttpResponse> res_result;
        if (is_https_) {
            res_result =
                executeHttpsRequestImpl(*ioc_, *ssl_ctx_, host_, req, results, kHealthCheckTimeout);
        } else {
            res_result = executeHttpRequestImpl(*ioc_, req, results, kHealthCheckTimeout);
        }

        if (!res_result) {
            return std::unexpected(res_result.error());
        }

        auto& res = res_result.value();

        // Health check succeeds only with HTTP 200 OK
        if (res.result_int() == kHttpOk) {
            LOG_DEBUG << "Health check response: " << res.body();
            return true;
        }

        // Any non-200 status indicates unhealthy server
        return std::unexpected(
            createError(ErrorCode::ServerError,
                        std::format("Health check returned status {}", res.result_int()),
                        static_cast<int>(res.result_int())));

    } catch (const std::exception& e) {
        // Network errors, timeouts, or connection failures
        return std::unexpected(
            createError(ErrorCode::NetworkError, std::format("Health check failed: {}", e.what())));
    }
}

/**
 * @brief Retrieves current authenticated user information
 * @return Result containing user JSON data or error
 */
Result<nlohmann::json> MinifluxClient::getCurrentUser() {
    std::string path = "/v1/me";
    return makeRequest("GET", PathRef{path});
}

/**
 * @brief Parses JSON object into Category struct
 * @param j JSON object containing category data
 * @return Populated Category struct
 */
Category MinifluxClient::parseCategory(const nlohmann::json& j) {
    Category cat;
    cat.id = j.value("id", 0);
    cat.user_id = j.value("user_id", 0);
    cat.title = j.value("title", "");
    cat.hide_globally = j.value("hide_globally", false);
    cat.feed_count = j.value("feed_count", 0);
    cat.total_unread = j.value("total_unread", 0);
    return cat;
}

/**
 * @brief Parses JSON object into Feed struct with nested category and icon
 * @param j JSON object containing feed data
 * @return Populated Feed struct
 */
Feed MinifluxClient::parseFeed(const nlohmann::json& j) {
    Feed feed;
    feed.id = j.value("id", 0);
    feed.user_id = j.value("user_id", 0);
    feed.title = j.value("title", "");
    feed.site_url = j.value("site_url", "");
    feed.feed_url = j.value("feed_url", "");
    feed.checked_at = j.value("checked_at", "");
    feed.parsing_error_count = j.value("parsing_error_count", 0);
    feed.disabled = j.value("disabled", false);

    // Parse category
    if (j.contains("category") && j["category"].is_object()) {
        feed.category = parseCategory(j["category"]);
    }

    // Parse icon
    if (j.contains("icon") && j["icon"].is_object() && !j["icon"].is_null()) {
        FeedIcon icon{.feed_id = j["icon"].value("feed_id", 0),
                      .icon_id = j["icon"].value("icon_id", 0)};
        feed.icon = icon;
    }

    return feed;
}

/**
 * @brief Fetches all feed categories from server
 * @param include_counts If true, includes feed counts and unread counts for each category
 * @return Result containing vector of categories or error
 */
Result<std::vector<Category>> MinifluxClient::getCategories(bool include_counts) {
    std::string path = "/v1/categories";
    if (include_counts) {
        path += "?counts=true";
    }

    auto result = makeRequest("GET", PathRef{path});
    if (!result) {
        return std::unexpected(result.error());
    }

    try {
        std::vector<Category> categories;
        for (const auto& item : result.value()) {
            categories.push_back(parseCategory(item));
        }
        return categories;
    } catch (const std::exception& e) {
        return std::unexpected(createError(
            ErrorCode::ParseError, std::format("Failed to parse categories: {}", e.what())));
    }
}

/**
 * @brief Fetches all feeds subscribed by the user
 * @return Result containing vector of feeds or error
 */
Result<std::vector<Feed>> MinifluxClient::getFeeds() {
    std::string path = "/v1/feeds";
    auto result = makeRequest("GET", PathRef{path});
    if (!result) {
        return std::unexpected(result.error());
    }

    try {
        std::vector<Feed> feeds;
        for (const auto& item : result.value()) {
            feeds.push_back(parseFeed(item));
        }
        return feeds;
    } catch (const std::exception& e) {
        return std::unexpected(
            createError(ErrorCode::ParseError, std::format("Failed to parse feeds: {}", e.what())));
    }
}

/**
 * @brief Fetches all feeds belonging to a specific category
 * @param category_id ID of the category to query
 * @return Result containing vector of feeds or error
 */
Result<std::vector<Feed>> MinifluxClient::getCategoryFeeds(std::int32_t category_id) {
    auto path = std::format("/v1/categories/{}/feeds", category_id);
    auto result = makeRequest("GET", PathRef{path});
    if (!result) {
        return std::unexpected(result.error());
    }

    try {
        std::vector<Feed> feeds;
        for (const auto& item : result.value()) {
            feeds.push_back(parseFeed(item));
        }
        return feeds;
    } catch (const std::exception& e) {
        return std::unexpected(
            createError(ErrorCode::ParseError, std::format("Failed to parse feeds: {}", e.what())));
    }
}

/**
 * @brief Fetches read/unread entry counts for all feeds
 * @return Result containing FeedCounters with read and unread counts mapped by feed ID, or
 * error
 */
Result<FeedCounters> MinifluxClient::getFeedCounters() {
    std::string path = "/v1/feeds/counters";
    auto result = makeRequest("GET", PathRef{path});
    if (!result) {
        return std::unexpected(result.error());
    }

    try {
        FeedCounters counters;

        // Parse reads
        if (result->contains("reads")) {
            for (const auto& [key, value] : result.value()["reads"].items()) {
                counters.reads[std::stoi(key)] = value.get<std::int32_t>();
            }
        }

        // Parse unreads
        if (result->contains("unreads")) {
            for (const auto& [key, value] : result.value()["unreads"].items()) {
                counters.unreads[std::stoi(key)] = value.get<std::int32_t>();
            }
        }

        return counters;
    } catch (const std::exception& e) {
        return std::unexpected(createError(ErrorCode::ParseError,
                                           std::format("Failed to parse counters: {}", e.what())));
    }
}

/**
 * @brief Parses JSON object into Entry struct with nested feed information
 * @param j JSON object containing entry data
 * @return Populated Entry struct
 */
Entry MinifluxClient::parseEntry(const nlohmann::json& j) {
    Entry entry;
    entry.id = j.value("id", 0);
    entry.user_id = j.value("user_id", 0);
    entry.feed_id = j.value("feed_id", 0);
    entry.title = j.value("title", "");
    entry.url = j.value("url", "");
    entry.author = j.value("author", "");
    entry.content = j.value("content", "");
    entry.published_at = j.value("published_at", "");
    entry.created_at = j.value("created_at", "");
    entry.status = j.value("status", "unread");
    entry.starred = j.value("starred", false);
    entry.reading_time = j.value("reading_time", 0);

    // Parse feed info
    if (j.contains("feed") && j["feed"].is_object()) {
        entry.feed = parseFeed(j["feed"]);
    }

    return entry;
}

/**
 * @brief Fetches entries from a specific feed with filtering and sorting
 * @param feed_id ID of the feed to query
 * @param status Entry status filter (e.g., "unread", "read", "removed")
 * @param limit Maximum number of entries to return
 * @param order Sort field (e.g., "published_at", "created_at")
 * @param direction Sort direction ("asc" or "desc")
 * @return Result containing EntriesResponse with total count and entry list, or error
 */
Result<EntriesResponse> MinifluxClient::getFeedEntries(std::int32_t feed_id,
                                                       const std::string& status, int limit,
                                                       const std::string& order,
                                                       const std::string& direction) {
    auto path = std::format("/v1/feeds/{}/entries?status={}&limit={}&order={}&direction={}",
                            feed_id, status, limit, order, direction);

    auto result = makeRequest("GET", PathRef{path});
    if (!result) {
        return std::unexpected(result.error());
    }

    try {
        EntriesResponse response;
        auto& json = result.value();

        response.total = json.value("total", 0);

        if (json.contains("entries") && json["entries"].is_array()) {
            for (const auto& item : json["entries"]) {
                response.entries.push_back(parseEntry(item));
            }
        }

        LOG_DEBUG << "Parsed " << response.entries.size() << " entries (total: " << response.total
                  << ")";

        return response;
    } catch (const std::exception& e) {
        return std::unexpected(createError(ErrorCode::ParseError,
                                           std::format("Failed to parse entries: {}", e.what())));
    }
}

/**
 * @brief Fetches a single entry by its ID
 * @param entry_id ID of the entry to retrieve
 * @return Result containing Entry object or error
 */
Result<Entry> MinifluxClient::getEntry(std::int32_t entry_id) {
    auto path = std::format("/v1/entries/{}", entry_id);
    auto result = makeRequest("GET", PathRef{path});
    if (!result) {
        return std::unexpected(result.error());
    }

    try {
        return parseEntry(result.value());
    } catch (const std::exception& e) {
        return std::unexpected(
            createError(ErrorCode::ParseError, std::format("Failed to parse entry: {}", e.what())));
    }
}

/**
 * @brief Updates status for multiple entries in a single request
 * @param entry_ids Vector of entry IDs to update
 * @param status New status to set (e.g., "read", "unread", "removed")
 * @return Result containing void on success or error
 */
Result<void> MinifluxClient::updateEntries(const std::vector<std::int32_t>& entry_ids,
                                           const std::string& status) {
    nlohmann::json body;
    body["entry_ids"] = entry_ids;
    body["status"] = status;

    std::string path = "/v1/entries";
    auto result = makeRequest("PUT", PathRef{path}, BodyRef{body.dump()});
    if (!result) {
        return std::unexpected(result.error());
    }

    return {};
}

/**
 * @brief Toggles bookmark/star status for an entry
 * @param entry_id ID of the entry to toggle
 * @return Result containing void on success or error
 */
Result<void> MinifluxClient::toggleEntryBookmark(std::int32_t entry_id) {
    auto path = std::format("/v1/entries/{}/bookmark", entry_id);
    auto result = makeRequest("PUT", PathRef{path});
    if (!result) {
        return std::unexpected(result.error());
    }

    return {};
}

/**
 * @brief Fetches initial dashboard data (categories, feeds, counters) in parallel
 * @return Result containing InitialData with all three datasets or error from first failure
 *
 * This method launches three concurrent requests using std::async to fetch:
 * - All categories
 * - All feeds
 * - Feed counters
 *
 * The requests execute in parallel, reducing total latency compared to sequential requests.
 * If any request fails, the error is propagated in the result.
 */
Result<InitialData> MinifluxClient::getInitialDataParallel() {
    LOG_DEBUG << "Fetching initial data in parallel (categories, feeds, counters)";

    // Launch async tasks for each request
    auto future_categories = std::async(std::launch::async, [this]() { return getCategories(); });

    auto future_feeds = std::async(std::launch::async, [this]() { return getFeeds(); });

    auto future_counters = std::async(std::launch::async, [this]() { return getFeedCounters(); });

    // Wait for all results
    auto categories_result = future_categories.get();
    auto feeds_result = future_feeds.get();
    auto counters_result = future_counters.get();

    // Check for errors and return first one encountered
    if (!categories_result) {
        LOG_ERROR << "Failed to fetch categories: " << categories_result.error().message;
        return std::unexpected(categories_result.error());
    }

    if (!feeds_result) {
        LOG_ERROR << "Failed to fetch feeds: " << feeds_result.error().message;
        return std::unexpected(feeds_result.error());
    }

    if (!counters_result) {
        LOG_ERROR << "Failed to fetch counters: " << counters_result.error().message;
        return std::unexpected(counters_result.error());
    }

    LOG_DEBUG << "Parallel fetch completed successfully";

    // Return bundled data
    return InitialData{.categories = std::move(*categories_result),
                       .feeds = std::move(*feeds_result),
                       .counters = std::move(*counters_result)};
}

/**
 * @brief Fetches initial data in parallel using Boost.Asio thread pool
 * @return Result containing InitialData bundle or error
 *
 * Alternative implementation using Boost.Asio thread pool instead of std::async.
 * This approach provides better thread management and resource control for
 * applications that need to execute many concurrent operations.
 *
 * Benefits over std::async:
 * - Controlled number of worker threads (avoids thread explosion)
 * - Better resource management for high-concurrency scenarios
 * - Integrated with Boost.Asio ecosystem
 * - More suitable for production environments with many parallel requests
 */
Result<InitialData> MinifluxClient::getInitialDataParallelThreadPool() {
    LOG_DEBUG << "Fetching initial data with thread pool (categories, feeds, counters)";

    // Create thread pool with hardware concurrency
    boost::asio::thread_pool pool(3);

    // Use promises to capture results from thread pool tasks
    std::promise<Result<std::vector<Category>>> categories_promise;
    std::promise<Result<std::vector<Feed>>> feeds_promise;
    std::promise<Result<FeedCounters>> counters_promise;

    auto categories_future = categories_promise.get_future();
    auto feeds_future = feeds_promise.get_future();
    auto counters_future = counters_promise.get_future();

    // Post tasks to thread pool
    boost::asio::post(
        pool, [this, &categories_promise]() { categories_promise.set_value(getCategories()); });

    boost::asio::post(pool, [this, &feeds_promise]() { feeds_promise.set_value(getFeeds()); });

    boost::asio::post(
        pool, [this, &counters_promise]() { counters_promise.set_value(getFeedCounters()); });

    // Wait for all tasks to complete
    auto categories_result = categories_future.get();
    auto feeds_result = feeds_future.get();
    auto counters_result = counters_future.get();

    // Wait for thread pool to finish all work
    pool.join();

    // Check for errors and return first one encountered
    if (!categories_result) {
        LOG_ERROR << "Failed to fetch categories: " << categories_result.error().message;
        return std::unexpected(categories_result.error());
    }

    if (!feeds_result) {
        LOG_ERROR << "Failed to fetch feeds: " << feeds_result.error().message;
        return std::unexpected(feeds_result.error());
    }

    if (!counters_result) {
        LOG_ERROR << "Failed to fetch counters: " << counters_result.error().message;
        return std::unexpected(counters_result.error());
    }

    LOG_DEBUG << "Thread pool fetch completed successfully";

    // Return bundled data
    return InitialData{.categories = std::move(*categories_result),
                       .feeds = std::move(*feeds_result),
                       .counters = std::move(*counters_result)};
}

/**
 * @brief Fetches entries from multiple feeds in parallel
 * @param feed_ids Vector of feed IDs to fetch entries from
 * @param status Entry status filter ("unread", "read", "removed")
 * @param limit Maximum number of entries per feed
 * @return Result containing vector of BatchEntriesResult or error from first failure
 *
 * This method launches concurrent requests for each feed, significantly reducing
 * total latency when loading entries from multiple feeds. Each feed is fetched
 * in a separate thread using std::async.
 *
 * Example: Loading entries from 5 feeds sequentially might take 500ms (5 * 100ms),
 * but parallel execution would take ~100ms (the time of the slowest request).
 */
Result<std::vector<BatchEntriesResult>>
MinifluxClient::getBatchFeedEntriesParallel(const std::vector<std::int32_t>& feed_ids,
                                            const std::string& status, std::int32_t limit) {
    if (feed_ids.empty()) {
        return std::vector<BatchEntriesResult>{};
    }

    LOG_DEBUG << std::format("Fetching entries from {} feeds in parallel", feed_ids.size());

    // Launch async tasks for each feed
    std::vector<std::future<std::pair<std::int32_t, Result<EntriesResponse>>>> futures;
    futures.reserve(feed_ids.size());

    for (const auto feed_id : feed_ids) {
        futures.push_back(std::async(std::launch::async, [this, feed_id, &status, limit]() {
            return std::make_pair(feed_id, getFeedEntries(feed_id, status, limit));
        }));
    }

    // Collect all results
    std::vector<BatchEntriesResult> results;
    results.reserve(feed_ids.size());

    for (auto& future : futures) {
        auto [feed_id, result] = future.get();

        if (!result) {
            LOG_ERROR << std::format("Failed to fetch entries for feed {}: {}", feed_id,
                                     result.error().message);
            return std::unexpected(result.error());
        }

        results.push_back(BatchEntriesResult{.feed_id = feed_id, .entries = std::move(*result)});
    }

    LOG_DEBUG << std::format("Parallel batch fetch completed successfully for {} feeds",
                             results.size());

    return results;
}

/**
 * @brief Destructor - ensures auto-refresh thread is stopped
 */
MinifluxClient::~MinifluxClient() {
    stopAutoRefresh();
}

/**
 * @brief Background refresh loop that periodically fetches data
 * @param callback Function to call with refreshed data
 */
void MinifluxClient::refreshLoop(RefreshCallback callback) {
    LOG_INFO << "Auto-refresh thread started with interval: " << refresh_interval_seconds_
             << " seconds";

    while (auto_refresh_running_.load()) {
        auto start_time = std::chrono::steady_clock::now();

        try {
            LOG_DEBUG << "Starting auto-refresh cycle";

            // Fetch initial data (categories, feeds, counters)
            auto initial_result = getInitialDataParallel();
            if (!initial_result) {
                LOG_ERROR << "Auto-refresh: Failed to fetch initial data: "
                          << initial_result.error().message;
                // Continue to next cycle despite error
                std::this_thread::sleep_for(std::chrono::seconds(refresh_interval_seconds_));
                continue;
            }

            // Extract feed IDs
            std::vector<std::int32_t> feed_ids;
            feed_ids.reserve(initial_result->feeds.size());
            for (const auto& feed : initial_result->feeds) {
                feed_ids.push_back(feed.id);
            }

            // Fetch entries for all feeds
            std::vector<BatchEntriesResult> entries;
            if (!feed_ids.empty()) {
                auto entries_result = getBatchFeedEntriesParallel(feed_ids, "unread", 100);
                if (!entries_result) {
                    LOG_ERROR << "Auto-refresh: Failed to fetch entries: "
                              << entries_result.error().message;
                    // Continue with partial data
                } else {
                    entries = std::move(*entries_result);
                }
            }

            // Create refresh data
            RefreshData refresh_data{.categories = std::move(initial_result->categories),
                                     .feeds = std::move(initial_result->feeds),
                                     .counters = std::move(initial_result->counters),
                                     .entries = std::move(entries)};

            // Queue the data for thread-safe access
            {
                std::lock_guard<std::mutex> lock(queue_mutex_);
                refresh_queue_.push(std::move(refresh_data));
            }
            queue_cv_.notify_one();

            // Call callback if provided
            if (callback) {
                try {
                    // Get a copy from the queue for the callback
                    std::lock_guard<std::mutex> lock(queue_mutex_);
                    if (!refresh_queue_.empty()) {
                        callback(refresh_queue_.back());
                    }
                } catch (const std::exception& e) {
                    LOG_ERROR << "Auto-refresh: Exception in callback: " << e.what();
                }
            }

            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::steady_clock::now() - start_time);
            LOG_DEBUG << "Auto-refresh cycle completed in " << elapsed.count() << " seconds";

        } catch (const std::exception& e) {
            LOG_ERROR << "Auto-refresh: Unexpected exception: " << e.what();
        }

        // Sleep for the remaining interval
        std::this_thread::sleep_for(std::chrono::seconds(refresh_interval_seconds_));
    }

    LOG_INFO << "Auto-refresh thread stopped";
}

/**
 * @brief Starts the auto-refresh background thread
 * @param callback Function to call with refreshed data
 */
void MinifluxClient::startAutoRefresh(RefreshCallback callback) {
    if (auto_refresh_running_.load()) {
        LOG_WARNING << "Auto-refresh is already running";
        return;
    }

    auto_refresh_running_.store(true);
    refresh_thread_ = std::make_unique<std::thread>(&MinifluxClient::refreshLoop, this, callback);
    LOG_INFO << "Auto-refresh started";
}

/**
 * @brief Stops the auto-refresh background thread
 */
void MinifluxClient::stopAutoRefresh() {
    if (!auto_refresh_running_.load()) {
        return;
    }

    LOG_INFO << "Stopping auto-refresh...";
    auto_refresh_running_.store(false);

    if (refresh_thread_ && refresh_thread_->joinable()) {
        refresh_thread_->join();
    }

    refresh_thread_.reset();
    LOG_INFO << "Auto-refresh stopped";
}

/**
 * @brief Check if auto-refresh is currently running
 * @return true if auto-refresh is active
 */
bool MinifluxClient::isAutoRefreshRunning() const {
    return auto_refresh_running_.load();
}

/**
 * @brief Get and remove the oldest queued refresh data
 * @return RefreshData from the queue
 */
RefreshData MinifluxClient::getQueuedRefreshData() {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    if (refresh_queue_.empty()) {
        return RefreshData{};
    }

    auto data = std::move(refresh_queue_.front());
    refresh_queue_.pop();
    return data;
}

/**
 * @brief Check if there is queued refresh data available
 * @return true if queue has data
 */
bool MinifluxClient::hasQueuedRefreshData() const {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    return !refresh_queue_.empty();
}

} // namespace miniflux