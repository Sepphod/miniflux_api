#ifndef MOCK_SERVER_HPP
#define MOCK_SERVER_HPP

#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/ssl.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/ssl.hpp>
#include <functional>
#include <string>
#include <thread>

namespace beast = boost::beast;
namespace http = beast::http;
namespace net = boost::asio;
namespace ssl = net::ssl;
using tcp = net::ip::tcp;

/**
 * @brief Simple HTTP/HTTPS mock server for testing
 *
 * Usage (HTTP):
 *   MockServer server(8080);
 *   server.onRequest([](const auto& req) {
 *       return MockResponse{200, R"({"categories": []})"};
 *   });
 *   server.start();
 *   // Run tests
 *   server.stop();
 *
 * Usage (HTTPS):
 *   MockServer server(8443, true);  // Enable HTTPS
 *   server.onRequest([](const auto& req) {
 *       return MockResponse{200, R"({"data": "secure"})"};
 *   });
 *   server.start();
 *   // Run tests
 *   server.stop();
 */
class MockServer {
public:
    struct MockResponse {
        int status = 200;
        std::string body = "{}";
        std::string content_type = "application/json";
    };

    using RequestHandler = std::function<MockResponse(const http::request<http::string_body>&)>;

    explicit MockServer(unsigned short port = 0, bool enable_https = false);
    ~MockServer();
    MockServer(const MockServer&) = delete;
    MockServer& operator=(const MockServer&) = delete;
    MockServer(MockServer&&) = delete;
    MockServer& operator=(MockServer&&) = delete;
    // Set request handler
    void onRequest(RequestHandler handler);

    // Server control
    void start();
    void stop();

    // Get actual port (useful when port = 0 for random port)
    unsigned short getPort() const {
        return port_;
    }
    std::string getUrl() const;
    bool isHttps() const {
        return enable_https_;
    }

private:
    void serverLoop();
    void handleRequest(tcp::socket socket);
    void handleHttpsRequest(tcp::socket socket);
    void setupSslContext();

    unsigned short port_;
    bool enable_https_;
    net::io_context ioc_;
    tcp::acceptor acceptor_;
    std::unique_ptr<ssl::context> ssl_ctx_;
    RequestHandler request_handler_;
    std::thread server_thread_;
    std::atomic<bool> running_{false};
};

#endif // MOCK_SERVER_HPP
