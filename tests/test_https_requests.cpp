#include <gtest/gtest.h>

#include "miniflux_client.hpp"
#include "mock_server.hpp"

using miniflux::MinifluxClient;

/**
 * @brief Test fixture for HTTPS request testing
 *
 * Sets up an HTTPS mock server for testing SSL/TLS functionality
 */
class HttpsRequestTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Start HTTPS mock server on random port
        server_ = std::make_unique<MockServer>(0, true); // Enable HTTPS
        server_->start();
    }

    void TearDown() override {
        server_->stop();
    }

    std::unique_ptr<MockServer> server_;
};

// ============================================================================
// HTTPS Connection Tests
// ============================================================================

TEST_F(HttpsRequestTest, HttpsConnectionSucceeds) {
    // Setup mock response
    server_->onRequest([](const auto& req) {
        EXPECT_EQ(req.method(), boost::beast::http::verb::get);
        EXPECT_EQ(req.target(), "/v1/me");

        return MockServer::MockResponse{.status = 200,
                                        .body = R"({"id": 1, "username": "test_user"})"};
    });

    // Create client with HTTPS URL
    MinifluxClient client(server_->getUrl(), "test_api_key");

    // IMPORTANT: Disable SSL verification since we're using a self-signed cert
    client.disableSSLVerification();

    // Test HTTPS request
    auto result = client.getCurrentUser();

    ASSERT_TRUE(result.has_value()) << result.error().message;
    EXPECT_EQ(result.value()["id"], 1);
    EXPECT_EQ(result.value()["username"], "test_user");
}

TEST_F(HttpsRequestTest, HttpsHealthCheckWorks) {
    server_->onRequest([](const auto& req) {
        EXPECT_EQ(req.method(), boost::beast::http::verb::get);
        EXPECT_EQ(req.target(), "/healthcheck");

        return MockServer::MockResponse{.status = 200, .body = "OK"};
    });

    MinifluxClient client(server_->getUrl(), "test_api_key");
    client.disableSSLVerification();

    auto result = client.healthCheck();

    ASSERT_TRUE(result.has_value()) << result.error().message;
    EXPECT_TRUE(result.value());
}

TEST_F(HttpsRequestTest, HttpsPostRequestWithBody) {
    bool request_received = false;
    std::string received_body;

    server_->onRequest([&](const auto& req) {
        EXPECT_EQ(req.method(), boost::beast::http::verb::put);
        EXPECT_EQ(req.target(), "/v1/entries");

        request_received = true;
        received_body = req.body();

        return MockServer::MockResponse{.status = 204, .body = ""};
    });

    MinifluxClient client(server_->getUrl(), "test_api_key");
    client.disableSSLVerification();

    // Update entries - this sends a PUT request with JSON body
    std::vector<std::int32_t> entry_ids = {1, 2, 3};
    auto result = client.updateEntries(entry_ids, "read");

    ASSERT_TRUE(result.has_value()) << result.error().message;
    EXPECT_TRUE(request_received);
    EXPECT_FALSE(received_body.empty());

    // Verify the JSON body contains our data
    EXPECT_NE(received_body.find("\"entry_ids\""), std::string::npos);
    EXPECT_NE(received_body.find("\"status\""), std::string::npos);
    EXPECT_NE(received_body.find("\"read\""), std::string::npos);
}

TEST_F(HttpsRequestTest, HttpsGetRequestWithQueryParams) {
    bool correct_path = false;

    server_->onRequest([&correct_path](const auto& req) {
        // Verify query parameters are preserved over HTTPS
        std::string target = std::string(req.target());
        correct_path = (target.find("/v1/categories") != std::string::npos &&
                        target.find("counts=true") != std::string::npos);

        return MockServer::MockResponse{.status = 200, .body = R"([
                {
                    "id": 1,
                    "user_id": 100,
                    "title": "Tech",
                    "hide_globally": false,
                    "feed_count": 5,
                    "total_unread": 10
                }
            ])"};
    });

    MinifluxClient client(server_->getUrl(), "test_api_key");
    client.disableSSLVerification();

    auto result = client.getCategories(true);

    ASSERT_TRUE(result.has_value()) << result.error().message;
    EXPECT_TRUE(correct_path);
    EXPECT_EQ(result.value().size(), 1);
}

