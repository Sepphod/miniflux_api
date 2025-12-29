#include "mock_server.hpp"

#include <iostream>

MockServer::MockServer(unsigned short port)
    : port_(port), acceptor_(ioc_, tcp::endpoint(tcp::v4(), port)) {
    // Get actual port if 0 was requested
    if (port == 0) {
        port_ = acceptor_.local_endpoint().port();
    }
}

MockServer::~MockServer() {
    stop();
}

void MockServer::onRequest(RequestHandler handler) {
    request_handler_ = std::move(handler);
}

void MockServer::start() {
    if (running_) {
        return;
    }

    running_ = true;
    server_thread_ = std::thread([this] { serverLoop(); });

    // Give server time to start
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
}

void MockServer::stop() {
    if (!running_) {
        return;
    }

    running_ = false;

    // Close acceptor to unblock accept
    boost::system::error_code ec;
    std::ignore = acceptor_.close(ec);

    if (server_thread_.joinable()) {
        server_thread_.join();
    }
}

std::string MockServer::getUrl() const {
    return "http://localhost:" + std::to_string(port_);
}

void MockServer::serverLoop() {
    while (running_) {
        try {
            tcp::socket socket(ioc_);
            acceptor_.accept(socket);

            if (running_) {
                handleRequest(std::move(socket));
            }
        } catch (const std::exception& e) {
            if (running_) {
                std::cerr << "Mock server error: " << e.what() << '\n';
            }
        }
    }
}

void MockServer::handleRequest(tcp::socket socket) {
    try {
        beast::flat_buffer buffer;
        http::request<http::string_body> req;
        http::read(socket, buffer, req);

        // Call handler or return default
        MockResponse mock_resp;
        if (request_handler_) {
            mock_resp = request_handler_(req);
        }

        // Build response
        http::response<http::string_body> res{static_cast<http::status>(mock_resp.status),
                                              req.version()};
        res.set(http::field::server, "MockServer");
        res.set(http::field::content_type, mock_resp.content_type);
        res.body() = mock_resp.body;
        res.prepare_payload();

        // Send response
        http::write(socket, res);

        socket.shutdown(tcp::socket::shutdown_send);
    } catch (const std::exception& e) {
        std::cerr << "Request handler error: " << e.what() << '\n';
    }
}
