#include "mock_server.hpp"

#include <iostream>

MockServer::MockServer(unsigned short port, bool enable_https)
    : port_(port), enable_https_(enable_https), acceptor_(ioc_, tcp::endpoint(tcp::v4(), port)) {
    // Get actual port if 0 was requested
    if (port == 0) {
        port_ = acceptor_.local_endpoint().port();
    }

    // Setup SSL if enabled
    if (enable_https_) {
        setupSslContext();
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
    std::string protocol = enable_https_ ? "https" : "http";
    return protocol + "://localhost:" + std::to_string(port_);
}

void MockServer::serverLoop() {
    while (running_) {
        try {
            tcp::socket socket(ioc_);
            acceptor_.accept(socket);

            if (running_) {
                if (enable_https_) {
                    handleHttpsRequest(std::move(socket));
                } else {
                    handleRequest(std::move(socket));
                }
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

void MockServer::handleHttpsRequest(tcp::socket socket) {
    try {
        // Create SSL stream
        beast::ssl_stream<tcp::socket&> stream(socket, *ssl_ctx_);

        // Perform SSL handshake
        stream.handshake(ssl::stream_base::server);

        // Read request
        beast::flat_buffer buffer;
        http::request<http::string_body> req;
        http::read(stream, buffer, req);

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
        http::write(stream, res);

        // Graceful SSL shutdown
        beast::error_code ec;
        [[maybe_unused]] auto shutdown_result = stream.shutdown(ec);
        // Ignore "short read" errors which are normal in SSL shutdown
        if (ec && ec != ssl::error::stream_truncated) {
            std::cerr << "SSL shutdown error: " << ec.message() << '\n';
        }
    } catch (const std::exception& e) {
        std::cerr << "HTTPS request handler error: " << e.what() << '\n';
    }
}

void MockServer::setupSslContext() {
    if (!enable_https_) {
        return;
    }

    try {
        ssl_ctx_ = std::make_unique<ssl::context>(ssl::context::tlsv12_server);

        // Real self-signed certificate generated for localhost testing
        // Generated with: openssl req -x509 -newkey rsa:2048 -keyout key.pem -out cert.pem -days
        // 365 -nodes -subj "/CN=localhost"
        std::string cert_pem = R"(-----BEGIN CERTIFICATE-----
MIIDCTCCAfGgAwIBAgIUa5y+TBvBdnP6wc8l/PxcH5PE5OYwDQYJKoZIhvcNAQEL
BQAwFDESMBAGA1UEAwwJbG9jYWxob3N0MB4XDTI1MTIyOTE5NDc0N1oXDTI2MTIy
OTE5NDc0N1owFDESMBAGA1UEAwwJbG9jYWxob3N0MIIBIjANBgkqhkiG9w0BAQEF
AAOCAQ8AMIIBCgKCAQEAp3i4lBSt3kevTYzKksYcNod7kshdMXVixw0G8Xuq05DU
NypY4V0wzDh5nqvhmeYovB7VwoeHyevDR98A4r/r4P5r+LtWrF/YMtle0yni7yXk
GK+mLQ6y/QOQPhTuoeF9JWoXlTsseCNdw31qDw13GQORZDtuZWM3UrrPqk1tPFnc
YB+1lQJFYP4fE4c2J1g/5/ti9rOJHwLrk7Mh4YEpmrCuBnnCOv30l2wpoyYXSLSH
1yXbtiB3mD3AHnXoVy9KXRRvf+LlfrOHxOaaNPDIhGivDLk1CN/l8PcEhowKwVBO
pHV0mZ7ZdlK5nksO//Jryj59vuwknmok5nrei+XeSQIDAQABo1MwUTAdBgNVHQ4E
FgQUkLlqxdFPnB0hm+lEDRzs2G+IZGowHwYDVR0jBBgwFoAUkLlqxdFPnB0hm+lE
DRzs2G+IZGowDwYDVR0TAQH/BAUwAwEB/zANBgkqhkiG9w0BAQsFAAOCAQEAME2T
LpAku46bl2p/GIeZZah/iY0bEo9uq1RZPC0FU8YLRBRwVR8qHIM3uKSx+yFH2rzu
Os8mpxe53Ofol++hr6cL6WBuHMu8sdYjS8IdqtCvs5adjKFdW6SnhP+1OCrn7SIp
cOgPinmVBlggtzDpKs+RoBW4l4CK1Tass8+osjFGZUm46pSlaKnUhr7YdFf2Dpal
VHIvAcSPd61ASLtuS88r3EZEZMz2Ya/T4PoDJFyoTPYuHXFfuWnXQrRR0fN1iQG3
5tgFvdMTmJJsQU+Cd2zsA9qOq/mrz/7IBt5du/rF5e5zqF3v/cTskWLn4kd1cPMc
Nrhy9FtHEk4uvHioBg==
-----END CERTIFICATE-----)";

        std::string key_pem = R"(-----BEGIN PRIVATE KEY-----
MIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIBAQCneLiUFK3eR69N
jMqSxhw2h3uSyF0xdWLHDQbxe6rTkNQ3KljhXTDMOHmeq+GZ5ii8HtXCh4fJ68NH
3wDiv+vg/mv4u1asX9gy2V7TKeLvJeQYr6YtDrL9A5A+FO6h4X0laheVOyx4I13D
fWoPDXcZA5FkO25lYzdSus+qTW08WdxgH7WVAkVg/h8ThzYnWD/n+2L2s4kfAuuT
syHhgSmasK4GecI6/fSXbCmjJhdItIfXJdu2IHeYPcAedehXL0pdFG9/4uV+s4fE
5po08MiEaK8MuTUI3+Xw9wSGjArBUE6kdXSZntl2UrmeSw7/8mvKPn2+7CSeaiTm
et6L5d5JAgMBAAECggEAQMqgxpGVjti3Bs7AlLZWtfYGpgwkmfzrQU1V8VlCBuYS
ZGFaz53pQilbTDr9Zjg4bEeVtdQPgdxXydeKFS/hR0PHbAy2hKv0DgAxAotDA/jp
3W8fYHE+aErXpF0e0bxWWYJJK3AgTT6JiRddUAOKnz/VIS0pEcqn3bbuntmjuGP/
Tl1Cb1J6LsEiE4m1rmby4FgDw1p++l6mAcrjX5z05X+6yZIO2Gjm+rINl06C6eDN
BbVk48MXTp7DLHxAXwglRZ6fmblNIqOp8S08Fp4NBwB42Dsy/7n0Ug+KMiM8nruL
jJI6ZKb/3C04sHiddT0UwhiXavNbw5gG80R72wrN3QKBgQDY46VDkq4koJwacJI5
aucVgHNc6Iyu6Jv/ikrZmU/msua1fpWyCJp2W0YSwMjarOepbTrATKm61+s0Be4T
4E4A600sJdz2qb66sesJlov2TLZP1U9HeGWOj8Ugzo/Zr5y6LS8pyivXDPrbxSlB
c4N1+zD6nyCBE+wT3wBlKk0qBwKBgQDFq8kPSdqhTzykYO1csX2uwhbPIDtyN/Xv
2+H5r05TC5r/mG5C/5MqWzISOd7ipMoFxn17YPubtTm97iaXPE3krCC6Io2kpHbU
ZVQ4gcdRPiIkph9z84QlCaiVOH2aRCcVIEYxDhhJOjtGOFmrFIU7vxD4XFt32nW4
oVi9dR3hLwKBgAREDfcTRnuP8SIP/sBEWwEwQpScOlAiYRcYmDpJaqnl8OW29KjI
xIj5aJpr0keCyReq/1HS8C+tmYGvcCxR6Bbaie0JXZw4YHj5kN7iaCRTA+70Chgk
xRKVv1HS3j9w1ctPojLXOB+FsNVrvlD8PaSvaRo00QXY53bIlxBmUZg3AoGBAKG6
L0Jm9o3MOp1zAEE6ps341piYkoqc5odcq8KRf8/KSwKcQHpoiIu7GXh4CLf+g5u+
DqSHcNSwrZGL698I4+IYQp6H7sOqG98jGIkzBVSfNWgu0sUXlCKJiHiuQ3WYFTHf
ug4grhYboquNJzAmFewQI15QkjW5c1+gAu7fh5bZAoGAap7QSmEYdnxskJCn7JEy
0hQkeWNBQlkzLCKM+MT78jItNMGsCmFdfRgx6o0GERleGcV3eMzlm3nGGWGUry6+
cVVP6DVcoQAoBSN+Qjez4V7n7CTNrZcK7w4rEV9WZUdSJhs2ri3+mwMhrIyxfLVh
xoTCqQ6qK02cOIAPFvEmTqk=
-----END PRIVATE KEY-----)";

        ssl_ctx_->set_options(ssl::context::default_workarounds | ssl::context::no_sslv2 |
                              ssl::context::single_dh_use);

        ssl_ctx_->use_certificate_chain(boost::asio::buffer(cert_pem.data(), cert_pem.size()));

        ssl_ctx_->use_private_key(boost::asio::buffer(key_pem.data(), key_pem.size()),
                                  ssl::context::file_format::pem);

    } catch (const std::exception& e) {
        std::cerr << "Failed to setup SSL context: " << e.what() << '\n';
        throw;
    }
}
