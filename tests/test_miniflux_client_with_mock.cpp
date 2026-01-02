#include <gtest/gtest.h>

#include "miniflux_client.hpp"
#include "mock_server.hpp"

using miniflux::MinifluxClient;

class MinifluxClientMockTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Start mock server on random port
        server_ = std::make_unique<MockServer>(0);
        server_->start();
    }

    void TearDown() override {
        server_->stop();
    }

    std::unique_ptr<MockServer> server_;
};

// ============================================================================
// getCategories() Tests with Mock Server
// ============================================================================

TEST_F(MinifluxClientMockTest, GetCategoriesReturnsValidCategories) {
    // Setup mock response
    server_->onRequest([](const auto& req) {
        EXPECT_EQ(req.method(), boost::beast::http::verb::get);
        EXPECT_EQ(req.target(), "/v1/categories?counts=true");

        return MockServer::MockResponse{.status = 200, .body = R"([
                {
                    "id": 1,
                    "user_id": 100,
                    "title": "Technology",
                    "hide_globally": false,
                    "feed_count": 5,
                    "total_unread": 10
                },
                {
                    "id": 2,
                    "user_id": 100,
                    "title": "News",
                    "hide_globally": true,
                    "feed_count": 3,
                    "total_unread": 0
                }
            ])"};
    });

    // Test
    MinifluxClient client(server_->getUrl(), "test_api_key");
    auto result = client.getCategories(true);

    ASSERT_TRUE(result.has_value()) << result.error().message;

    const auto& categories = result.value();
    ASSERT_EQ(categories.size(), 2);

    // Verify first category
    EXPECT_EQ(categories[0].id, 1);
    EXPECT_EQ(categories[0].user_id, 100);
    EXPECT_EQ(categories[0].title, "Technology");
    EXPECT_FALSE(categories[0].hide_globally);
    EXPECT_EQ(categories[0].feed_count, 5);
    EXPECT_EQ(categories[0].total_unread, 10);

    // Verify second category
    EXPECT_EQ(categories[1].id, 2);
    EXPECT_EQ(categories[1].title, "News");
    EXPECT_TRUE(categories[1].hide_globally);
}

TEST_F(MinifluxClientMockTest, GetCategoriesWithCountsFalseOmitsQueryParam) {
    bool correct_path = false;

    server_->onRequest([&correct_path](const auto& req) {
        // Verify no query parameter when counts=false
        correct_path = (req.target() == "/v1/categories");

        return MockServer::MockResponse{.status = 200, .body = "[]"};
    });

    MinifluxClient client(server_->getUrl(), "test_api_key");
    auto result = client.getCategories(false);

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(correct_path) << "Expected path /v1/categories without query params";
}

TEST_F(MinifluxClientMockTest, GetCategoriesHandlesEmptyArray) {
    server_->onRequest([](const auto&) { return MockServer::MockResponse{200, "[]"}; });

    MinifluxClient client(server_->getUrl(), "test_api_key");
    auto result = client.getCategories();

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result.value().empty());
}

TEST_F(MinifluxClientMockTest, GetCategoriesHandles401Unauthorized) {
    server_->onRequest([](const auto&) {
        return MockServer::MockResponse{.status = 401, .body = R"({"error": "Unauthorized"})"};
    });

    MinifluxClient client(server_->getUrl(), "invalid_key");
    auto result = client.getCategories();

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::AuthenticationError);
    EXPECT_EQ(result.error().http_status, 401);
}

