#include "headers.h"

#include <ranges>
#include <string_view>
#include <algorithm>

using namespace std::string_view_literals;
using namespace std::string_literals;
namespace rs = std::ranges;
namespace rv = std::ranges::views;

using Callback = std::function<void(std::string_view, std::string_view)>;

static constexpr auto header_end = "\r\n"sv, header_delim = ": "sv;
static constexpr size_t max_content_length = 65535, max_port = 65535;

bool equals(std::string_view s1, std::string_view s2) {
    return std::ranges::equal(s1, s2, [](const char& c1, const char& c2) {
        return std::tolower(c1) == std::tolower(c2);
    });
}

unsigned long long stoull_strict(const std::string& str) {
    size_t idx = 0;
    const unsigned long long val = std::stoull(str, &idx);

    if (idx < str.length())
        throw std::invalid_argument("String contains decimals or extra characters");

    return val;
}

void iterHeaders(const std::string_view req, Callback&& callback) {
    rs::for_each(req | rv::split(header_end) | rv::drop(1), [&](auto&& header) {
        auto delim = rs::search(header, header_delim);
        if (delim.empty())
            return;

        auto key_end = delim.begin();
        auto value_begin = std::next(delim.begin(), header_delim.size());

        callback(std::string_view(header.begin(), key_end), std::string_view(value_begin, header.end()));
    });
}

std::pair<std::string, std::string> findHostPort(const std::string_view req) {
    std::pair<std::string, std::string> host_port;

    iterHeaders(req, [&](const std::string_view name, std::string_view value) {
        if (!host_port.first.empty() || !equals(name, "Host"))
            return;

        const auto colon = value.find(':');
        if (colon == std::string_view::npos) {
            host_port.first = std::string(value);
            host_port.second = "80";
            return;
        }

        host_port.first = std::string(value.substr(0, colon));
        host_port.second = std::string(value.substr(colon + 1));

        try {
            const auto port_num = stoull_strict(host_port.second);
            if (port_num < 1 || port_num > max_port)
                throw std::invalid_argument("Invalid port number");
        } catch (const std::exception&) {
            host_port.second = "80";
        }
    });

    return host_port;
}

std::optional<size_t> findContentLength(const std::string_view rsp) {
    std::optional<size_t> content_length;

    iterHeaders(rsp, [&](const std::string_view name, const std::string_view value) {
        if (content_length || !equals(name, "Content-Length"))
            return;

        try {
            content_length = stoull_strict(std::string(value));
            if (content_length < 1 || content_length > max_content_length)
                throw std::invalid_argument("Invalid content length");
        } catch (const std::exception&) {
            content_length.reset();
        }

    });

    return content_length;
}
