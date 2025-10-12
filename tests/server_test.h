#pragma once
#include "server.h"
#include <gtest/gtest.h>

namespace ba = boost::asio;

class ProxyServerTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Start proxy server in a separate thread
        server_thread = std::thread([this]() {
            try {
                Server server(io_context, proxy_port);
                io_context.run();
            } catch (const std::exception &e) {
                FAIL() << "Proxy server failed: " << e.what();
            }
        });

        // Give server time to start
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    void TearDown() override { io_context.stop(); }

    std::string make_http_request(const std::string &method, const std::string &path,
                                  const std::string &host = "httpbin.org") {
        return method + " " + path +
               " HTTP/1.1\r\n"
               "Host: " +
               host +
               "\r\n"
               "User-Agent: TestClient/1.0\r\n"
               "Accept: */*\r\n"
               "Content-Length: 0\r\n"
               "\r\n";
    }

    ba::io_context io_context;
    std::thread server_thread;
    const short proxy_port = 5555;
    const std::string proxy_host = "127.0.0.1";
};

// Test single connection to proxy
TEST_F(ProxyServerTest, SingleConnection) {
    ba::io_context io_context;
    ba::ip::tcp::socket socket(io_context);

    // Connect to proxy
    ba::ip::tcp::resolver resolver(io_context);
    auto endpoints = resolver.resolve(proxy_host, std::to_string(proxy_port));

    bool connected = false;
    boost::system::error_code ec;
    ba::async_connect(socket, endpoints, [&](const boost::system::error_code &error, const ba::ip::tcp::endpoint &) {
        ec = error;
        connected = !error;
    });

    io_context.run_for(std::chrono::seconds(2));

    EXPECT_TRUE(connected) << "Failed to connect to proxy: " << ec.message();
    EXPECT_TRUE(socket.is_open());
}

// Test HTTP request through proxy
TEST_F(ProxyServerTest, SingleHTTPRequest) {
    ba::io_context io_context;
    ba::ip::tcp::socket socket(io_context);

    // Connect to proxy
    ba::ip::tcp::resolver resolver(io_context);
    auto endpoints = resolver.resolve(proxy_host, std::to_string(proxy_port));
    ba::connect(socket, endpoints);

    // Send HTTP request through proxy
    std::string request = make_http_request("GET", "/get");
    ba::write(socket, ba::buffer(request));

    // Read response (with timeout)
    ba::deadline_timer timer(io_context);
    timer.expires_from_now(boost::posix_time::seconds(5));

    std::string response;
    bool response_received = false;
    char buffer[1024];

    ba::async_read(socket, ba::buffer(buffer, sizeof(buffer)),
                   [&](const boost::system::error_code &error, std::size_t length) {
                       if (!error) {
                           response.assign(buffer, length);
                           response_received = true;
                       }
                       timer.cancel();
                   });

    timer.async_wait([&](const boost::system::error_code &) { socket.cancel(); });

    io_context.run();

    EXPECT_TRUE(response_received) << "No response received from proxy";
    if (response_received) {
        // Check if it's a valid HTTP response
        EXPECT_TRUE(response.find("HTTP/1.1") != std::string::npos || response.find("HTTP/1.0") != std::string::npos);
    }
}

// Test multiple sequential connections
TEST_F(ProxyServerTest, MultipleSequentialConnections) {
    const int num_connections = 5;

    for (int i = 0; i < num_connections; ++i) {
        ba::io_context io_context;
        ba::ip::tcp::socket socket(io_context);

        ba::ip::tcp::resolver resolver(io_context);
        auto endpoints = resolver.resolve(proxy_host, std::to_string(proxy_port));

        boost::system::error_code ec;
        ba::connect(socket, endpoints, ec);

        EXPECT_FALSE(ec) << "Connection " << i << " failed: " << ec.message();
        EXPECT_TRUE(socket.is_open()) << "Socket " << i << " is not open";

        if (socket.is_open()) {
            // Send a simple request
            std::string request = make_http_request("GET", "/get");
            ba::write(socket, ba::buffer(request));

            // Don't wait for full response to keep test fast
            socket.close();
        }
    }
}