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
