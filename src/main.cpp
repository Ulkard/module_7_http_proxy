#include "headers.h"
#include "server.h"

constexpr std::string_view delimiter = "\r\n\r\n";

int main(int argc, char *argv[]) {
    try {
        if (argc != 2) {
            std::cerr << "Usage: proxy_server";
            std::cerr << " <listen_port>\n";
            return 1;
        }
        ba::io_context io_context(1);
        Server server(io_context, std::atoi(argv[1]));
        io_context.run();

    } catch (const std::exception &e) {
        std::cerr << "Exception: " << e.what() << std::endl;
    }
}
