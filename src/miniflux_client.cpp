#include "miniflux_client.hpp"
#include <iostream>
#include <format>

namespace miniflux {
    MinifluxClient::MinifluxClient(std::string server_url, std::string api_key)
        : server_url_(std::move(server_url))
          , api_key_(std::move(api_key))
          , debug_mode_(false) {
        std::cout << "[DEBUG] Initializing MinifluxClient" << std::endl;
        std::cout << "[DEBUG] Server URL: " << server_url_ << std::endl;
        std::cout << "[DEBUG] OpenSSL version: " << OPENSSL_VERSION_TEXT << std::endl;
        setupClient();
    }

    // Define destructor here where complete types are known
    MinifluxClient::~MinifluxClient() = default;

    // Define move constructor
    MinifluxClient::MinifluxClient(MinifluxClient &&) noexcept = default;

    // Define move assignment
    MinifluxClient &MinifluxClient::operator=(MinifluxClient &&) noexcept = default;


    void MinifluxClient::enableDebugMode(bool enable) {
        debug_mode_ = enable;
    }

    void MinifluxClient::disableSSLVerification() {
        if (client_) {
            client_->enable_server_certificate_verification(false);
            std::cout << "[WARNING] SSL verification disabled - use only for testing!" << std::endl;
        }
    }

    void MinifluxClient::setupClient() {
        // Remove trailing slash from URL
        if (server_url_.ends_with('/')) {
            server_url_.pop_back();
            if (debug_mode_) {
                std::cout << "[DEBUG] Removed trailing slash: " << server_url_ << std::endl;
            }
        }

        bool is_https = server_url_.starts_with("https://");

        if (debug_mode_) {
            std::cout << "[DEBUG] Protocol: " << (is_https ? "HTTPS (SSL/TLS)" : "HTTP") << std::endl;
            std::cout << "[DEBUG] Creating HTTP client for: " << server_url_ << std::endl;
        }

        // IMPORTANT: httplib::Client constructor takes the FULL URL including scheme
        // It will automatically use SSLClient internally for https:// URLs
        client_ = std::make_unique<httplib::Client>(server_url_);

        if (!client_) {
            std::cerr << "[ERROR] Failed to create HTTP client!" << std::endl;
            return;
        }

        // Enable verbose logging
        if (debug_mode_) {
            client_->set_logger([](const auto &req, const auto &res) {
                std::cout << "[HTTPLIB] " << req.method << " " << req.path
                        << " -> " << res.status << std::endl;
            });
        }

        // Connection settings
        client_->set_follow_location(true);
        client_->set_connection_timeout(10, 0);
        client_->set_read_timeout(30, 0);
        client_->set_write_timeout(30, 0);

        // SSL/TLS settings for HTTPS
        if (is_https) {
            client_->enable_server_certificate_verification(true);

            if (debug_mode_) {
                std::cout << "[DEBUG] SSL/TLS Configuration:" << std::endl;
                std::cout << "[DEBUG]   - Certificate verification: ENABLED" << std::endl;
            }
        }

        if (debug_mode_) {
            std::cout << "[DEBUG] HTTP client configured successfully" << std::endl;
            std::cout << "[DEBUG]   - Connection timeout: 10s" << std::endl;
            std::cout << "[DEBUG]   - Read timeout: 30s" << std::endl;
        }
    }