TEST_F(HttpsRequestTest, HttpsAuthenticationHeadersPreserved) {
    bool has_auth_header = false;
    std::string auth_token;

    server_->onRequest([&](const auto& req) {
        // Check that authentication headers are preserved over HTTPS
        auto it = req.find("X-Auth-Token");
        has_auth_header = (it != req.end());
        if (has_auth_header) {
            auth_token = std::string(it->value());
        }

        return MockServer::MockResponse{.status = 200, .body = R"({"id": 1})"};
    });

    std::string test_key = "my_secret_api_key_123";
    MinifluxClient client(server_->getUrl(), test_key);
    client.disableSSLVerification();

    auto result = client.getCurrentUser();

    ASSERT_TRUE(result.has_value()) << result.error().message;
    EXPECT_TRUE(has_auth_header);
    EXPECT_EQ(auth_token, test_key);
}

TEST_F(HttpsRequestTest, HttpsHandles401Unauthorized) {
    server_->onRequest([](const auto&) {
        return MockServer::MockResponse{.status = 401, .body = R"({"error": "Unauthorized"})"};
    });

    MinifluxClient client(server_->getUrl(), "invalid_key");
    client.disableSSLVerification();

    auto result = client.getCurrentUser();

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::AuthenticationError);
    EXPECT_EQ(result.error().http_status, 401);
}

