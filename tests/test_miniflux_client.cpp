#include <gtest/gtest.h>

#include "miniflux_client.hpp"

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

// Add more specific tests based on your API methods
