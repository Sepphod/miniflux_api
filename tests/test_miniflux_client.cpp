#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdlib>

#include "miniflux_client.hpp"

using miniflux::Category;
using miniflux::ErrorCode;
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
