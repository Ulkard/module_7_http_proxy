#pragma once

#include <functional>
#include <optional>
#include <string>

using Callback = std::function<void(std::string_view, std::string_view)>;
constexpr std::string_view delimiter = "\r\n\r\n";

struct HttpRequest {
    std::string method;
    std::string url;
    std::string version;
    std::string headers;
    std::string body;

    explicit HttpRequest(const std::string &request_data);
    std::pair<std::string, std::string> get_target_host_port() const;
};

void iterHeaders(std::string_view req, Callback &&callback);
std::pair<std::string, std::string> findHostPort(std::string_view req);
std::optional<size_t> findContentLength(std::string_view rep);
