#include "headers.h"

#include <boost/asio.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/read_until.hpp>
#include <boost/asio/use_awaitable.hpp>

#include <string_view>
#include <iostream>

using boost::asio::io_context;
using boost::asio::co_spawn;
using boost::asio::async_read_until;
using boost::asio::awaitable;
using boost::asio::use_awaitable;
using boost::system::error_code;
using boost::asio::buffer;
using boost::asio::dynamic_buffer;
using boost::asio::transfer_at_least;
using boost::asio::ip::tcp;
using boost::asio::async_write;
using boost::asio::async_read;
using boost::asio::async_connect;
using boost::asio::detached;

constexpr std::string_view delimiter = "\r\n\r\n";
constexpr size_t chunk_size = 4096;

awaitable<void> session(tcp::socket client_socket, io_context& io_service) {
    std::string client_id = "unknown";
    auto log = [&client_id](std::string_view msg) {
        std::println("[{}] {}.", client_id, msg);
    };

    try {
        client_id = std::format("{}:{}",
            client_socket.remote_endpoint().address().to_string(),
            client_socket.remote_endpoint().port()
        );
        log("Client connected");

        try {
            std::string request;
            co_await async_read_until(
                client_socket, dynamic_buffer(request), delimiter, use_awaitable
            );
            log("Request received");

            const auto [host, port] = findHostPort(request);
            if (host.empty())
                co_return;
            log(std::format("Requested address - host: {}, port: {}", host, port));

            tcp::resolver resolver(io_service);
            const auto endpoints = co_await resolver.async_resolve(
                host, port, use_awaitable
            );
            log("Resolved requested address");

            tcp::socket server_socket(io_service);
            co_await async_connect(server_socket, endpoints, use_awaitable);
            log(std::format("Successfully connected to {}:{}", host, port));

            co_await async_write(server_socket, buffer(request), use_awaitable);
            log(std::format("Request forwarded to {}:{}", host, port));

            std::string response;
            co_await async_read_until(
                server_socket, dynamic_buffer(response), delimiter, use_awaitable
            );
            log(std::format("Received response from {}:{}", host, port));

            co_await async_write(client_socket, buffer(response), use_awaitable);
            log("Response forwarded to client");

            const auto content_length = findContentLength(response);
            if (!content_length.has_value())
                co_return;

            auto remaining = content_length.value();
            std::string chunk(chunk_size, '\0');
            while (remaining > 0) {
                const auto to_read = std::min(remaining, chunk.size());
                co_await async_read(server_socket, buffer(chunk.data(), to_read), use_awaitable);
                log(std::format("Read {} bytes of body from {}:{}", to_read, host, port));

                co_await async_write(client_socket, buffer(chunk.data(), to_read), use_awaitable);
                log(std::format("Forwarded {} bytes of body to {}:{}", to_read, host, port));
                remaining -= to_read;
            }
        } catch (const boost::system::system_error& e) {
            if (e.code() == boost::asio::error::eof)
                log("Client closed connection gracefully");
            else
                throw;
        }
    } catch (const std::exception& e) {
        log(std::format("Error: {}", e.what()));
    }

}

class Server {
public:
    Server(io_context& io_service, const short port): io_service_(io_service),
        acceptor_(io_service, tcp::endpoint(tcp::v4(), port)),
        socket_(io_service) { do_accept(); }

private:
    void do_accept() {
        acceptor_.async_accept(socket_, [this](const error_code &ec) {
            if (!ec) {
                co_spawn(
                    io_service_,
                    session(std::move(socket_), io_service_),
                    detached
                );

                socket_ = tcp::socket(io_service_);
            } else
                std::println("Accept failed: {}", ec.message());

            do_accept();
    });
  }

  io_context& io_service_;
  tcp::acceptor acceptor_;
  tcp::socket socket_;
};

int main(const int argc, char* argv[]) {
    try {
        if (argc != 2) {
            std::cerr << "Usage: proxy_server";
            std::cerr << " <listen_port>\n";
            return 1;
        }

        std::println("Starting the proxy-server...");
        io_context io_service(1);
        Server server(io_service, std::atoi(argv[1]));

        io_service.run();
    } catch (const std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
    }
}
