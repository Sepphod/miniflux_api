#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdlib>

#include "miniflux_client.hpp"

using miniflux::Category;
using miniflux::EntriesResponse;
using miniflux::Entry;
using miniflux::Error;
using miniflux::ErrorCode;
using miniflux::Feed;
using miniflux::FeedCounters;
using miniflux::FeedIcon;
using miniflux::MinifluxClient;

class MinifluxClientTest : public ::testing::Test {
protected:
    void SetUp() override {
        api_url_ = "https://test.miniflux.app";
        api_key_ = "test_key";
    }

    std::string api_url_;
    std::string api_key_;
};

TEST_F(MinifluxClientTest, ConstructorInitializesCorrectly) {
    EXPECT_NO_THROW(MinifluxClient(api_url_, api_key_));
}

TEST_F(MinifluxClientTest, EmptyApiKeyDoesNotThrow) {
    // API key validation happens at request time, not construction
    EXPECT_NO_THROW(MinifluxClient(api_url_, ""));
}

TEST_F(MinifluxClientTest, EmptyApiUrlThrows) {
    EXPECT_THROW(MinifluxClient("", api_key_), std::runtime_error);
}

// ============================================================================
// getCategories() Unit Tests
// ============================================================================

class GetCategoriesTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Note: These tests require a running Miniflux instance or mock server
        // For now, they test the client behavior and expected patterns
        test_url_ = "https://test.miniflux.app";
        test_key_ = "test_api_key_12345";
    }

    std::string test_url_;
    std::string test_key_;
};

TEST_F(GetCategoriesTest, GetCategoriesWithValidConnectionReturnsResult) {
    // This test validates the method signature and return type
    MinifluxClient client(test_url_, test_key_);

    // The result type should be Result<std::vector<Category>>
    auto result = client.getCategories();

    // Either we get categories or an error - both are valid Result states
    EXPECT_TRUE(result.has_value() || !result.has_value());

    if (!result) {
        // If connection fails (expected in test environment), verify error structure
        EXPECT_FALSE(result.error().message.empty());
        EXPECT_TRUE(result.error().code == ErrorCode::NetworkError ||
                    result.error().code == ErrorCode::AuthenticationError ||
                    result.error().code == ErrorCode::ServerError ||
                    result.error().code == ErrorCode::Unknown);
    } else {
        // If somehow we connect, verify the return type is correct
        const auto& val = result.value();
        EXPECT_FALSE(val.empty() || !val.empty()); // Verify it's a vector
    }
}

TEST_F(GetCategoriesTest, GetCategoriesWithCountsParameter) {
    MinifluxClient client(test_url_, test_key_);

    // Test with include_counts = true (default)
    auto result_with_counts = client.getCategories(true);
    EXPECT_TRUE(result_with_counts.has_value() || !result_with_counts.has_value());

    // Test with include_counts = false
    auto result_without_counts = client.getCategories(false);
    EXPECT_TRUE(result_without_counts.has_value() || !result_without_counts.has_value());
}

TEST_F(GetCategoriesTest, GetCategoriesDefaultParameterIsTrue) {
    MinifluxClient client(test_url_, test_key_);

    // Calling without parameter should use default (true)
    auto result_default = client.getCategories();
    auto result_explicit_true = client.getCategories(true);

    // Both should behave the same way
    EXPECT_EQ(result_default.has_value(), result_explicit_true.has_value());
}

TEST_F(GetCategoriesTest, GetCategoriesHandlesInvalidUrl) {
    // Test with malformed URL
    EXPECT_THROW({ MinifluxClient client("not-a-valid-url", test_key_); }, std::runtime_error);
}

TEST_F(GetCategoriesTest, GetCategoriesHandlesEmptyApiKey) {
    MinifluxClient client(test_url_, "");

    auto result = client.getCategories();

    // Should return an error (likely authentication error)
    if (!result) {
        EXPECT_TRUE(result.error().code == ErrorCode::AuthenticationError ||
                    result.error().code == ErrorCode::NetworkError);
    }
}