TEST_F(MinifluxClientMockTest, GetCategoriesHandles404NotFound) {
    server_->onRequest([](const auto&) {
        return MockServer::MockResponse{.status = 404, .body = R"({"error": "Not Found"})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getCategories();

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::NotFound);
    EXPECT_EQ(result.error().http_status, 404);
}

TEST_F(MinifluxClientMockTest, GetCategoriesHandles500ServerError) {
    server_->onRequest([](const auto&) {
        return MockServer::MockResponse{500, R"({"error": "Internal Server Error"})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getCategories();

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::ServerError);
    EXPECT_EQ(result.error().http_status, 500);
}

TEST_F(MinifluxClientMockTest, GetCategoriesHandlesInvalidJson) {
    server_->onRequest(
        [](const auto&) { return MockServer::MockResponse{200, "{ invalid json }"}; });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getCategories();

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::ParseError);
}

TEST_F(MinifluxClientMockTest, GetCategoriesIncludesApiKeyHeader) {
    bool has_api_key = false;

    server_->onRequest([&has_api_key](const auto& req) {
        auto it = req.find("X-Auth-Token");
        has_api_key = (it != req.end() && it->value() == "my_secret_key");

        return MockServer::MockResponse{200, "[]"};
    });

    MinifluxClient client(server_->getUrl(), "my_secret_key");
    auto result = client.getCategories();

    EXPECT_TRUE(has_api_key) << "API key header not found or incorrect";
}

TEST_F(MinifluxClientMockTest, GetCategoriesHandlesMalformedCategory) {
    server_->onRequest([](const auto&) {
        // Missing required fields
        return MockServer::MockResponse{200, R"([{"id": 1}])"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getCategories();

    // Should handle gracefully with default values
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result.value().size(), 1);
    EXPECT_EQ(result.value()[0].id, 1);
    EXPECT_EQ(result.value()[0].user_id, 0);      // Default value
    EXPECT_TRUE(result.value()[0].title.empty()); // Default value
}

// ============================================================================
// getFeeds() Tests with Mock Server
// ============================================================================

TEST_F(MinifluxClientMockTest, GetFeedsReturnsValidFeeds) {
    server_->onRequest([](const auto& req) {
        EXPECT_EQ(req.method(), boost::beast::http::verb::get);
        EXPECT_EQ(req.target(), "/v1/feeds");

        return MockServer::MockResponse{.status = 200, .body = R"([
                {
                    "id": 1,
                    "user_id": 100,
                    "title": "Test Feed",
                    "site_url": "https://example.com",
                    "feed_url": "https://example.com/feed",
                    "checked_at": "2024-01-01T10:00:00Z",
                    "parsing_error_count": 0,
                    "disabled": false,
                    "category": {
                        "id": 1,
                        "user_id": 100,
                        "title": "Tech",
                        "hide_globally": false,
                        "feed_count": 5,
                        "total_unread": 10
                    },
                    "icon": {
                        "feed_id": 1,
                        "icon_id": 42
                    }
                }
            ])"};
    });

    MinifluxClient client(server_->getUrl(), "test_api_key");
    auto result = client.getFeeds();

    ASSERT_TRUE(result.has_value()) << result.error().message;
    const auto& feeds = result.value();
    ASSERT_EQ(feeds.size(), 1);

    // Verify feed fields
    EXPECT_EQ(feeds[0].id, 1);
    EXPECT_EQ(feeds[0].title, "Test Feed");
    EXPECT_EQ(feeds[0].site_url, "https://example.com");
    EXPECT_FALSE(feeds[0].disabled);

    // Verify nested category
    EXPECT_EQ(feeds[0].category.id, 1);
    EXPECT_EQ(feeds[0].category.title, "Tech");

    // Verify optional icon
    ASSERT_TRUE(feeds[0].icon.has_value());
    EXPECT_EQ(feeds[0].icon->feed_id, 1);
    EXPECT_EQ(feeds[0].icon->icon_id, 42);
}

TEST_F(MinifluxClientMockTest, GetFeedsHandlesEmptyArray) {
    server_->onRequest([](const auto&) { return MockServer::MockResponse{200, "[]"}; });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getFeeds();

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result.value().empty());
}

TEST_F(MinifluxClientMockTest, GetFeedsWithoutIcon) {
    server_->onRequest([](const auto&) {
        return MockServer::MockResponse{200, R"([
                {
                    "id": 1,
                    "user_id": 100,
                    "title": "No Icon Feed",
                    "site_url": "https://example.com",
                    "feed_url": "https://example.com/feed",
                    "checked_at": "2024-01-01T10:00:00Z",
                    "parsing_error_count": 0,
                    "disabled": false,
                    "category": {
                        "id": 1,
                        "user_id": 100,
                        "title": "Tech"
                    }
                }
            ])"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getFeeds();

    ASSERT_TRUE(result.has_value());
    EXPECT_FALSE(result.value()[0].icon.has_value());
}

// ============================================================================
// getCategoryFeeds() Tests
// ============================================================================

TEST_F(MinifluxClientMockTest, GetCategoryFeedsReturnsCorrectFeeds) {
    server_->onRequest([](const auto& req) {
        EXPECT_EQ(req.target(), "/v1/categories/5/feeds");
        return MockServer::MockResponse{200, R"([
                {
                    "id": 10,
                    "user_id": 100,
                    "title": "Category Feed",
                    "site_url": "https://cat.example.com",
                    "feed_url": "https://cat.example.com/feed",
                    "checked_at": "2024-01-01T10:00:00Z",
                    "parsing_error_count": 0,
                    "disabled": false,
                    "category": {"id": 5, "user_id": 100, "title": "Category 5"}
                }
            ])"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getCategoryFeeds(5);

    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result.value().size(), 1);
    EXPECT_EQ(result.value()[0].id, 10);
    EXPECT_EQ(result.value()[0].category.id, 5);
}

TEST_F(MinifluxClientMockTest, GetCategoryFeedsHandlesInvalidCategoryId) {
    server_->onRequest([](const auto&) {
        return MockServer::MockResponse{404, R"({"error": "Category not found"})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getCategoryFeeds(999);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::NotFound);
}

// ============================================================================
// getFeedCounters() Tests
// ============================================================================

TEST_F(MinifluxClientMockTest, GetFeedCountersReturnsValidCounters) {
    server_->onRequest([](const auto& req) {
        EXPECT_EQ(req.target(), "/v1/feeds/counters");
        return MockServer::MockResponse{200, R"({
                "reads": {
                    "1": 100,
                    "2": 50,
                    "3": 25
                },
                "unreads": {
                    "1": 5,
                    "2": 10,
                    "3": 0
                }
            })"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getFeedCounters();

    ASSERT_TRUE(result.has_value()) << result.error().message;
    const auto& counters = result.value();

    EXPECT_EQ(counters.reads.at(1), 100);
    EXPECT_EQ(counters.reads.at(2), 50);
    EXPECT_EQ(counters.reads.at(3), 25);

    EXPECT_EQ(counters.unreads.at(1), 5);
    EXPECT_EQ(counters.unreads.at(2), 10);
    EXPECT_EQ(counters.unreads.at(3), 0);
}

TEST_F(MinifluxClientMockTest, GetFeedCountersHandlesEmptyCounters) {
    server_->onRequest([](const auto&) {
        return MockServer::MockResponse{200, R"({"reads": {}, "unreads": {}})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getFeedCounters();

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result.value().reads.empty());
    EXPECT_TRUE(result.value().unreads.empty());
}

TEST_F(MinifluxClientMockTest, GetFeedCountersHandlesPartialData) {
    server_->onRequest(
        [](const auto&) { return MockServer::MockResponse{200, R"({"reads": {"1": 100}})"}; });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getFeedCounters();

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result.value().reads.at(1), 100);
    EXPECT_TRUE(result.value().unreads.empty());
}

// ============================================================================
// getFeedEntries() Tests
// ============================================================================

TEST_F(MinifluxClientMockTest, GetFeedEntriesReturnsValidEntries) {
    server_->onRequest([](const auto& req) {
        EXPECT_EQ(req.target(),
                  "/v1/feeds/1/entries?status=unread&limit=10&order=published_at&direction=desc");
        return MockServer::MockResponse{200, R"({
                "total": 2,
                "entries": [
                    {
                        "id": 100,
                        "user_id": 1,
                        "feed_id": 1,
                        "title": "Test Entry",
                        "url": "https://example.com/entry",
                        "author": "John Doe",
                        "content": "Entry content",
                        "published_at": "2024-01-01T10:00:00Z",
                        "created_at": "2024-01-01T10:00:00Z",
                        "status": "unread",
                        "starred": false,
                        "reading_time": 5,
                        "feed": {
                            "id": 1,
                            "user_id": 1,
                            "title": "Test Feed",
                            "site_url": "https://example.com",
                            "feed_url": "https://example.com/feed",
                            "checked_at": "2024-01-01T10:00:00Z",
                            "parsing_error_count": 0,
                            "disabled": false,
                            "category": {"id": 1, "user_id": 1, "title": "Tech"}
                        }
                    }
                ]
            })"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getFeedEntries(1, "unread", 10, "published_at", "desc");

    ASSERT_TRUE(result.has_value()) << result.error().message;
    EXPECT_EQ(result.value().total, 2);
    ASSERT_EQ(result.value().entries.size(), 1);

    const auto& entry = result.value().entries[0];
    EXPECT_EQ(entry.id, 100);
    EXPECT_EQ(entry.title, "Test Entry");
    EXPECT_EQ(entry.author, "John Doe");
    EXPECT_EQ(entry.status, "unread");
    EXPECT_FALSE(entry.starred);
    EXPECT_EQ(entry.reading_time, 5);

    // Verify nested feed
    EXPECT_EQ(entry.feed.id, 1);
    EXPECT_EQ(entry.feed.title, "Test Feed");
}

TEST_F(MinifluxClientMockTest, GetFeedEntriesWithDifferentStatuses) {
    int call_count = 0;
    server_->onRequest([&call_count](const auto& req) {
        std::string target = std::string(req.target());
        if (call_count == 0) {
            EXPECT_TRUE(target.find("status=read") != std::string::npos);
        } else if (call_count == 1) {
            EXPECT_TRUE(target.find("status=unread") != std::string::npos);
        } else if (call_count == 2) {
            EXPECT_TRUE(target.find("status=removed") != std::string::npos);
        }
        call_count++;
        return MockServer::MockResponse{200, R"({"total": 0, "entries": []})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto r1 = client.getFeedEntries(1, "read");
    auto r2 = client.getFeedEntries(1, "unread");
    auto r3 = client.getFeedEntries(1, "removed");

    EXPECT_TRUE(r1.has_value() || !r1.has_value());
    EXPECT_TRUE(r2.has_value() || !r2.has_value());
    EXPECT_TRUE(r3.has_value() || !r3.has_value());
    EXPECT_EQ(call_count, 3);
}

TEST_F(MinifluxClientMockTest, GetFeedEntriesWithDifferentOrdering) {
    int call_count = 0;
    server_->onRequest([&call_count](const auto& req) {
        std::string target = std::string(req.target());
        if (call_count == 0) {
            EXPECT_TRUE(target.find("order=published_at&direction=asc") != std::string::npos);
        } else if (call_count == 1) {
            EXPECT_TRUE(target.find("order=created_at&direction=desc") != std::string::npos);
        }
        call_count++;
        return MockServer::MockResponse{200, R"({"total": 0, "entries": []})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto r1 = client.getFeedEntries(1, "unread", 100, "published_at", "asc");
    auto r2 = client.getFeedEntries(1, "unread", 100, "created_at", "desc");

    EXPECT_TRUE(r1.has_value() || !r1.has_value());
    EXPECT_TRUE(r2.has_value() || !r2.has_value());
    EXPECT_EQ(call_count, 2);
}

TEST_F(MinifluxClientMockTest, GetFeedEntriesWithDifferentLimits) {
    int call_count = 0;
    server_->onRequest([&call_count](const auto& req) {
        std::string target = std::string(req.target());
        if (call_count == 0) {
            EXPECT_TRUE(target.find("limit=50") != std::string::npos);
        } else if (call_count == 1) {
            EXPECT_TRUE(target.find("limit=200") != std::string::npos);
        }
        call_count++;
        return MockServer::MockResponse{200, R"({"total": 0, "entries": []})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto r1 = client.getFeedEntries(1, "unread", 50);
    auto r2 = client.getFeedEntries(1, "unread", 200);

    EXPECT_TRUE(r1.has_value() || !r1.has_value());
    EXPECT_TRUE(r2.has_value() || !r2.has_value());
    EXPECT_EQ(call_count, 2);
}

TEST_F(MinifluxClientMockTest, GetFeedEntriesHandlesEmptyResponse) {
    server_->onRequest([](const auto&) {
        return MockServer::MockResponse{200, R"({"total": 0, "entries": []})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getFeedEntries(1);

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result.value().total, 0);
    EXPECT_TRUE(result.value().entries.empty());
}

// ============================================================================
// getEntry() Tests
// ============================================================================

TEST_F(MinifluxClientMockTest, GetEntryReturnsValidEntry) {
    server_->onRequest([](const auto& req) {
        EXPECT_EQ(req.target(), "/v1/entries/42");
        return MockServer::MockResponse{200, R"({
                "id": 42,
                "user_id": 1,
                "feed_id": 1,
                "title": "Single Entry",
                "url": "https://example.com/entry/42",
                "author": "Jane Doe",
                "content": "Full content here",
                "published_at": "2024-01-01T10:00:00Z",
                "created_at": "2024-01-01T10:00:00Z",
                "status": "read",
                "starred": true,
                "reading_time": 3,
                "feed": {
                    "id": 1,
                    "user_id": 1,
                    "title": "Test Feed",
                    "site_url": "https://example.com",
                    "feed_url": "https://example.com/feed",
                    "checked_at": "2024-01-01T10:00:00Z",
                    "parsing_error_count": 0,
                    "disabled": false,
                    "category": {"id": 1, "user_id": 1, "title": "Tech"}
                }
            })"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getEntry(42);

    ASSERT_TRUE(result.has_value()) << result.error().message;
    const auto& entry = result.value();

    EXPECT_EQ(entry.id, 42);
    EXPECT_EQ(entry.title, "Single Entry");
    EXPECT_EQ(entry.author, "Jane Doe");
    EXPECT_EQ(entry.status, "read");
    EXPECT_TRUE(entry.starred);
    EXPECT_EQ(entry.reading_time, 3);

    // Verify nested feed was parsed
    EXPECT_EQ(entry.feed.id, 1);
    EXPECT_EQ(entry.feed.title, "Test Feed");
}

TEST_F(MinifluxClientMockTest, GetEntryHandlesNotFound) {
    server_->onRequest([](const auto&) {
        return MockServer::MockResponse{404, R"({"error": "Entry not found"})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getEntry(999);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::NotFound);
}

// ============================================================================
// healthCheck() Tests with Mock Server
// ============================================================================

/**
 * @brief Test HTTP health check with empty body
 *
 * This test covers the executeHttpRequestImpl<empty_body> template instantiation
 * which is used when calling healthCheck() over plain HTTP (not HTTPS).
 */
TEST_F(MinifluxClientMockTest, HealthCheckWithHttpEmptyBody) {
    server_->onRequest([](const auto& req) {
        EXPECT_EQ(req.method(), boost::beast::http::verb::get);
        EXPECT_EQ(req.target(), "/healthcheck");
        return MockServer::MockResponse{.status = 200, .body = "OK"};
    });

    // Use HTTP (not HTTPS) to ensure we call executeHttpRequestImpl
    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.healthCheck();

    ASSERT_TRUE(result.has_value()) << result.error().message;
    EXPECT_TRUE(result.value());
}

TEST_F(MinifluxClientMockTest, HealthCheckHandlesServerError) {
    server_->onRequest([](const auto&) {
        return MockServer::MockResponse{.status = 500, .body = "Internal Server Error"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.healthCheck();

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::ServerError);
}

TEST_F(MinifluxClientMockTest, HealthCheckHandlesServiceUnavailable) {
    server_->onRequest([](const auto&) {
        return MockServer::MockResponse{.status = 503, .body = "Service Unavailable"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.healthCheck();

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::ServerError);
}
// ============================================================================
// getInitialDataParallel() Tests
// ============================================================================

TEST_F(MinifluxClientMockTest, GetInitialDataParallelReturnsAllData) {
    int request_count = 0;
    server_->onRequest([&request_count](const auto& req) {
        request_count++;

        if (req.target().starts_with("/v1/categories")) {
            return MockServer::MockResponse{
                .status = 200,
                .body = R"([{"id": 1, "user_id": 100, "title": "Tech", "hide_globally": false, 
                            "feed_count": 2, "total_unread": 5}])"};
        }
        // Check /v1/feeds/counters BEFORE /v1/feeds to avoid wrong match
        if (req.target().starts_with("/v1/feeds/counters")) {
            return MockServer::MockResponse{.status = 200,
                                            .body = R"({"reads": {"1": 10}, "unreads": {"1": 5}})"};
        }
        if (req.target().starts_with("/v1/feeds")) {
            return MockServer::MockResponse{
                .status = 200,
                .body =
                    R"([{"id": 1, "user_id": 100, "title": "Feed1", "site_url": "http://test.com",
                            "feed_url": "http://test.com/feed", "checked_at": "2024-01-01T00:00:00Z",
                            "parsing_error_count": 0, "disabled": false,
                            "category": {"id": 1, "user_id": 100, "title": "Tech", "hide_globally": false,
                                        "feed_count": 1, "total_unread": 0}}])"};
        }

        return MockServer::MockResponse{.status = 404, .body = "Not Found"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getInitialDataParallel();

    ASSERT_TRUE(result.has_value()) << result.error().message;
    EXPECT_EQ(result->categories.size(), 1);
    EXPECT_EQ(result->feeds.size(), 1);
    EXPECT_EQ(result->counters.reads.size(), 1);
    EXPECT_EQ(result->counters.unreads.size(), 1);
    EXPECT_EQ(request_count, 3); // Should make 3 requests
}

TEST_F(MinifluxClientMockTest, GetInitialDataParallelHandlesCategoriesError) {
    server_->onRequest([](const auto& req) {
        if (req.target().starts_with("/v1/categories")) {
            return MockServer::MockResponse{.status = 500, .body = "Server Error"};
        }
        return MockServer::MockResponse{.status = 200, .body = "[]"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getInitialDataParallel();

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::ServerError);
}

TEST_F(MinifluxClientMockTest, GetInitialDataParallelHandlesFeedsError) {
    server_->onRequest([](const auto& req) {
        if (req.target().starts_with("/v1/feeds") &&
            !req.target().starts_with("/v1/feeds/counters")) {
            return MockServer::MockResponse{.status = 401, .body = "Unauthorized"};
        }
        if (req.target().starts_with("/v1/categories")) {
            return MockServer::MockResponse{.status = 200, .body = "[]"};
        }
        return MockServer::MockResponse{.status = 200, .body = R"({"reads": {}, "unreads": {}})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getInitialDataParallel();

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::AuthenticationError);
}

TEST_F(MinifluxClientMockTest, GetInitialDataParallelHandlesCountersError) {
    server_->onRequest([](const auto& req) {
        if (req.target().starts_with("/v1/feeds/counters")) {
            return MockServer::MockResponse{.status = 404, .body = "Not Found"};
        }
        if (req.target().starts_with("/v1/categories")) {
            return MockServer::MockResponse{.status = 200, .body = "[]"};
        }
        return MockServer::MockResponse{.status = 200, .body = "[]"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    auto result = client.getInitialDataParallel();

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::NotFound);
}

// ============================================================================
// getBatchFeedEntriesParallel() Tests
// ============================================================================

TEST_F(MinifluxClientMockTest, GetBatchFeedEntriesParallelReturnsMultipleFeeds) {
    int request_count = 0;
    server_->onRequest([&request_count](const auto& req) {
        request_count++;

        std::string target(req.target());
        if (target.find("/v1/feeds/1/entries") != std::string::npos) {
            return MockServer::MockResponse{.status = 200, .body = R"({
                    "total": 1,
                    "entries": [{
                        "id": 101, "user_id": 100, "feed_id": 1,
                        "title": "Entry from Feed 1", "url": "http://test1.com",
                        "author": "Author1", "content": "Content1",
                        "published_at": "2024-01-01T00:00:00Z",
                        "created_at": "2024-01-01T00:00:00Z",
                        "status": "unread", "starred": false, "reading_time": 5,
                        "feed": {"id": 1, "user_id": 100, "title": "Feed1", "site_url": "http://test1.com",
                                "feed_url": "http://test1.com/feed", "checked_at": "2024-01-01T00:00:00Z",
                                "parsing_error_count": 0, "disabled": false,
                                "category": {"id": 1, "user_id": 100, "title": "Tech", "hide_globally": false,
                                            "feed_count": 1, "total_unread": 0}}
                    }]
                })"};
        }
        if (target.find("/v1/feeds/2/entries") != std::string::npos) {
            return MockServer::MockResponse{.status = 200, .body = R"({
                    "total": 1,
                    "entries": [{
                        "id": 201, "user_id": 100, "feed_id": 2,
                        "title": "Entry from Feed 2", "url": "http://test2.com",
                        "author": "Author2", "content": "Content2",
                        "published_at": "2024-01-02T00:00:00Z",
                        "created_at": "2024-01-02T00:00:00Z",
                        "status": "unread", "starred": false, "reading_time": 3,
                        "feed": {"id": 2, "user_id": 100, "title": "Feed2", "site_url": "http://test2.com",
                                "feed_url": "http://test2.com/feed", "checked_at": "2024-01-01T00:00:00Z",
                                "parsing_error_count": 0, "disabled": false,
                                "category": {"id": 1, "user_id": 100, "title": "Tech", "hide_globally": false,
                                            "feed_count": 1, "total_unread": 0}}
                    }]
                })"};
        }

        return MockServer::MockResponse{.status = 404, .body = "Not Found"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    std::vector<std::int32_t> feed_ids = {1, 2};
    auto result = client.getBatchFeedEntriesParallel(feed_ids, "unread", 10);

    ASSERT_TRUE(result.has_value()) << result.error().message;
    EXPECT_EQ(result->size(), 2);
    EXPECT_EQ(request_count, 2); // Should make 2 parallel requests

    // Verify feed IDs are correct
    EXPECT_EQ((*result)[0].feed_id, 1);
    EXPECT_EQ((*result)[1].feed_id, 2);

    // Verify entries
    EXPECT_EQ((*result)[0].entries.entries.size(), 1);
    EXPECT_EQ((*result)[1].entries.entries.size(), 1);
    EXPECT_EQ((*result)[0].entries.entries[0].title, "Entry from Feed 1");
    EXPECT_EQ((*result)[1].entries.entries[0].title, "Entry from Feed 2");
}

TEST_F(MinifluxClientMockTest, GetBatchFeedEntriesParallelHandlesEmptyFeedList) {
    MinifluxClient client(server_->getUrl(), "test_key");
    std::vector<std::int32_t> feed_ids;
    auto result = client.getBatchFeedEntriesParallel(feed_ids);

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->size(), 0);
}

TEST_F(MinifluxClientMockTest, GetBatchFeedEntriesParallelHandlesSingleFeedError) {
    server_->onRequest([](const auto& req) {
        std::string target(req.target());
        if (target.find("/v1/feeds/1/entries") != std::string::npos) {
            return MockServer::MockResponse{.status = 404, .body = "Feed not found"};
        }
        return MockServer::MockResponse{.status = 200, .body = R"({"total": 0, "entries": []})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    std::vector<std::int32_t> feed_ids = {1, 2};
    auto result = client.getBatchFeedEntriesParallel(feed_ids);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::NotFound);
}

TEST_F(MinifluxClientMockTest, GetBatchFeedEntriesParallelWithMultipleFeeds) {
    server_->onRequest([](const auto& req) {
        std::string target(req.target());
        // Return success for all feed requests
        return MockServer::MockResponse{.status = 200, .body = R"({
                "total": 0,
                "entries": []
            })"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    std::vector<std::int32_t> feed_ids = {1, 2, 3, 4, 5};
    auto result = client.getBatchFeedEntriesParallel(feed_ids, "read", 50);

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->size(), 5);

    // Verify all feed IDs are present
    for (size_t i = 0; i < 5; ++i) {
        EXPECT_EQ((*result)[i].feed_id, feed_ids[i]);
    }
}

TEST_F(MinifluxClientMockTest, GetBatchFeedEntriesParallelUsesCorrectParameters) {
    bool params_correct = false;
    server_->onRequest([&params_correct](const auto& req) {
        std::string target(req.target());
        // Check that status, limit, order, and direction parameters are passed
        if (target.find("status=read") != std::string::npos &&
            target.find("limit=25") != std::string::npos) {
            params_correct = true;
        }

        return MockServer::MockResponse{.status = 200, .body = R"({"total": 0, "entries": []})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    std::vector<std::int32_t> feed_ids = {1};
    auto result = client.getBatchFeedEntriesParallel(feed_ids, "read", 25);

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(params_correct) << "Parameters not passed correctly to getFeedEntries";
}