TEST_F(HttpsRequestTest, HttpsHandles404NotFound) {
    server_->onRequest([](const auto&) {
        return MockServer::MockResponse{.status = 404, .body = R"({"error": "Not found"})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    client.disableSSLVerification();

    auto result = client.getEntry(999999);

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::NotFound);
    EXPECT_EQ(result.error().http_status, 404);
}

TEST_F(HttpsRequestTest, HttpsHandles500ServerError) {
    server_->onRequest([](const auto&) {
        return MockServer::MockResponse{.status = 500,
                                        .body = R"({"error": "Internal server error"})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    client.disableSSLVerification();

    auto result = client.getCurrentUser();

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, miniflux::ErrorCode::ServerError);
    EXPECT_EQ(result.error().http_status, 500);
}

TEST_F(HttpsRequestTest, HttpsMultipleSequentialRequests) {
    int request_count = 0;

    server_->onRequest([&request_count](const auto& /*req*/) {
        request_count++;

        return MockServer::MockResponse{.status = 200, .body = R"([])"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    client.disableSSLVerification();

    // Make multiple requests to ensure SSL connection handling is correct
    for (int i = 0; i < 5; i++) {
        auto result = client.getFeeds();
        ASSERT_TRUE(result.has_value()) << "Request " << i << " failed: " << result.error().message;
    }

    EXPECT_EQ(request_count, 5);
}

// ============================================================================
// HTTPS vs HTTP Comparison Tests
// ============================================================================

TEST(HttpsVsHttpTest, BothProtocolsWorkCorrectly) {
    // Test HTTP
    MockServer http_server(0, false);
    http_server.onRequest([](const auto&) {
        return MockServer::MockResponse{.status = 200, .body = R"({"protocol": "http"})"};
    });
    http_server.start();

    MinifluxClient http_client(http_server.getUrl(), "test_key");
    auto http_result = http_client.getCurrentUser();

    ASSERT_TRUE(http_result.has_value());
    EXPECT_EQ(http_result.value()["protocol"], "http");

    http_server.stop();

    // Test HTTPS
    MockServer https_server(0, true);
    https_server.onRequest([](const auto&) {
        return MockServer::MockResponse{.status = 200, .body = R"({"protocol": "https"})"};
    });
    https_server.start();

    MinifluxClient https_client(https_server.getUrl(), "test_key");
    https_client.disableSSLVerification();
    auto https_result = https_client.getCurrentUser();

    ASSERT_TRUE(https_result.has_value());
    EXPECT_EQ(https_result.value()["protocol"], "https");

    https_server.stop();
}

// ============================================================================
// Edge Cases and Robustness Tests
// ============================================================================

TEST_F(HttpsRequestTest, HttpsHandlesLargeResponse) {
    server_->onRequest([](const auto&) {
        // Generate a large JSON response
        std::string large_body = R"({"entries": [)";
        for (int i = 0; i < 1000; i++) {
            if (i > 0) {
                large_body += ",";
            }
            large_body += R"({"id":)" + std::to_string(i) + R"(,"title":"Entry )" +
                          std::to_string(i) + R"("})";
        }
        large_body += "]}";

        return MockServer::MockResponse{.status = 200, .body = large_body};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    client.disableSSLVerification();

    auto result = client.getCurrentUser();

    ASSERT_TRUE(result.has_value()) << result.error().message;
    EXPECT_TRUE(result.value().contains("entries"));
}

TEST_F(HttpsRequestTest, HttpsHandlesEmptyResponse) {
    server_->onRequest(
        [](const auto&) { return MockServer::MockResponse{.status = 204, .body = ""}; });

    MinifluxClient client(server_->getUrl(), "test_key");
    client.disableSSLVerification();

    // Toggle bookmark returns 204 No Content
    auto result = client.toggleEntryBookmark(1);

    ASSERT_TRUE(result.has_value()) << result.error().message;
}

TEST_F(HttpsRequestTest, HttpsUrlParsingWithPort) {
    // Test that HTTPS URLs with explicit port are handled correctly
    MockServer server(9443, true);
    server.onRequest([](const auto&) {
        return MockServer::MockResponse{.status = 200, .body = R"({"status": "ok"})"};
    });
    server.start();

    std::string url_with_port = "https://localhost:9443";
    MinifluxClient client(url_with_port, "test_key");
    client.disableSSLVerification();

    auto result = client.getCurrentUser();

    ASSERT_TRUE(result.has_value()) << result.error().message;

    server.stop();
}

// ============================================================================
// Wrapper Method Coverage Test
// ============================================================================

/**
 * @brief Explicitly tests the executeHttpsRequest wrapper method
 *
 * This test ensures the private executeHttpsRequest wrapper is called
 * by making various HTTPS API calls that use different HTTP methods.
 */
TEST_F(HttpsRequestTest, ExecuteHttpsRequestWrapperCoverage) {
    // Test GET request (calls executeHttpsRequest internally)
    server_->onRequest([](const auto& req) {
        if (req.target() == "/v1/me") {
            return MockServer::MockResponse{.status = 200,
                                            .body = R"({"id": 1, "username": "test"})"};
        }
        if (req.target() == "/v1/feeds") {
            return MockServer::MockResponse{.status = 200, .body = R"([])"};
        }
        if (req.target() == "/v1/categories") {
            return MockServer::MockResponse{.status = 200, .body = R"([])"};
        }
        return MockServer::MockResponse{.status = 404, .body = R"({"error": "not found"})"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    client.disableSSLVerification();

    // Test multiple GET requests to ensure wrapper is called multiple times
    auto user_result = client.getCurrentUser();
    ASSERT_TRUE(user_result.has_value()) << user_result.error().message;

    auto feeds_result = client.getFeeds();
    ASSERT_TRUE(feeds_result.has_value()) << feeds_result.error().message;

    auto categories_result = client.getCategories(false);
    ASSERT_TRUE(categories_result.has_value()) << categories_result.error().message;

    // Test PUT request (also uses executeHttpsRequest)
    server_->onRequest([](const auto& req) {
        if (req.method() == boost::beast::http::verb::put) {
            EXPECT_EQ(req.target(), "/v1/entries");
            return MockServer::MockResponse{.status = 204, .body = ""};
        }
        return MockServer::MockResponse{.status = 200, .body = R"({})"};
    });

    auto update_result = client.updateEntries({1, 2, 3}, "read");
    ASSERT_TRUE(update_result.has_value()) << update_result.error().message;
}

/**
 * @brief Tests executeHttpsRequest with health check endpoint
 *
 * Health check uses executeHttpsRequest with different timeout settings,
 * ensuring the wrapper handles different configurations correctly.
 */
TEST_F(HttpsRequestTest, ExecuteHttpsRequestHealthCheck) {
    server_->onRequest([](const auto& req) {
        EXPECT_EQ(req.target(), "/healthcheck");
        EXPECT_EQ(req.method(), boost::beast::http::verb::get);
        return MockServer::MockResponse{.status = 200, .body = "OK"};
    });

    MinifluxClient client(server_->getUrl(), "test_key");
    client.disableSSLVerification();

    auto result = client.healthCheck();
    ASSERT_TRUE(result.has_value()) << result.error().message;
    EXPECT_TRUE(result.value());
}