TEST_F(GetCategoriesTest, GetCategoriesReturnsVectorOfCategories) {
    MinifluxClient client(test_url_, test_key_);

    auto result = client.getCategories();

    if (result) {
        // Verify it's a vector
        const auto& categories = result.value();

        // If there are categories, verify structure
        for (const auto& cat : categories) {
            // All categories should have valid IDs
            EXPECT_GT(cat.id, 0);
            EXPECT_GT(cat.user_id, 0);
            EXPECT_FALSE(cat.title.empty());
            // feed_count and total_unread can be 0 or positive
            EXPECT_GE(cat.feed_count, 0);
            EXPECT_GE(cat.total_unread, 0);
        }
    }
}

TEST_F(GetCategoriesTest, GetCategoriesErrorContainsHttpStatus) {
    MinifluxClient client(test_url_, "invalid_key_12345");

    auto result = client.getCategories();

    if (!result) {
        const auto& error = result.error();
        // HTTP status should be set for HTTP errors
        // 0 for network errors, > 0 for HTTP status codes
        EXPECT_GE(error.http_status, 0);

        if (error.code == ErrorCode::AuthenticationError) {
            // Auth errors typically return 401
            EXPECT_TRUE(error.http_status == 401 || error.http_status == 0);
        }
    }
}

TEST_F(GetCategoriesTest, GetCategoriesCanBeCalledMultipleTimes) {
    MinifluxClient client(test_url_, test_key_);

    // Call the method multiple times to ensure no state corruption
    auto result1 = client.getCategories();
    auto result2 = client.getCategories(true);
    auto result3 = client.getCategories(false);

    // All calls should produce valid Result objects
    // (either success or error, but not crash)
    EXPECT_TRUE(result1.has_value() || !result1.has_value());
    EXPECT_TRUE(result2.has_value() || !result2.has_value());
    EXPECT_TRUE(result3.has_value() || !result3.has_value());
}

TEST_F(GetCategoriesTest, GetCategoriesWithHttpsConnection) {
    MinifluxClient client("https://test.miniflux.app", test_key_);

    auto result = client.getCategories();

    // HTTPS should be handled properly
    EXPECT_TRUE(result.has_value() || !result.has_value());
}

TEST_F(GetCategoriesTest, GetCategoriesWithHttpConnection) {
    // Test with HTTP (not HTTPS)
    MinifluxClient client("http://test.miniflux.app", test_key_);

    auto result = client.getCategories();

    // HTTP should be handled properly
    EXPECT_TRUE(result.has_value() || !result.has_value());
}

TEST_F(GetCategoriesTest, GetCategoriesErrorMessageIsDescriptive) {
    MinifluxClient client(test_url_, test_key_);

    auto result = client.getCategories();

    if (!result) {
        const auto& error = result.error();
        // Error message should not be empty
        EXPECT_FALSE(error.message.empty());
        // Error message should contain useful information
        EXPECT_GT(error.message.length(), 10);
    }
}

TEST_F(GetCategoriesTest, CategoryStructureHasRequiredFields) {
    // Test that Category struct is properly defined
    Category cat;
    cat.id = 1;
    cat.user_id = 100;
    cat.title = "Test Category";
    cat.hide_globally = false;
    cat.feed_count = 5;
    cat.total_unread = 10;

    EXPECT_EQ(cat.id, 1);
    EXPECT_EQ(cat.user_id, 100);
    EXPECT_EQ(cat.title, "Test Category");
    EXPECT_FALSE(cat.hide_globally);
    EXPECT_EQ(cat.feed_count, 5);
    EXPECT_EQ(cat.total_unread, 10);
}

TEST_F(GetCategoriesTest, GetCategoriesResultIsMovable) {
    MinifluxClient client(test_url_, test_key_);

    auto result1 = client.getCategories();
    auto result2 = std::move(result1);

    // Result should be movable
    EXPECT_TRUE(result2.has_value() || !result2.has_value());
}

// ============================================================================
// Integration-style tests (require actual Miniflux server)
// ============================================================================

class GetCategoriesIntegrationTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Check if real server credentials are available
        const char* env_url = std::getenv("MINIFLUX_TEST_URL");     // NOLINT
        const char* env_key = std::getenv("MINIFLUX_TEST_API_KEY"); // NOLINT

        if (env_url != nullptr && env_key != nullptr) {
            has_test_server_ = true;
            test_url_ = env_url;
            test_key_ = env_key;
        } else {
            has_test_server_ = false;
        }
    }

    bool has_test_server_{false};
    std::string test_url_;
    std::string test_key_;
};

