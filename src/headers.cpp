#include "headers.h"

#include <ranges>
#include <string_view>
#include <algorithm>

using namespace std::string_view_literals;
namespace rs = std::ranges;
namespace rv = std::ranges::views;

using Callback = std::function<void(std::string_view, std::string_view)>;

static constexpr auto header_end = "\r\n"sv, header_delim = ": "sv;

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
        if (!host_port.first.empty() || name != "Host")
            return;

        const auto colon = value.find(':');
        if (colon == std::string_view::npos) {
            host_port.first = std::string(value);
            host_port.second = "80";
            return;
        }

        host_port.first = std::string(value.substr(0, colon));
        host_port.second = std::string(value.substr(colon + 1));
    });

    return host_port;
}

std::optional<size_t> findContentLength(const std::string_view rsp) {
    std::optional<size_t> content_length;

    iterHeaders(rsp, [&](const std::string_view name, const std::string_view value) {
        if (content_length || name != "Content-Length")
            return;

        content_length = std::stoull(std::string(value));
    });

    return content_length;
}