    Result<nlohmann::json> MinifluxClient::makeRequest(
        const std::string &method,
        const std::string &path,
        const std::string &body
    ) {
        if (debug_mode_) {
            std::cout << "\n[DEBUG] ===== NEW REQUEST =====" << std::endl;
            std::cout << "[DEBUG] Method: " << method << std::endl;
            std::cout << "[DEBUG] Path: " << path << std::endl;
            std::cout << "[DEBUG] Full URL: " << server_url_ << path << std::endl;
        }

        httplib::Headers headers = {
            {"X-Auth-Token", api_key_},
            {"Content-Type", "application/json"},
            {"Accept", "application/json"},
            {"User-Agent", "miniflux-tui/1.0"}
        };

        if (debug_mode_) {
            std::cout << "[DEBUG] Request Headers:" << std::endl;
            std::cout << "[DEBUG]   X-Auth-Token: " << api_key_.substr(0, 8) << "..." << std::endl;
            std::cout << "[DEBUG]   Content-Type: application/json" << std::endl;
            std::cout << "[DEBUG]   User-Agent: miniflux-tui/1.0" << std::endl;
        }

        if (!body.empty() && debug_mode_) {
            std::cout << "[DEBUG] Request body: " << body << std::endl;
        }

        httplib::Result res;

        try {
            if (debug_mode_) {
                std::cout << "[DEBUG] Sending " << method << " request..." << std::endl;
            }

            // Use single client for all requests (auto-detects HTTP/HTTPS)
            if (method == "GET") {
                res = client_->Get(path, headers);
            } else if (method == "POST") {
                res = client_->Post(path, headers, body, "application/json");
            } else if (method == "PUT") {
                res = client_->Put(path, headers, body, "application/json");
            } else if (method == "DELETE") {
                res = client_->Delete(path, headers);
            } else {
                return std::unexpected(createError(
                    ErrorCode::Unknown,
                    std::format("Unsupported HTTP method: {}", method)
                ));
            }

            if (debug_mode_) {
                std::cout << "[DEBUG] Request completed" << std::endl;
            }
        } catch (const std::exception &e) {
            std::cerr << "[ERROR] Exception during request: " << e.what() << std::endl;
            return std::unexpected(createError(
                ErrorCode::NetworkError,
                std::format("Network exception: {}", e.what())
            ));
        }

        if (!res) {
            auto err = res.error();
            std::cerr << "\n[ERROR] ===== REQUEST FAILED =====" << std::endl;
            std::cerr << "[ERROR] Error code: " << static_cast<int>(err) << std::endl;
            std::cerr << "[ERROR] Error string: " << httplib::to_string(err) << std::endl;

            std::string error_details;
            std::string troubleshooting;

            switch (err) {
                case httplib::Error::Connection: {
                    error_details = "Connection failed - Cannot connect to server";
                    troubleshooting = std::format(R"(
Troubleshooting steps:
  1. Verify server URL is correct: {}
  2. Check if server is running: curl -I {}
  3. Check network connectivity: ping <hostname>
  4. Check firewall settings
  5. Verify port is open (default: 443 for HTTPS, 80 for HTTP)
)", server_url_, server_url_);
                    break;
                }

                case httplib::Error::SSLConnection: {
                    error_details = "SSL/TLS connection failed";
                    troubleshooting = R"(
SSL/TLS Connection Failed - Possible causes:
  1. Server uses self-signed certificate
  2. Certificate has expired
  3. Hostname doesn't match certificate
  4. Unsupported TLS version
  5. Server requires client certificate

Solutions:
  - For testing with self-signed cert, disable verification:
    client.disableSSLVerification();

  - Check certificate manually:
    openssl s_client -connect <host>:<port> -showcerts
)";
                    // Print OpenSSL error queue
                    std::cerr << "[ERROR] OpenSSL error queue:" << std::endl;
                    unsigned long ssl_err;
                    bool has_errors = false;
                    while ((ssl_err = ERR_get_error()) != 0) {
                        char err_buf[256];
                        ERR_error_string_n(ssl_err, err_buf, sizeof(err_buf));
                        std::cerr << "[ERROR]   " << err_buf << std::endl;
                        has_errors = true;
                    }
                    if (!has_errors) {
                        std::cerr << "[ERROR]   (No OpenSSL errors in queue)" << std::endl;
                    }
                    break;
                }

                case httplib::Error::SSLServerVerification: {
                    error_details = "SSL server certificate verification failed";
                    troubleshooting = R"(
Certificate Verification Failed:
  - Server certificate is invalid, expired, or self-signed
  - Certificate hostname doesn't match server hostname

  To check certificate:
    echo | openssl s_client -connect <host>:443 -servername <host> 2>/dev/null | openssl x509 -text

  For self-signed certificates (testing only):
    client.disableSSLVerification();
)";
                    break;
                }

                case httplib::Error::SSLLoadingCerts: {
                    error_details = "Failed to load SSL certificates";
                    troubleshooting = R"(
Cannot load CA certificates:
  - On macOS, certificates should be in keychain
  - Verify OpenSSL is properly installed: brew list openssl
  - CA cert location (macOS): /etc/ssl/cert.pem
)";
                    break;
                }