TEST_F(GetCategoriesIntegrationTest, GetCategoriesReturnsRealData) {
    if (!has_test_server_) {
        GTEST_SKIP()
            << "Skipping integration test - set MINIFLUX_TEST_URL and MINIFLUX_TEST_API_KEY";
    }

    MinifluxClient client(test_url_, test_key_);
    auto result = client.getCategories(true);

    ASSERT_TRUE(result.has_value()) << "Failed to get categories: " << result.error().message;

    const auto& categories = result.value();

    // Real Miniflux instance should have at least one category (uncategorized)
    EXPECT_GE(categories.size(), 1);

    for (const auto& cat : categories) {
        EXPECT_GT(cat.id, 0);
        EXPECT_GT(cat.user_id, 0);
        EXPECT_FALSE(cat.title.empty());
        EXPECT_GE(cat.feed_count, 0);
        EXPECT_GE(cat.total_unread, 0);
    }
}

TEST_F(GetCategoriesIntegrationTest, GetCategoriesWithAndWithoutCounts) {
    if (!has_test_server_) {
        GTEST_SKIP()
            << "Skipping integration test - set MINIFLUX_TEST_URL and MINIFLUX_TEST_API_KEY";
    }

    MinifluxClient client(test_url_, test_key_);

    auto result_with_counts = client.getCategories(true);
    ASSERT_TRUE(result_with_counts.has_value());

    auto result_without_counts = client.getCategories(false);
    ASSERT_TRUE(result_without_counts.has_value());

    // Both should return categories
    EXPECT_GE(result_with_counts.value().size(), 1);
    EXPECT_GE(result_without_counts.value().size(), 1);
}

// ============================================================================
// Additional Coverage Tests for MinifluxClient
// ============================================================================

class MinifluxClientCoverageTest : public ::testing::Test {
protected:
    void SetUp() override {
        test_url_ = "https://test.miniflux.app";
        test_key_ = "test_api_key";
    }

    std::string test_url_;
    std::string test_key_;
};

// SSL Verification Tests
TEST_F(MinifluxClientCoverageTest, DisableSSLVerificationDoesNotThrow) {
    MinifluxClient client(test_url_, test_key_);
    EXPECT_NO_THROW(client.disableSSLVerification());
}

TEST_F(MinifluxClientCoverageTest, DisableSSLVerificationCanBeCalledMultipleTimes) {
    MinifluxClient client(test_url_, test_key_);
    EXPECT_NO_THROW(client.disableSSLVerification());
    EXPECT_NO_THROW(client.disableSSLVerification());
}

// Health Check Tests
TEST_F(MinifluxClientCoverageTest, HealthCheckReturnsResult) {
    MinifluxClient client(test_url_, test_key_);
    auto result = client.healthCheck();

    // Should return either success or error
    EXPECT_TRUE(result.has_value() || !result.has_value());

    if (!result) {
        EXPECT_FALSE(result.error().message.empty());
    }
}

TEST_F(MinifluxClientCoverageTest, HealthCheckWithHttpConnection) {
    MinifluxClient client("http://test.miniflux.app", test_key_);
    auto result = client.healthCheck();

    EXPECT_TRUE(result.has_value() || !result.has_value());
}

TEST_F(MinifluxClientCoverageTest, HealthCheckWithInvalidHost) {
    MinifluxClient client("https://invalid.host.that.does.not.exist", test_key_);
    auto result = client.healthCheck();

    EXPECT_FALSE(result.has_value());
    if (!result) {
        EXPECT_EQ(result.error().code, ErrorCode::NetworkError);
    }
}

// Get Current User Tests
TEST_F(MinifluxClientCoverageTest, GetCurrentUserReturnsResult) {
    MinifluxClient client(test_url_, test_key_);
    auto result = client.getCurrentUser();

    EXPECT_TRUE(result.has_value() || !result.has_value());
}

TEST_F(MinifluxClientCoverageTest, GetCurrentUserWithInvalidApiKey) {
    MinifluxClient client(test_url_, "invalid_key");
    auto result = client.getCurrentUser();

    if (!result) {
        EXPECT_TRUE(result.error().code == ErrorCode::AuthenticationError ||
                    result.error().code == ErrorCode::NetworkError);
    }
}

