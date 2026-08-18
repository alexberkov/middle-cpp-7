#include <gtest/gtest.h>
#include "headers.h"

#include <string>
#include <utility>
#include <vector>

using Headers = std::vector<std::pair<std::string, std::string>>;

Headers collectHeaders(const std::string_view req) {
    Headers headers;
    iterHeaders(req, [&](const std::string_view name, const std::string_view value) {
        headers.emplace_back(name, value);
    });
    return headers;
}

TEST(iterHeaders, Empty) {
    const auto headers = collectHeaders("");
    EXPECT_TRUE(headers.empty());
}

TEST(iterHeaders, SkipRequestLine) {
    const auto headers = collectHeaders("GET / HTTP/1.1\r\n");
    EXPECT_TRUE(headers.empty());
}

TEST(iterHeaders, SingleHeader) {
    const auto headers = collectHeaders(
        "GET / HTTP/1.1\r\n"
        "Host: example.com\r\n\r\n"
    );

    ASSERT_EQ(headers.size(), 1);
    EXPECT_EQ(headers[0].first, "Host");
    EXPECT_EQ(headers[0].second, "example.com");
}

TEST(iterHeaders, MultipleHeaders) {
    const auto headers = collectHeaders(
        "GET / HTTP/1.1\r\n"
        "Host: example.com\r\n"
        "Accept: */*\r\n\r\n"
    );

    ASSERT_EQ(headers.size(), 2);

    EXPECT_EQ(headers[0].first, "Host");
    EXPECT_EQ(headers[0].second, "example.com");

    EXPECT_EQ(headers[1].first, "Accept");
    EXPECT_EQ(headers[1].second, "*/*");
}

TEST(iterHeaders, MultipleSameHeaders) {
    const auto headers = collectHeaders(
        "GET / HTTP/1.1\r\n"
        "Set-Cookie: a=1\r\n"
        "Set-Cookie: b=2\r\n\r\n"
    );

    ASSERT_EQ(headers.size(), 2);

    EXPECT_EQ(headers[0].first, "Set-Cookie");
    EXPECT_EQ(headers[0].second, "a=1");

    EXPECT_EQ(headers[1].first, "Set-Cookie");
    EXPECT_EQ(headers[1].second, "b=2");
}

TEST(findHostPort, Simple) {
    const auto [host, port] = findHostPort(
        "GET / HTTP/1.1\r\n"
        "Host: example.com:8080\r\n\r\n"
    );

    EXPECT_EQ(host, "example.com");
    EXPECT_EQ(port, "8080");

    const auto [host_without_port, default_port] = findHostPort(
        "GET / HTTP/1.1\r\n"
        "Host: example.com\r\n\r\n"
    );

    EXPECT_EQ(host_without_port, "example.com");
    EXPECT_EQ(default_port, "80");

    const auto [case_insensitive_host, other_port] = findHostPort(
        "GET / HTTP/1.1\r\n"
        "HoSt: example.com:8000\r\n\r\n"
    );

    EXPECT_EQ(case_insensitive_host, "example.com");
    EXPECT_EQ(other_port, "8000");
}

TEST(findHostPort, NoHost) {
    const auto [host, port] = findHostPort(
        "GET / HTTP/1.1\r\n"
        "Accept: */*\r\n\r\n"
    );

    EXPECT_TRUE(host.empty());
    EXPECT_TRUE(port.empty());
}

TEST(findHostPort, InvalidPort) {
    EXPECT_EQ(findHostPort(
        "GET / HTTP/1.1\r\n"
        "Host: example.com:-123\r\n\r\n"
    ).second, "80");

    EXPECT_EQ(findHostPort(
        "GET / HTTP/1.1\r\n"
        "Host: example.com:3.14\r\n\r\n"
    ).second, "80");

    EXPECT_EQ(findHostPort(
        "GET / HTTP/1.1\r\n"
        "Host: example.com:abcd\r\n\r\n"
    ).second, "80");

    EXPECT_EQ(findHostPort(
        "GET / HTTP/1.1\r\n"
        "Host: example.com:100500\r\n\r\n"
    ).second, "80");
}

TEST(findContentLength, Simple) {
    const auto content_length = findContentLength(
        "HTTP/1.1 200 OK\r\n"
        "Content-Length: 4096\r\n\r\n"
    );

    ASSERT_TRUE(content_length.has_value());
    EXPECT_EQ(content_length.value(), 4096);
}

TEST(findContentLength, Invalid) {
    EXPECT_FALSE(findContentLength(
        "HTTP/1.1 200 OK\r\n"
        "Content-Length: -123\r\n\r\n"
    ).has_value());

    EXPECT_FALSE(findContentLength(
        "HTTP/1.1 200 OK\r\n"
        "Content-Length: 3.14\r\n\r\n"
    ).has_value());

    EXPECT_FALSE(findContentLength(
        "HTTP/1.1 200 OK\r\n"
        "Content-Length: abcd\r\n\r\n"
    ).has_value());

    EXPECT_FALSE(findContentLength(
        "HTTP/1.1 200 OK\r\n"
        "Content-Length: 100500\r\n\r\n"
    ).has_value());
}

TEST(findContentLength, NoContentLength) {
    const auto content_length = findContentLength(
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/html\r\n\r\n"
    );

    EXPECT_FALSE(content_length.has_value());
}
