#include "headers_parser.h"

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
        // Remove CR if present
        if (!version.empty() && version.back() == '\r') {
            version.pop_back();
        }
    }

    // Store headers part for parsing with our new functions
    size_t headers_end = request_data.find("\r\n\r\n");
    if (headers_end != std::string::npos) {
        headers = request_data.substr(0, headers_end + 2);  // Include the CRLF before empty line
        body = request_data.substr(headers_end + 4);        // Skip \r\n\r\n
    } else {
        headers = request_data;
    }
}

std::pair<std::string, std::string> HttpRequest::get_target_host_port() const {
    return findHostPort(headers + "\r\n\r\n");
}

void iterHeaders(std::string_view req, Callback &&callback) {
    size_t start = req.find("\r\n");
    if (start == std::string_view::npos)
        return;

    start += 2;  // Skip first CRLF (after request/status line)

    while (start < req.size()) {
        size_t end = req.find("\r\n", start);
        if (end == std::string_view::npos)
            break;

        // Empty line indicates end of headers
        if (end == start)
            break;

        std::string_view line = req.substr(start, end - start);

        // Find colon separator
        size_t colon_pos = line.find(':');
        if (colon_pos != std::string_view::npos) {
            std::string_view key = line.substr(0, colon_pos);
            std::string_view value = line.substr(colon_pos + 1);

            // Trim whitespace
            while (!key.empty() && (key.front() == ' ' || key.front() == '\t'))
                key.remove_prefix(1);
            while (!key.empty() && (key.back() == ' ' || key.back() == '\t'))
                key.remove_suffix(1);

            while (!value.empty() && (value.front() == ' ' || value.front() == '\t'))
                value.remove_prefix(1);
            while (!value.empty() && (value.back() == ' ' || value.back() == '\t' || value.back() == '\r'))
                value.remove_suffix(1);

            if (!key.empty()) {
                callback(key, value);
            }
        }

        start = end + 2;  // Move to next line after CRLF
    }
}

std::pair<std::string, std::string> findHostPort(std::string_view req) {
    std::string host;
    std::string port = "80";  // Default HTTP port

    iterHeaders(req, [&](std::string_view key, std::string_view value) {
        if (key == "Host") {
            std::string host_value(value);

            // Split host and port
            size_t colon_pos = host_value.find(':');
            if (colon_pos != std::string::npos) {
                host = host_value.substr(0, colon_pos);
                port = host_value.substr(colon_pos + 1);
            } else {
                host = host_value;
            }
        }
    });

    return {host, port};
}

std::optional<size_t> findContentLength(std::string_view rsp) {
    std::optional<size_t> content_length;

    iterHeaders(rsp, [&](std::string_view key, std::string_view value) {
        if (key == "Content-Length") {
            try {
                content_length = std::stoul(std::string(value));
            } catch (const std::exception &) {
                // Ignore parsing errors, return empty optional
            }
        }
    });

    return content_length;
}