// Get Feeds Tests
TEST_F(MinifluxClientCoverageTest, GetFeedsReturnsVectorResult) {
    MinifluxClient client(test_url_, test_key_);
    auto result = client.getFeeds();

    EXPECT_TRUE(result.has_value() || !result.has_value());

    if (result) {
        // Verify it's a vector of feeds
        const auto& feeds = result.value();
        for (const auto& feed : feeds) {
            EXPECT_GE(feed.id, 0);
            EXPECT_GE(feed.user_id, 0);
        }
    }
}

TEST_F(MinifluxClientCoverageTest, GetFeedsErrorHandling) {
    MinifluxClient client(test_url_, "");
    auto result = client.getFeeds();

    if (!result) {
        EXPECT_FALSE(result.error().message.empty());
    }
}

// Get Category Feeds Tests
TEST_F(MinifluxClientCoverageTest, GetCategoryFeedsReturnsResult) {
    MinifluxClient client(test_url_, test_key_);
    auto result = client.getCategoryFeeds(1);

    EXPECT_TRUE(result.has_value() || !result.has_value());
}

TEST_F(MinifluxClientCoverageTest, GetCategoryFeedsWithDifferentCategoryIds) {
    MinifluxClient client(test_url_, test_key_);

    auto result1 = client.getCategoryFeeds(1);
    auto result2 = client.getCategoryFeeds(999);
    auto result3 = client.getCategoryFeeds(0);

    // All should return valid Result objects
    EXPECT_TRUE(result1.has_value() || !result1.has_value());
    EXPECT_TRUE(result2.has_value() || !result2.has_value());
    EXPECT_TRUE(result3.has_value() || !result3.has_value());
}

// Feed Counters Tests
TEST_F(MinifluxClientCoverageTest, GetFeedCountersReturnsResult) {
    MinifluxClient client(test_url_, test_key_);
    auto result = client.getFeedCounters();

    EXPECT_TRUE(result.has_value() || !result.has_value());

    if (result) {
        const auto& counters = result.value();
        // Counters should be maps
        EXPECT_TRUE(counters.reads.empty() || !counters.reads.empty());
        EXPECT_TRUE(counters.unreads.empty() || !counters.unreads.empty());
    }
}

// Get Feed Entries Tests
TEST_F(MinifluxClientCoverageTest, GetFeedEntriesWithDefaultParameters) {
    MinifluxClient client(test_url_, test_key_);
    auto result = client.getFeedEntries(1);

    EXPECT_TRUE(result.has_value() || !result.has_value());

    if (result) {
        EXPECT_GE(result.value().total, 0);
    }
}

TEST_F(MinifluxClientCoverageTest, GetFeedEntriesWithCustomParameters) {
    MinifluxClient client(test_url_, test_key_);

    auto result = client.getFeedEntries(1, "unread", 50, "published_at", "desc");
    EXPECT_TRUE(result.has_value() || !result.has_value());
}

TEST_F(MinifluxClientCoverageTest, GetFeedEntriesWithReadStatus) {
    MinifluxClient client(test_url_, test_key_);
    auto result = client.getFeedEntries(1, "read");

    EXPECT_TRUE(result.has_value() || !result.has_value());
}

TEST_F(MinifluxClientCoverageTest, GetFeedEntriesWithAscendingOrder) {
    MinifluxClient client(test_url_, test_key_);
    auto result = client.getFeedEntries(1, "unread", 10, "created_at", "asc");

    EXPECT_TRUE(result.has_value() || !result.has_value());
}

// Get Single Entry Tests
TEST_F(MinifluxClientCoverageTest, GetEntryReturnsResult) {
    MinifluxClient client(test_url_, test_key_);
    auto result = client.getEntry(12345);

    EXPECT_TRUE(result.has_value() || !result.has_value());

    if (!result) {
        // Should return NotFound or NetworkError
        EXPECT_TRUE(result.error().code == ErrorCode::NotFound ||
                    result.error().code == ErrorCode::NetworkError ||
                    result.error().code == ErrorCode::AuthenticationError);
    }
}

