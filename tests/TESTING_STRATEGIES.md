# Testing Strategies for MinifluxClient Without a Real Webserver

## Overview

This document outlines various approaches to test the HTTP client without requiring a live Miniflux server.

---

## 1. ✅ Mock HTTP Server (Implemented)

**File:** `mock_server.hpp`, `mock_server.cpp`, `test_miniflux_client_with_mock.cpp`

### Advantages

- ✅ Tests real HTTP communication path
- ✅ No code changes required in production code
- ✅ Fast and reliable
- ✅ Complete control over responses
- ✅ Can test error conditions easily

### Implementation

```cpp
MockServer server(0);  // Random port
server.onRequest([](const auto& req) {
    return MockServer::MockResponse{200, R"({"key": "value"})"};
});
server.start();

MinifluxClient client(server.getUrl(), "api_key");
auto result = client.getCategories();
```

### Use Cases

- Testing successful responses
- Testing error codes (401, 404, 500)
- Testing malformed JSON
- Verifying request headers and parameters
- Testing timeout scenarios

---

## 2. Dependency Injection Pattern

Refactor `MinifluxClient` to accept an HTTP interface:

### Interface Definition

```cpp
class IHttpClient {
public:
    virtual ~IHttpClient() = default;
    virtual Result<std::string> request(
        const std::string& method,
        const std::string& url,
        const std::string& headers,
        const std::string& body
    ) = 0;
};

class BoostBeastHttpClient : public IHttpClient {
    // Current implementation
};

class MockHttpClient : public IHttpClient {
    // Mock implementation for testing
};
```

### Modified Constructor

```cpp
class MinifluxClient {
public:
    explicit MinifluxClient(
        std::string server_url,
        std::string api_key,
        std::unique_ptr<IHttpClient> http_client = nullptr
    );
};
```

### Advantages

- ✅ Clean separation of concerns
- ✅ Easy to test
- ✅ Can mock individual requests
- ✅ Supports different HTTP backends

### Disadvantages

- ❌ Requires refactoring production code
- ❌ Adds complexity
- ❌ Runtime overhead (virtual calls)

---

## 3. Compile-Time Dependency Injection (Template)

Use templates to inject HTTP client:

```cpp
template<typename HttpClient = BoostBeastHttpClient>
class MinifluxClient {
    HttpClient http_client_;
public:
    // ...
};

// Testing
class MockHttpClient { /* ... */ };
MinifluxClient<MockHttpClient> client(...);

// Production (default)
MinifluxClient<> client(...);
```

### Advantages

- ✅ Zero runtime overhead
- ✅ Type-safe
- ✅ Clean for testing

### Disadvantages

- ❌ Header-only or complex build
- ❌ Requires significant refactoring

---

## 4. VCR/Recording Pattern

Record real HTTP interactions and replay them in tests:

```cpp
class RecordingHttpClient {
    void record(const std::string& cassette_path);
    void replay(const std::string& cassette_path);
};
```

### Example

```cpp
// Recording phase (run once with real server)
RecordingHttpClient recorder;
recorder.record("fixtures/get_categories.json");
// Make real requests...

// Testing phase
recorder.replay("fixtures/get_categories.json");
// Replays recorded responses
```

### Advantages

- ✅ Tests with real API responses
- ✅ Great for integration tests
- ✅ Captures edge cases from production

### Disadvantages

- ❌ Requires initial real server
- ❌ Recorded data can become stale
- ❌ Complex to implement

---

## 5. Static JSON Fixtures

Simple approach for response parsing tests:

```cpp
TEST(MinifluxClientTest, ParseCategoriesFromFixture) {
    std::ifstream file("fixtures/categories_response.json");
    std::string json((std::istreambuf_iterator<char>(file)),
                     std::istreambuf_iterator<char>());
    
    auto parsed = nlohmann::json::parse(json);
    
    std::vector<Category> categories;
    for (const auto& item : parsed) {
        categories.push_back(MinifluxClient::parseCategory(item));
    }
    
    EXPECT_EQ(categories.size(), 3);
}
```

### Advantages

- ✅ Simplest to implement
- ✅ No network code needed
- ✅ Fast tests

