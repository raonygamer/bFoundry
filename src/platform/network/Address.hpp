#pragma once

#include <asio/ip/address.hpp>

namespace foundry::network::detail
{
    /// @param address Parsed bind, destination or source address.
    /// @return Whether the address is loopback, private or link-local.
    /// @note Address scope limits accidental exposure. It cannot authenticate peers.
    inline bool LocalAddress(const asio::ip::address& address)
    {
        if (address.is_loopback())
            return true;
        if (address.is_v6())
        {
            const auto v6 = address.to_v6();
            return v6.is_link_local() || (v6.to_bytes()[0] & 0xfe) == 0xfc;
        }
        const auto bytes = address.to_v4().to_bytes();
        return bytes[0] == 10 || (bytes[0] == 172 && (bytes[1] & 0xf0) == 16) ||
               (bytes[0] == 192 && bytes[1] == 168) || (bytes[0] == 169 && bytes[1] == 254);
    }
}
