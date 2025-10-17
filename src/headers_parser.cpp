#include "headers_parser.h"

#include <cstddef>
#include <ranges>
#include <sstream>
#include <string_view>

using namespace std::string_view_literals;

using Callback = std::function<void(std::string_view, std::string_view)>;

HttpRequest::HttpRequest(const std::string &request_data) {
    std::istringstream stream(request_data);
    std::string line;

    // Parse request line
    if (std::getline(stream, line)) {
        std::istringstream request_line(line);
        request_line >> method >> url >> version;
    }

    size_t headers_end = request_data.find(delimiter);
    if (headers_end != std::string::npos) {
        headers = request_data.substr(0, headers_end + 2);  // Include the CRLF before empty line
        body = request_data.substr(headers_end + delimiter.size());
    } else {
        headers = request_data;
    }
}

std::pair<std::string, std::string> HttpRequest::get_target_host_port() const {
    return findHostPort(headers + std::string(delimiter));
}

constexpr auto trimView(std::string_view str) {
    auto start = std::ranges::find_if_not(str, [](char c) { return c == ' ' || c == '\t' || c == '\r'; });
    auto end = std::ranges::find_if_not(std::string_view(str).rbegin(), std::string_view(str).rend(), [](char c) {
                   return c == ' ' || c == '\t' || c == '\r';
               }).base();
    return (start < end) ? std::string_view(start, end - start) : std::string_view{};
};

void iterHeaders(std::string_view req, Callback &&callback) {
    // Split by lines and skip the request/status line
    auto lines = req | std::views::split("\r\n"sv) |
                 std::views::transform([](auto &&range) { return std::string_view(range.begin(), range.end()); }) |
                 std::views::drop(1);  // Skip request/status line

    for (auto line : lines) {
        if (line.empty())
            break;

        auto colon_pos = line.find(':');
        if (colon_pos == std::string_view::npos)
            continue;

        auto key = trimView(line.substr(0, colon_pos));
        auto value = trimView(line.substr(colon_pos + 1));

        if (!key.empty()) {
            callback(key, value);
        }
    }
}

std::pair<std::string, std::string> findHostPort(std::string_view req) {
    std::string host;
    std::string port = "80";  // Default HTTP port

    iterHeaders(req, [&](std::string_view key, std::string_view value) {
        if (key == "Host") {
            auto host_value = std::string(value);
            auto parts = host_value | std::views::split(':') |
                         std::views::transform([](auto &&range) { return std::string(range.begin(), range.end()); }) |
                         std::ranges::to<std::vector<std::string>>();

            if (parts.size() >= 2) {
                host = parts[0];
                port = parts[1];
            } else if (!parts.empty()) {
                host = parts[0];
            }
        }
    });

    return {host, port};
}

std::optional<size_t> findContentLength(std::string_view rep) {
    std::optional<size_t> content_length;

    iterHeaders(rep, [&](std::string_view key, std::string_view value) {
        if (key == "Content-Length") {
            size_t result;
            auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), result);

            if (ec == std::errc{}) {
                content_length = result;
            }
        }
    });

    return content_length;
}