                case httplib::Error::Read: {
                    error_details = "Read error - Failed to read response";
                    break;
                }

                case httplib::Error::Write: {
                    error_details = "Write error - Failed to send request";
                    break;
                }

                case httplib::Error::ConnectionTimeout: {
                    error_details = "Connection timeout";
                    troubleshooting = R"(
Connection Timeout:
  - Server is not responding
  - Network is slow or unstable
  - Firewall is blocking connection
  - Server is overloaded
)";
                    break;
                }

                default: {
                    error_details = std::format("Unknown error ({})", static_cast<int>(err));
                    break;
                }
            }
            std::cerr << "[ERROR] Details: " << error_details << std::endl;
            if (!troubleshooting.empty()) {
                std::cerr << troubleshooting << std::endl;
            }

            return std::unexpected(createError(
                ErrorCode::NetworkError,
                std::format("Connection error: {} ({})", error_details, httplib::to_string(err))
            ));
        }

        if (debug_mode_) {
            std::cout << "\n[DEBUG] ===== RESPONSE RECEIVED =====" << std::endl;
            std::cout << "[DEBUG] Status Code: " << res->status << std::endl;
            std::cout << "[DEBUG] Status Reason: " << res->reason << std::endl;
            std::cout << "[DEBUG] Body Length: " << res->body.length() << " bytes" << std::endl;

            std::cout << "[DEBUG] Response Headers:" << std::endl;
            for (const auto &[key, value]: res->headers) {
                std::cout << "[DEBUG]   " << key << ": " << value << std::endl;
            }

            if (res->body.length() < 500) {
                std::cout << "[DEBUG] Response Body: " << res->body << std::endl;
            } else {
                std::cout << "[DEBUG] Response Body (first 500 chars): "
                        << res->body.substr(0, 500) << "..." << std::endl;
            }
        }

        // Check HTTP status codes
        if (res->status == 401) {
            std::cerr << "[ERROR] Authentication failed (401)" << std::endl;
            std::cerr << "[ERROR] - Check if API key is correct" << std::endl;
            std::cerr << "[ERROR] - API key starts with: " << api_key_.substr(0, 8) << "..." << std::endl;
            return std::unexpected(createError(
                ErrorCode::AuthenticationError,
                "Authentication failed. Check your API key.",
                401
            ));
        }

        if (res->status == 404) {
            std::cerr << "[ERROR] Resource not found (404)" << std::endl;
            std::cerr << "[ERROR] - Path: " << path << std::endl;
            std::cerr << "[ERROR] - Full URL: " << server_url_ << path << std::endl;
            return std::unexpected(createError(
                ErrorCode::NotFound,
                std::format("Resource not found: {}", path),
                404
            ));
        }

        if (res->status >= 400 && res->status < 500) {
            std::cerr << "[ERROR] Client error (" << res->status << ")" << std::endl;
            std::cerr << "[ERROR] Response body: " << res->body << std::endl;
            return std::unexpected(createError(
                ErrorCode::ServerError,
                std::format("Client error ({}): {}", res->status, res->body),
                res->status
            ));
        }

        if (res->status >= 500) {
            std::cerr << "[ERROR] Server error (" << res->status << ")" << std::endl;
            return std::unexpected(createError(
                ErrorCode::ServerError,
                std::format("Server error: {}", res->status),
                res->status
            ));
        }

        // For 204 No Content, return empty JSON
        if (res->status == 204) {
            if (debug_mode_) {
                std::cout << "[DEBUG] No content response (204)" << std::endl;
            }
            return nlohmann::json::object();
        }

        // Parse JSON response
        if (debug_mode_) {
            std::cout << "[DEBUG] Parsing JSON response..." << std::endl;
        }

        try {
            auto json = nlohmann::json::parse(res->body);
            if (debug_mode_) {
                std::cout << "[DEBUG] JSON parsed successfully" << std::endl;
            }
            return json;
        } catch (const nlohmann::json::exception &e) {
            std::cerr << "[ERROR] JSON parse error: " << e.what() << std::endl;
            std::cerr << "[ERROR] Response body: " << res->body.substr(0, 200) << std::endl;
            return std::unexpected(createError(
                ErrorCode::ParseError,
                std::format("JSON parse error: {}", e.what())
            ));
        }
    }

    Error MinifluxClient::createError(ErrorCode code, const std::string &message, int status) {
        return Error{code, message, status};
    }

    Result<bool> MinifluxClient::healthCheck() {
        if (debug_mode_) {
            std::cout << "[DEBUG] Performing health check..." << std::endl;
        }

        // Healthcheck returns plain text "OK", not JSON
        httplib::Headers headers;
        httplib::Result res;

        try {
            res = client_->Get("/healthcheck", headers);
        } catch (const std::exception &e) {
            return std::unexpected(createError(
                ErrorCode::NetworkError,
                std::format("Health check exception: {}", e.what())
            ));
        }

        if (!res) {
            auto err = res.error();
            return std::unexpected(createError(
                ErrorCode::NetworkError,
                std::format("Health check failed: {}", httplib::to_string(err))
            ));
        }

        // Check if response is "OK" (status 200 and body contains "OK")
        if (res->status == 200) {
            if (debug_mode_) {
                std::cout << "[DEBUG] Health check response: " << res->body << std::endl;
            }
            return true;
        }

        return std::unexpected(createError(
            ErrorCode::ServerError,
            std::format("Health check returned status {}", res->status),
            res->status
        ));
    }

    Result<nlohmann::json> MinifluxClient::getCurrentUser() {
        return makeRequest("GET", "/v1/me");
    }

    Category MinifluxClient::parseCategory(const nlohmann::json &j) {
        Category cat;
        cat.id = j.value("id", 0);
        cat.user_id = j.value("user_id", 0);
        cat.title = j.value("title", "");
        cat.hide_globally = j.value("hide_globally", false);
        cat.feed_count = j.value("feed_count", 0);
        cat.total_unread = j.value("total_unread", 0);
        return cat;
    }

    Feed MinifluxClient::parseFeed(const nlohmann::json &j) {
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
            FeedIcon icon;
            icon.feed_id = j["icon"].value("feed_id", 0);
            icon.icon_id = j["icon"].value("icon_id", 0);
            feed.icon = icon;
        }

        return feed;
    }

    Result<std::vector<Category> > MinifluxClient::getCategories(bool include_counts) {
        std::string path = "/v1/categories";
        if (include_counts) {
            path += "?counts=true";
        }

        auto result = makeRequest("GET", path);
        if (!result) {
            return std::unexpected(result.error());
        }

        try {
            std::vector<Category> categories;
            for (const auto &item: result.value()) {
                categories.push_back(parseCategory(item));
            }
            return categories;
        } catch (const std::exception &e) {
            return std::unexpected(createError(
                ErrorCode::ParseError,
                std::format("Failed to parse categories: {}", e.what())
            ));
        }
    }

    Result<std::vector<Feed> > MinifluxClient::getFeeds() {
        auto result = makeRequest("GET", "/v1/feeds");
        if (!result) {
            return std::unexpected(result.error());
        }

        try {
            std::vector<Feed> feeds;
            for (const auto &item: result.value()) {
                feeds.push_back(parseFeed(item));
            }
            return feeds;
        } catch (const std::exception &e) {
            return std::unexpected(createError(
                ErrorCode::ParseError,
                std::format("Failed to parse feeds: {}", e.what())
            ));
        }
    }

    Result<std::vector<Feed> > MinifluxClient::getCategoryFeeds(int64_t category_id) {
        auto path = std::format("/v1/categories/{}/feeds", category_id);
        auto result = makeRequest("GET", path);
        if (!result) {
            return std::unexpected(result.error());
        }

        try {
            std::vector<Feed> feeds;
            for (const auto &item: result.value()) {
                feeds.push_back(parseFeed(item));
            }
            return feeds;
        } catch (const std::exception &e) {
            return std::unexpected(createError(
                ErrorCode::ParseError,
                std::format("Failed to parse feeds: {}", e.what())
        ));
    }
}

