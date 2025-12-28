#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "config_manager.hpp"

class ConfigManagerTest : public ::testing::Test {
protected:
    void SetUp() override {}

    void TearDown() override {}
};

TEST_F(ConfigManagerTest, LoadValidConfig) {
    miniflux::ConfigManager config;

    std::string test_config_path = "test_config.json";
    ASSERT_TRUE(config.load(test_config_path));
    EXPECT_EQ(config.get().server.url, "https://test.miniflux.app");
    EXPECT_EQ(config.get().server.api_key, "test_api_key_for_testing");
}

TEST_F(ConfigManagerTest, ReturnsFalseOnMissingFile) {
    miniflux::ConfigManager config;
    EXPECT_FALSE(config.load("nonexistent.json"));
}

TEST_F(ConfigManagerTest, ReturnsFalseOnInvalidJson) {
    std::ofstream out("invalid.json");
    out << "{ invalid json }";
    out.close();

    miniflux::ConfigManager config;
    EXPECT_FALSE(config.load("invalid.json"));
    std::filesystem::remove("invalid.json");
}