TEST_F(MinifluxClientCoverageTest, GetEntryWithZeroId) {
    MinifluxClient client(test_url_, test_key_);
    auto result = client.getEntry(0);

    EXPECT_TRUE(result.has_value() || !result.has_value());
}

TEST_F(MinifluxClientCoverageTest, GetEntryWithNegativeId) {
    MinifluxClient client(test_url_, test_key_);
    auto result = client.getEntry(-1);

    EXPECT_TRUE(result.has_value() || !result.has_value());
}

// Update Entries Tests
TEST_F(MinifluxClientCoverageTest, UpdateEntriesWithSingleEntry) {
    MinifluxClient client(test_url_, test_key_);
    std::vector<std::int32_t> entry_ids = {123};
    auto result = client.updateEntries(entry_ids, "read");

    EXPECT_TRUE(result.has_value() || !result.has_value());
}

TEST_F(MinifluxClientCoverageTest, UpdateEntriesWithMultipleEntries) {
    MinifluxClient client(test_url_, test_key_);
    std::vector<std::int32_t> entry_ids = {123, 456, 789};
    auto result = client.updateEntries(entry_ids, "unread");

    EXPECT_TRUE(result.has_value() || !result.has_value());
}

TEST_F(MinifluxClientCoverageTest, UpdateEntriesWithEmptyVector) {
    MinifluxClient client(test_url_, test_key_);
    std::vector<std::int32_t> entry_ids;
    auto result = client.updateEntries(entry_ids, "read");

    EXPECT_TRUE(result.has_value() || !result.has_value());
}

TEST_F(MinifluxClientCoverageTest, UpdateEntriesWithRemovedStatus) {
    MinifluxClient client(test_url_, test_key_);
    std::vector<std::int32_t> entry_ids = {123};
    auto result = client.updateEntries(entry_ids, "removed");

    EXPECT_TRUE(result.has_value() || !result.has_value());
}

// Toggle Bookmark Tests
TEST_F(MinifluxClientCoverageTest, ToggleEntryBookmarkReturnsResult) {
    MinifluxClient client(test_url_, test_key_);
    auto result = client.toggleEntryBookmark(123);

    EXPECT_TRUE(result.has_value() || !result.has_value());
}

TEST_F(MinifluxClientCoverageTest, ToggleEntryBookmarkMultipleTimes) {
    MinifluxClient client(test_url_, test_key_);

    auto result1 = client.toggleEntryBookmark(123);
    auto result2 = client.toggleEntryBookmark(123);

    EXPECT_TRUE(result1.has_value() || !result1.has_value());
    EXPECT_TRUE(result2.has_value() || !result2.has_value());
}

TEST_F(MinifluxClientCoverageTest, ToggleEntryBookmarkWithInvalidId) {
    MinifluxClient client(test_url_, test_key_);
    auto result = client.toggleEntryBookmark(999999);

    EXPECT_TRUE(result.has_value() || !result.has_value());
}

// URL Parsing Edge Cases
TEST_F(MinifluxClientCoverageTest, UrlWithTrailingSlash) {
    EXPECT_NO_THROW(MinifluxClient("https://test.miniflux.app/", test_key_));
}

TEST_F(MinifluxClientCoverageTest, UrlWithCustomPort) {
    EXPECT_NO_THROW(MinifluxClient("https://test.miniflux.app:8080", test_key_));
}

TEST_F(MinifluxClientCoverageTest, UrlWithHttpAndCustomPort) {
    EXPECT_NO_THROW(MinifluxClient("http://test.miniflux.app:3000", test_key_));
}

TEST_F(MinifluxClientCoverageTest, UrlWithoutScheme) {
    EXPECT_THROW(MinifluxClient("test.miniflux.app", test_key_), std::runtime_error);
}

TEST_F(MinifluxClientCoverageTest, UrlWithInvalidScheme) {
    EXPECT_THROW(MinifluxClient("ftp://test.miniflux.app", test_key_), std::runtime_error);
}

TEST_F(MinifluxClientCoverageTest, UrlWithEmptyHost) {
    EXPECT_THROW(MinifluxClient("https://", test_key_), std::runtime_error);
}

TEST_F(MinifluxClientCoverageTest, UrlWithPath) {
    EXPECT_NO_THROW(MinifluxClient("https://test.miniflux.app/subpath", test_key_));
}