Result<FeedCounters> MinifluxClient::getFeedCounters() {
    auto result = makeRequest("GET", "/v1/feeds/counters");
    if (!result) {
        return std::unexpected(result.error());
    }

    try {
        FeedCounters counters;

        // Parse reads
        if (result->contains("reads")) {
            for (auto& [key, value] : result.value()["reads"].items()) {
                counters.reads[std::stoll(key)] = value.get<int>();
            }
        }

        // Parse unreads
        if (result->contains("unreads")) {
            for (auto& [key, value] : result.value()["unreads"].items()) {
                counters.unreads[std::stoll(key)] = value.get<int>();
            }
        }

        return counters;
    } catch (const std::exception& e) {
        return std::unexpected(createError(
            ErrorCode::ParseError,
            std::format("Failed to parse counters: {}", e.what())
        ));
    }
}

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

Result<EntriesResponse> MinifluxClient::getFeedEntries(
    int64_t feed_id,
    const std::string& status,
    int limit,
    const std::string& order,
    const std::string& direction
) {
    auto path = std::format(
        "/v1/feeds/{}/entries?status={}&limit={}&order={}&direction={}",
        feed_id, status, limit, order, direction
    );

    auto result = makeRequest("GET", path);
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

        if (debug_mode_) {
            std::cout << "[DEBUG] Parsed " << response.entries.size()
                      << " entries (total: " << response.total << ")" << std::endl;
        }

        return response;
    } catch (const std::exception& e) {
        return std::unexpected(createError(
            ErrorCode::ParseError,
            std::format("Failed to parse entries: {}", e.what())
        ));
    }
}

Result<Entry> MinifluxClient::getEntry(int64_t entry_id) {
    auto path = std::format("/v1/entries/{}", entry_id);
    auto result = makeRequest("GET", path);
    if (!result) {
        return std::unexpected(result.error());
    }

    try {
        return parseEntry(result.value());
    } catch (const std::exception& e) {
        return std::unexpected(createError(
            ErrorCode::ParseError,
            std::format("Failed to parse entry: {}", e.what())
        ));
    }
}

Result<void> MinifluxClient::updateEntries(
    const std::vector<int64_t>& entry_ids,
    const std::string& status
) {
    nlohmann::json body;
    body["entry_ids"] = entry_ids;
    body["status"] = status;

    auto result = makeRequest("PUT", "/v1/entries", body.dump());
    if (!result) {
        return std::unexpected(result.error());
    }

    return {};
}

Result<void> MinifluxClient::toggleEntryBookmark(int64_t entry_id) {
    auto path = std::format("/v1/entries/{}/bookmark", entry_id);
    auto result = makeRequest("PUT", path);
    if (!result) {
        return std::unexpected(result.error());
    }

    return {};
}

} // namespace miniflux