### Disadvantages

- ❌ Doesn't test HTTP layer
- ❌ Requires making parsing methods public/testable

---

## 6. Docker-Based Test Server

Use Docker Compose to spin up a real Miniflux instance:

```yaml
# docker-compose.test.yml
version: '3'
services:
  miniflux-test:
    image: miniflux/miniflux:latest
    ports:
      - "8080:8080"
    environment:
      DATABASE_URL: postgres://test:test@db:5432/miniflux_test
      RUN_MIGRATIONS: 1
      CREATE_ADMIN: 1
      ADMIN_USERNAME: test
      ADMIN_PASSWORD: test123
  
  db:
    image: postgres:15-alpine
    environment:
      POSTGRES_DB: miniflux_test
      POSTGRES_USER: test
      POSTGRES_PASSWORD: test
```

### Test Script

```bash
#!/bin/bash
docker-compose -f docker-compose.test.yml up -d
# Wait for service to be ready
./wait-for-it.sh localhost:8080 -- ./run_tests
docker-compose -f docker-compose.test.yml down
```

### Advantages

- ✅ Tests against real Miniflux
- ✅ Catches API changes
- ✅ Most realistic testing

### Disadvantages

- ❌ Slow startup time
- ❌ Requires Docker
- ❌ Complex CI/CD setup
- ❌ Flaky if not properly isolated

---

## 7. HTTP Mocking Libraries

Use existing C++ HTTP mocking libraries:

### cpp-httplib

```cpp
#include <httplib.h>

httplib::Server svr;
svr.Get("/v1/categories", [](const auto& req, auto& res) {
    res.set_content(R"([{"id": 1, "title": "Test"}])", "application/json");
});

std::thread server_thread([&svr]() { svr.listen("localhost", 8080); });
// Run tests...
svr.stop();
```

### FakeIt or Google Mock

```cpp
class MockHttpInterface {
public:
    MOCK_METHOD(Result<std::string>, get, (const std::string&), ());
};

TEST(ClientTest, GetCategories) {
    MockHttpInterface mock;
    EXPECT_CALL(mock, get("/v1/categories"))
        .WillOnce(Return(Result<std::string>{R"([...])"}));
}
```

---

## 8. Test Proxy Pattern

Create a test proxy that intercepts requests:

```cpp
class TestProxy {
    std::unordered_map<std::string, std::string> responses_;
public:
    void addRoute(const std::string& path, const std::string& response) {
        responses_[path] = response;
    }
    
    void start(uint16_t port);
};
```

---

## Recommended Approach

### For Unit Tests: **Mock HTTP Server** (Option 1)

- Fast, reliable, no external dependencies
- Tests HTTP layer without network
- Easy to set up and maintain

### For Integration Tests: **Docker-Based Server** (Option 6)

- Run in CI/CD pipeline
- Tests against real API
- Catches breaking changes

### For Development: **Environment Variables**

```cpp
// In tests/CMakeLists.txt
if(MINIFLUX_TEST_URL)
    add_definitions(-DHAVE_TEST_SERVER)
endif()

// In test code
#ifdef HAVE_TEST_SERVER
    // Run integration tests
#else
    GTEST_SKIP() << "Integration tests disabled";
#endif
```

---

## Implementation Checklist

- [x] Create `MockServer` class
- [x] Add mock-based tests for `getCategories()`
- [ ] Update `CMakeLists.txt` to compile mock server
- [ ] Add tests for other API methods
- [ ] Create Docker Compose file for integration tests
- [ ] Add CI/CD configuration
- [ ] Document how to run tests locally

---

## Running Tests

### Unit Tests (with Mock Server)

```bash
cd build
cmake --build . --target miniflux_tests
./tests/miniflux_tests --gtest_filter="*Mock*"
```

### Integration Tests (with Real Server)

```bash
export MINIFLUX_TEST_URL="https://your-instance.com"
export MINIFLUX_TEST_API_KEY="your-api-key"
./tests/miniflux_tests --gtest_filter="*Integration*"
```

### All Tests

```bash
./tests/miniflux_tests
```
