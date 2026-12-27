#include "Address.hpp"

#include <foundry/network/Transport.hpp>

#include <asio/io_context.hpp>
#include <asio/ip/udp.hpp>

namespace foundry::network
{
    bool IsLANAddress(std::string_view address)
    {
        if (address.find('\0') != address.npos)
            return false;
        asio::error_code error;
        const auto parsed = asio::ip::make_address(address, error);
        return !error && detail::LocalAddress(parsed);
    }

    std::optional<std::string> LocalIPv4()
    {
        using UDP = asio::ip::udp;
        asio::io_context io(1);
        UDP::socket socket(io);
        asio::error_code error;
        socket.open(UDP::v4(), error);
        if (!error)
            socket.set_option(asio::socket_base::broadcast(true), error);
        if (!error)
            socket.connect(UDP::endpoint(asio::ip::address_v4::broadcast(), 9), error);
        if (error)
            return {};
        const auto address = socket.local_endpoint(error).address();
        if (error || address.is_unspecified() || address.is_loopback())
            return {};
        return address.to_string();
    }
}
