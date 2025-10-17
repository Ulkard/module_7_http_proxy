#include "headers_parser.h"
#include "server.h"
#include <print>

int main(int argc, char *argv[]) {
    try {
        if (argc != 2) {
            std::println(std::cerr, "Usage: proxy_server\n <listen_port>\n");
            return 1;
        }
        ba::io_context io_context(1);
        Server server(io_context, std::atoi(argv[1]));
        io_context.run();

    } catch (const std::exception &e) {
        std::println(std::cerr, "Exception: {}", e.what());
    }

    return 0;
}
