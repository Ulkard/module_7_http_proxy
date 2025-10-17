#pragma once
#include <boost/asio.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/read_until.hpp>
#include <boost/asio/use_awaitable.hpp>

#include <cstdio>
#include <iostream>
#include <memory>
#include <print>
#include <string_view>
#include <thread>

#include "headers_parser.h"

namespace ba = boost::asio;

// Forward request to target server and relay response back to client
ba::awaitable<void> forwardRequest(std::shared_ptr<ba::ip::tcp::socket> client_socket, const HttpRequest &request) {
    try {
        auto [host, port] = request.get_target_host_port();

        if (host.empty()) {
            throw std::runtime_error("No Host header found in request");
        }

        // Resolve target server
        ba::ip::tcp::resolver resolver(client_socket->get_executor());
        auto endpoints = co_await resolver.async_resolve(host, port, ba::use_awaitable);

        // Connect to target server
        ba::ip::tcp::socket server_socket(client_socket->get_executor());
        co_await ba::async_connect(server_socket, endpoints, ba::use_awaitable);

        std::println("Connected to target: {}:{}", host, port);

        // Reconstruct and forward the HTTP request
        std::ostringstream request_stream;
        request_stream << request.method << " " << request.url << " " << request.version << "\r\n";

        // Use iterHeaders to process and filter headers
        iterHeaders(request.headers + std::string(delimiter), [&](std::string_view key, std::string_view value) {
            // Skip proxy-specific headers
            if ((key != "Proxy-Connection") && (key != "Proxy-Authorization")) {
                request_stream << key << ": " << value << "\r\n";
            }
        });
        request_stream << "\r\n";
        request_stream << request.body;
        std::string full_request = request_stream.str();

        // Send request to target server
        co_await ba::async_write(server_socket, ba::buffer(full_request), ba::use_awaitable);

        // Relay response back to client
        char buffer[8192];
        for (;;) {
            std::size_t n = co_await server_socket.async_read_some(ba::buffer(buffer), ba::use_awaitable);
            if (n == 0)
                break;

            co_await ba::async_write(*client_socket, ba::buffer(buffer, n), ba::use_awaitable);
        }

    } catch (const std::exception &e) {
        std::println(stderr, "forward_request failed: {}", e.what());
    }
}

ba::awaitable<void> session(std::shared_ptr<ba::ip::tcp::socket> client_socket) {
    try {
        // Read until we get the complete headers (double CRLF)
        ba::streambuf buffer;
        std::size_t n = co_await ba::async_read_until(*client_socket, buffer, delimiter, ba::use_awaitable);

        // Extract headers
        std::istream stream(&buffer);
        std::string request_data;
        request_data.resize(n);
        stream.read(&request_data[0], n);

        // Parse HTTP request
        HttpRequest request(request_data);
        auto [host, port] = request.get_target_host_port();
        std::println("Proxy request: {} {} -> {}:{}", request.method, request.url, host, port);

        // Check if there's a Content-Length header for body reading
        auto content_length = findContentLength(request_data);
        if (content_length.has_value() && content_length > 0) {
            size_t body_received = request.body.size();
            if (body_received < content_length) {
                size_t remaining = content_length.value() - body_received;
                std::string body_data;
                body_data.resize(remaining);

                n = co_await ba::async_read(*client_socket, ba::buffer(body_data), ba::use_awaitable);
                request.body.append(body_data.data(), n);
            }
        }

        // Forward the request to target server
        co_await forwardRequest(client_socket, request);

    } catch (const std::exception &e) {
        std::println(stderr, "Proxy session exception: {}", e.what());
    }
}

class Server {
public:
    Server(ba::io_context &io_context, short port)
        : io_context_(io_context),
          acceptor_(io_context, ba::ip::tcp::endpoint(ba::ip::make_address("127.0.0.1"), port)), socket_(io_context) {
        doAccept();
    }

private:
    void doAccept() {
        acceptor_.async_accept(socket_, [this](boost::system::error_code ec) {
            {
                if (!ec) {
                    std::println("New client connected from: {}:{}", socket_.remote_endpoint().address().to_string(),
                                 socket_.remote_endpoint().port());
                    auto socket_ptr = std::make_shared<ba::ip::tcp::socket>(std::move(socket_));
                    co_spawn(io_context_, session(std::move(socket_ptr)), boost::asio::detached);
                } else {
                    std::println(stderr, "Accept error: {}", ec.message());
                }

                // Continue accepting new connections
                doAccept();
            }
        });
    }

    ba::io_context &io_context_;
    ba::ip::tcp::acceptor acceptor_;
    ba::ip::tcp::socket socket_;
};
