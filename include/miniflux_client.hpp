#ifndef MINIFLUX_CLIENT_HPP
#define MINIFLUX_CLIENT_HPP

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <nlohmann/json.hpp>
#include <optional>
#include <queue>
#include <string>
#include <thread>
#include <vector>

// Boost.Beast and Boost.Asio for HTTP/HTTPS
#include <boost/asio/connect.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/ssl/error.hpp>
#include <boost/asio/ssl/stream.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/ssl.hpp>
#include <boost/beast/version.hpp>

#include "helper.hpp"

namespace miniflux {
// Error handling
enum class ErrorCode : std::int8_t {
    NetworkError,
    AuthenticationError,
    ServerError,
    ParseError,
    NotFound,
    Unknown
};

struct Error {
    ErrorCode code;
    std::string message;
    std::int32_t http_status;
};

// Domain models
struct Category {
    std::int32_t id;
    std::int32_t user_id;
    std::string title;
    bool hide_globally;
    std::int32_t feed_count;
    std::int32_t total_unread;
};

struct FeedIcon {
    int32_t feed_id;
    std::int32_t icon_id;
};

struct Feed {
    std::int32_t id;
    std::int32_t user_id;
    std::string title;
    std::string site_url;
    std::string feed_url;
    std::string checked_at;
    std::int32_t parsing_error_count;
    bool disabled;
    Category category;
    std::optional<FeedIcon> icon;
};

struct FeedCounters {
    std::map<std::int32_t, int> reads;
    std::map<std::int32_t, int> unreads;
};

// Nach der Feed-Struktur hinzufügen:

struct Entry {
    std::int32_t id;
    std::int32_t user_id;
    std::int32_t feed_id;
    std::string title;
    std::string url;
    std::string author;
    std::string content;
    std::string published_at;
    std::string created_at;
    std::string status; // "read", "unread", "removed"
    bool starred;
    std::int32_t reading_time;
    Feed feed; // Contains feed info
};

struct EntriesResponse {
    std::int32_t total;
    std::vector<Entry> entries;
};

// Batch entries result for parallel fetching
struct BatchEntriesResult {
    std::int32_t feed_id{};
    EntriesResponse entries;
};

// Bundled data structure for parallel requests
struct InitialData {
    std::vector<Category> categories;
    std::vector<Feed> feeds;
    FeedCounters counters;
};

// Complete refresh data including entries
struct RefreshData {
    std::vector<Category> categories;
    std::vector<Feed> feeds;
    FeedCounters counters;
    std::vector<BatchEntriesResult> entries;
};

// Result types using C++23 std::expected
template <typename T> using Result = std::expected<T, Error>;
using PathRef = helper::NamedType<const std::string&, struct PathParameter>;
using BodyRef = helper::NamedType<const std::string&, struct BodyParameter>;

class MinifluxClient {
public:
    // Type aliases for cleaner
    // method signatures
    using HttpRequest = boost::beast::http::request<boost::beast::http::string_body>;
    using HttpResponse = boost::beast::http::response<boost::beast::http::string_body>;
    using HttpVerb = boost::beast::http::verb;
    using TcpResults = boost::asio::ip::tcp::resolver::results_type;
    using IoContext = boost::asio::io_context;
    using SslContext = boost::asio::ssl::context;
    using BoostErrorCode = boost::system::error_code;
    using RefreshCallback = std::function<void(const RefreshData&)>;

    explicit MinifluxClient(std::string server_url, std::string api_key,
                            std::int32_t refresh_interval = 300);

    ~MinifluxClient();

    // Disable copy, enable move
    MinifluxClient(const MinifluxClient&) = delete;
    MinifluxClient& operator=(const MinifluxClient&) = delete;
    MinifluxClient(MinifluxClient&&) noexcept = delete;
    MinifluxClient& operator=(MinifluxClient&&) noexcept = delete;

    // API Methods
    Result<std::vector<Category>> getCategories(bool include_counts = true);

    Result<std::vector<Feed>> getFeeds();

    Result<std::vector<Feed>> getCategoryFeeds(std::int32_t category_id);

    Result<FeedCounters> getFeedCounters();

    // Parallel request methods
    Result<InitialData> getInitialDataParallel();
    Result<InitialData> getInitialDataParallelThreadPool();
    Result<std::vector<BatchEntriesResult>>
    getBatchFeedEntriesParallel(const std::vector<std::int32_t>& feed_ids,
                                const std::string& status = "unread", std::int32_t limit = 100);

    // Health check
    Result<bool> healthCheck();

    // Get current user info
    Result<nlohmann::json> getCurrentUser();

    // SSL configuration
    void disableSSLVerification();

    // Entry methods
    Result<EntriesResponse> getFeedEntries(std::int32_t feed_id,
                                           const std::string& status = "unread",
                                           std::int32_t limit = 100,
                                           const std::string& order = "published_at",
                                           const std::string& direction = "desc");

    Result<Entry> getEntry(std::int32_t entry_id);
    Result<void> updateEntries(const std::vector<std::int32_t>& entry_ids,
                               const std::string& status);
    Result<void> toggleEntryBookmark(std::int32_t entry_id);

    // Auto-refresh methods
    void startAutoRefresh(RefreshCallback callback);
    void stopAutoRefresh();
    [[nodiscard]] bool isAutoRefreshRunning() const;
    [[nodiscard]] RefreshData getQueuedRefreshData();
    [[nodiscard]] bool hasQueuedRefreshData() const;

private:
    std::string server_url_;
    std::string api_key_;
    std::string host_;
    std::string port_;
    bool is_https_{false};
    bool verify_ssl_{true};

    // Boost.Asio context
    std::unique_ptr<IoContext> ioc_;
    std::unique_ptr<SslContext> ssl_ctx_;

    // Auto-refresh state
    std::atomic<bool> auto_refresh_running_{false};
    std::unique_ptr<std::thread> refresh_thread_;
    std::int32_t refresh_interval_seconds_{300};
    std::queue<RefreshData> refresh_queue_;
    mutable std::mutex queue_mutex_;
    std::condition_variable queue_cv_;

    // Helper methods
    Result<nlohmann::json> makeRequest(const std::string& method, PathRef path,
                                       BodyRef body = BodyRef{""});

    void setupClient() noexcept(false);
    void parseUrl(const std::string& url) noexcept(false);

    // Request execution helpers
    HttpRequest buildHttpRequest(HttpVerb method, PathRef path, BodyRef body);

    Result<HttpResponse> executeHttpsRequest(const HttpRequest& req, const TcpResults& results);

    Result<HttpResponse> executeHttpRequest(const HttpRequest& req, const TcpResults& results);

    std::optional<Error> validateHttpStatus(std::int32_t status, PathRef path,
                                            const HttpResponse& res) noexcept;

    [[nodiscard]] static Result<nlohmann::json> parseJsonResponse(const HttpResponse& res);

    [[nodiscard]] std::string generateTroubleshootingMessage(const BoostErrorCode& ec) const;

    // Auto-refresh helper
    void refreshLoop(RefreshCallback callback);

    // Logging helpers
    void logRequestStart(const std::string& method, PathRef path) const;
    static void logResponseReceived(const HttpResponse& res);
    [[nodiscard]] Error handleSystemError(const boost::system::system_error& e) const;

    // JSON parsing helpers
    static Category parseCategory(const nlohmann::json& j);
    static Feed parseFeed(const nlohmann::json& j);
    static Error createError(ErrorCode code, const std::string& message, std::int32_t status = 0);
    static Entry parseEntry(const nlohmann::json& j);
};

} // namespace miniflux

#endif // MINIFLUX_CLIENT_HPP