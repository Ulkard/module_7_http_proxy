#pragma once
#include "../include/headers_parser.h"
#include <gtest/gtest.h>

TEST(iterHeaders, Empty) {
    std::string_view empty_req = "";
    int call_count = 0;

    iterHeaders(empty_req, [&](std::string_view key, std::string_view value) { call_count++; });

    EXPECT_EQ(call_count, 0);
}

TEST(iterHeaders, SkipRequestLine) {
    std::string_view req = "GET /index.html HTTP/1.1\r\n"
                           "Host: example.com\r\n"
                           "Connection: keep-alive\r\n"
                           "\r\n";

    std::vector<std::pair<std::string, std::string>> headers;

    iterHeaders(req, [&](std::string_view key, std::string_view value) {
        headers.emplace_back(std::string(key), std::string(value));
    });

    EXPECT_EQ(headers.size(), 2);
    EXPECT_EQ(headers[0].first, "Host");
    EXPECT_EQ(headers[0].second, "example.com");
    EXPECT_EQ(headers[1].first, "Connection");
    EXPECT_EQ(headers[1].second, "keep-alive");
}

TEST(iterHeaders, SingleHeader) {
    std::string_view req = "GET / HTTP/1.1\r\n"
                           "Host: localhost:8080\r\n"
                           "\r\n";

    std::vector<std::pair<std::string, std::string>> headers;

    iterHeaders(req, [&](std::string_view key, std::string_view value) {
        headers.emplace_back(std::string(key), std::string(value));
    });

    EXPECT_EQ(headers.size(), 1);
    EXPECT_EQ(headers[0].first, "Host");
    EXPECT_EQ(headers[0].second, "localhost:8080");
}

TEST(iterHeaders, MultipleHeaders) {
    std::string_view req = "POST /api/data HTTP/1.1\r\n"
                           "Host: api.example.com\r\n"
                           "Content-Type: application/json\r\n"
                           "Content-Length: 128\r\n"
                           "User-Agent: TestClient/1.0\r\n"
                           "\r\n"
                           "{\"data\": \"test\"}";

    std::vector<std::pair<std::string, std::string>> headers;

    iterHeaders(req, [&](std::string_view key, std::string_view value) {
        headers.emplace_back(std::string(key), std::string(value));
    });

    EXPECT_EQ(headers.size(), 4);
    EXPECT_EQ(headers[0].first, "Host");
    EXPECT_EQ(headers[0].second, "api.example.com");
    EXPECT_EQ(headers[1].first, "Content-Type");
    EXPECT_EQ(headers[1].second, "application/json");
    EXPECT_EQ(headers[2].first, "Content-Length");
    EXPECT_EQ(headers[2].second, "128");
    EXPECT_EQ(headers[3].first, "User-Agent");
    EXPECT_EQ(headers[3].second, "TestClient/1.0");
}

TEST(iterHeaders, MultipleSameHeaders) {
    std::string_view req = "GET / HTTP/1.1\r\n"
                           "X-Custom: value1\r\n"
                           "X-Custom: value2\r\n"
                           "X-Custom: value3\r\n"
                           "\r\n";

    std::vector<std::pair<std::string, std::string>> headers;

    iterHeaders(req, [&](std::string_view key, std::string_view value) {
        headers.emplace_back(std::string(key), std::string(value));
    });

    EXPECT_EQ(headers.size(), 3);
    for (const auto &header : headers) {
        EXPECT_EQ(header.first, "X-Custom");
    }
    EXPECT_EQ(headers[0].second, "value1");
    EXPECT_EQ(headers[1].second, "value2");
    EXPECT_EQ(headers[2].second, "value3");
}

TEST(iterHeaders, TrimsWhitespace) {
    std::string_view req = "GET / HTTP/1.1\r\n"
                           "  Content-Type  :  application/json  \r\n"
                           "Authorization:\tBearer token123\t\r\n"
                           "\tX-API-Key\t:\tvalue\t\r\n"
                           "\r\n";

    std::vector<std::pair<std::string, std::string>> headers;

    iterHeaders(req, [&](std::string_view key, std::string_view value) {
        headers.emplace_back(std::string(key), std::string(value));
    });

    EXPECT_EQ(headers.size(), 3);
    EXPECT_EQ(headers[0].first, "Content-Type");
    EXPECT_EQ(headers[0].second, "application/json");
    EXPECT_EQ(headers[1].first, "Authorization");
    EXPECT_EQ(headers[1].second, "Bearer token123");
    EXPECT_EQ(headers[2].first, "X-API-Key");
    EXPECT_EQ(headers[2].second, "value");
}

TEST(findHostPort, Simple) {
    std::string_view req = "GET /index.html HTTP/1.1\r\n"
                           "Host: example.com\r\n"
                           "\r\n";

    auto [host, port] = findHostPort(req);
    EXPECT_EQ(host, "example.com");
    EXPECT_EQ(port, "80");
}

TEST(findHostPort, WithPort) {
    std::string_view req = "GET /api/data HTTP/1.1\r\n"
                           "Host: localhost:3000\r\n"
                           "Content-Type: application/json\r\n"
                           "\r\n";

    auto [host, port] = findHostPort(req);
    EXPECT_EQ(host, "localhost");
    EXPECT_EQ(port, "3000");
}

TEST(findHostPort, NoHost) {
    std::string_view req = "GET /test HTTP/1.1\r\n"
                           "User-Agent: TestClient\r\n"
                           "Accept: */*\r\n"
                           "\r\n";

    auto [host, port] = findHostPort(req);
    EXPECT_TRUE(host.empty());
    EXPECT_EQ(port, "80");
}

TEST(findContentLength, Simple) {
    std::string_view rsp = "HTTP/1.1 200 OK\r\n"
                           "Content-Type: text/plain\r\n"
                           "Content-Length: 256\r\n"
                           "\r\n"
                           "Hello World";

    auto content_length = findContentLength(rsp);
    EXPECT_TRUE(content_length.has_value());
    EXPECT_EQ(content_length.value(), 256);
}

TEST(findContentLength, NoContentLength) {
    std::string_view rsp = "HTTP/1.1 200 OK\r\n"
                           "Content-Type: text/plain\r\n"
                           "Connection: close\r\n"
                           "\r\n"
                           "Hello World";

    auto content_length = findContentLength(rsp);
    EXPECT_FALSE(content_length.has_value());
}

TEST(findContentLength, InvalidContentLength) {
    std::string_view rsp = "HTTP/1.1 200 OK\r\n"
                           "Content-Length: invalid\r\n"
                           "\r\n";

    auto content_length = findContentLength(rsp);
    EXPECT_FALSE(content_length.has_value());
}
