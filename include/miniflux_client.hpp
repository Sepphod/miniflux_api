#pragma once

#include <string>
#include <vector>
#include <optional>
#include <expected>
#include <memory>
#include <map>
#include <nlohmann/json.hpp>

// Enable OpenSSL support for httplib
#define CPPHTTPLIB_OPENSSL_SUPPORT
#include <httplib.h>

namespace miniflux {
    // Error handling
    enum class ErrorCode {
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
        int http_status;
    };

    // Domain models
    struct Category {
        int64_t id;
        int64_t user_id;
        std::string title;
        bool hide_globally;
        int feed_count = 0;
        int total_unread = 0;
    };

    struct FeedIcon {
        int32_t feed_id;
        int64_t icon_id;
    };

    struct Feed {
        int64_t id;
        int64_t user_id;
        std::string title;
        std::string site_url;
        std::string feed_url;
        std::string checked_at;
        int parsing_error_count;
        bool disabled;
        Category category;
        std::optional<FeedIcon> icon;
        int unread_count = 0;
    };

    struct FeedCounters {
        std::map<int64_t, int> reads;
        std::map<int64_t, int> unreads;
    };

// Nach der Feed-Struktur hinzufügen:

struct Entry {
    int64_t id;
    int64_t user_id;
    int64_t feed_id;
    std::string title;
    std::string url;
    std::string author;
    std::string content;
    std::string published_at;
    std::string created_at;
    std::string status;  // "read", "unread", "removed"
    bool starred;
    int reading_time;
    Feed feed;  // Contains feed info
};

struct EntriesResponse {
    int total;
    std::vector<Entry> entries;
};

    // Result types using C++23 std::expected
    template<typename T>
    using Result = std::expected<T, Error>;

    class MinifluxClient {
    public:
        explicit MinifluxClient(std::string server_url, std::string api_key);

        ~MinifluxClient();

        // Disable copy, enable move
        MinifluxClient(const MinifluxClient &) = delete;

        MinifluxClient &operator=(const MinifluxClient &) = delete;

        MinifluxClient(MinifluxClient &&) noexcept;

        MinifluxClient &operator=(MinifluxClient &&) noexcept;

        // API Methods
        Result<std::vector<Category> > getCategories(bool include_counts = true);

        Result<std::vector<Feed> > getFeeds();

        Result<std::vector<Feed> > getCategoryFeeds(int64_t category_id);

        Result<FeedCounters> getFeedCounters();

        // Health check
        Result<bool> healthCheck();

        // Get current user info
        Result<nlohmann::json> getCurrentUser();

        // Debug and SSL configuration
        void enableDebugMode(bool enable = true);

        void disableSSLVerification();

        // Entry methods
        Result<EntriesResponse> getFeedEntries(
            int64_t feed_id,
            const std::string& status = "unread",
            int limit = 100,
            const std::string& order = "published_at",
            const std::string& direction = "desc"
        );

        Result<Entry> getEntry(int64_t entry_id);
        Result<void> updateEntries(const std::vector<int64_t>& entry_ids, const std::string& status);
        Result<void> toggleEntryBookmark(int64_t entry_id);

    private:
        std::string server_url_;
        std::string api_key_;
        std::unique_ptr<httplib::Client> client_; // Single client that handles both HTTP and HTTPS
        bool debug_mode_ = false;

        // Helper methods
        Result<nlohmann::json> makeRequest(
            const std::string &method,
            const std::string &path,
            const std::string &body = ""
        );

        void setupClient();

        // JSON parsing helpers
    Category parseCategory(const nlohmann::json& j);
    Feed parseFeed(const nlohmann::json& j);
    Error createError(ErrorCode code, const std::string& message, int status = 0);
        Entry parseEntry(const nlohmann::json& j);
};

} // namespace miniflux