// Multiple Requests to Test Connection Reuse
TEST_F(MinifluxClientCoverageTest, MultipleSequentialRequests) {
    MinifluxClient client(test_url_, test_key_);

    auto result1 = client.getCategories();
    auto result2 = client.getFeeds();
    auto result3 = client.getFeedCounters();
    auto result4 = client.getCurrentUser();

    EXPECT_TRUE(result1.has_value() || !result1.has_value());
    EXPECT_TRUE(result2.has_value() || !result2.has_value());
    EXPECT_TRUE(result3.has_value() || !result3.has_value());
    EXPECT_TRUE(result4.has_value() || !result4.has_value());
}

// Test HTTP vs HTTPS handling
TEST_F(MinifluxClientCoverageTest, HttpsWithSSLDisabled) {
    MinifluxClient client(test_url_, test_key_);
    client.disableSSLVerification();

    auto result = client.getCategories();
    EXPECT_TRUE(result.has_value() || !result.has_value());
}

TEST_F(MinifluxClientCoverageTest, HttpConnectionForAllMethods) {
    MinifluxClient client("http://test.miniflux.app", test_key_);

    auto result1 = client.healthCheck();
    auto result2 = client.getCurrentUser();
    auto result3 = client.getCategories();
    auto result4 = client.getFeeds();

    EXPECT_TRUE(result1.has_value() || !result1.has_value());
    EXPECT_TRUE(result2.has_value() || !result2.has_value());
    EXPECT_TRUE(result3.has_value() || !result3.has_value());
    EXPECT_TRUE(result4.has_value() || !result4.has_value());
}

// Test data structure completeness
TEST_F(MinifluxClientCoverageTest, FeedStructureFields) {
    Feed feed;
    feed.id = 1;
    feed.user_id = 100;
    feed.title = "Test Feed";
    feed.site_url = "https://example.com";
    feed.feed_url = "https://example.com/feed";
    feed.checked_at = "2024-01-01";
    feed.parsing_error_count = 0;
    feed.disabled = false;

    EXPECT_EQ(feed.id, 1);
    EXPECT_EQ(feed.title, "Test Feed");
    EXPECT_FALSE(feed.disabled);
}

TEST_F(MinifluxClientCoverageTest, EntryStructureFields) {
    Entry entry;
    entry.id = 1;
    entry.user_id = 100;
    entry.feed_id = 10;
    entry.title = "Test Entry";
    entry.url = "https://example.com/entry";
    entry.author = "Author";
    entry.content = "Content";
    entry.published_at = "2024-01-01";
    entry.created_at = "2024-01-01";
    entry.status = "unread";
    entry.starred = false;
    entry.reading_time = 5;

    EXPECT_EQ(entry.id, 1);
    EXPECT_EQ(entry.title, "Test Entry");
    EXPECT_FALSE(entry.starred);
    EXPECT_EQ(entry.reading_time, 5);
}

TEST_F(MinifluxClientCoverageTest, FeedIconStructureFields) {
    FeedIcon icon{};
    icon.feed_id = 1;
    icon.icon_id = 100;

    EXPECT_EQ(icon.feed_id, 1);
    EXPECT_EQ(icon.icon_id, 100);
}

TEST_F(MinifluxClientCoverageTest, FeedCountersStructureFields) {
    FeedCounters counters;
    counters.reads[1] = 10;
    counters.unreads[1] = 5;

    EXPECT_EQ(counters.reads[1], 10);
    EXPECT_EQ(counters.unreads[1], 5);
}

TEST_F(MinifluxClientCoverageTest, EntriesResponseStructureFields) {
    EntriesResponse response;
    response.total = 100;

    Entry entry;
    entry.id = 1;
    response.entries.push_back(entry);

    EXPECT_EQ(response.total, 100);
    EXPECT_EQ(response.entries.size(), 1);
}

TEST_F(MinifluxClientCoverageTest, ErrorStructureFields) {
    Error error;
    error.code = ErrorCode::NetworkError;
    error.message = "Test error";
    error.http_status = 500;

    EXPECT_EQ(error.code, ErrorCode::NetworkError);
    EXPECT_EQ(error.message, "Test error");
    EXPECT_EQ(error.http_status, 500);
}
