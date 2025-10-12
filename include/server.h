#pragma once
#include <boost/asio.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/read_until.hpp>
#include <boost/asio/use_awaitable.hpp>

#include <iostream>
#include <memory>
#include <string_view>

namespace ba = boost::asio;

ba::awaitable<void> session(std::shared_ptr<ba::ip::tcp::socket> client_socket) {
    try {
        std::string data;
        data.reserve(1024);

        for (;;) {
            char buffer[1024];
            std::size_t n = co_await client_socket->async_read_some(boost::asio::buffer(buffer), ba::use_awaitable);

            data.append(buffer, n);
            // For HTTP server, you would parse the request here and send appropriate response

            // Simple echo server implementation
            co_await async_write(*client_socket, boost::asio::buffer(buffer, n), ba::use_awaitable);
        }
    } catch (const std::exception &e) {
        std::cout << "Session exception: " << e.what() << std::endl;
    }
}

class Server {
public:
    Server(ba::io_context &io_context, short port)
        : io_context_(io_context), acceptor_(io_context, ba::ip::tcp::endpoint(ba::ip::tcp::v4(), port)),
          socket_(io_context) {
        do_accept();
    }

private:
    void do_accept() {
        acceptor_.async_accept(socket_, [this](boost::system::error_code ec) {
            {
                if (!ec) {
                    std::cout << "New client connected from: " << socket_.remote_endpoint().address().to_string() << ":"
                              << socket_.remote_endpoint().port() << std::endl;
                    auto socket_ptr = std::make_shared<ba::ip::tcp::socket>(std::move(socket_));
                    co_spawn(io_context_, session(std::move(socket_ptr)), boost::asio::detached);
                } else {
                    std::cout << "Accept error: " << ec.message() << std::endl;
                }

                // Continue accepting new connections
                do_accept();
            }
        });
    }

    ba::io_context &io_context_;
    ba::ip::tcp::acceptor acceptor_;
    ba::ip::tcp::socket socket_;
};