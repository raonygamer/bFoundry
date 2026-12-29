#include "SecureChannel.hpp"

#include <algorithm>
#include <utility>

namespace foundry::network::detail
{
    namespace
    {
        /// @param error Socket result.
        /// @return Whether the operation needs a readiness notification.
        bool Pending(const asio::error_code& error)
        {
            return error == asio::error::would_block || error == asio::error::try_again;
        }
    }

    int SecureChannel::Send(void* data, const unsigned char* bytes, std::size_t size)
    {
        auto& channel = *static_cast<SecureChannel*>(data);
        asio::error_code error;
        if (channel.tcp)
        {
            const auto written = channel.tcp->write_some(asio::buffer(bytes, size), error);
            if (Pending(error))
                return MBEDTLS_ERR_SSL_WANT_WRITE;
            return error ? MBEDTLS_ERR_SSL_INTERNAL_ERROR : static_cast<int>(written);
        }

        const std::array<asio::const_buffer, 2> buffers = { asio::buffer(channel.prefix), asio::buffer(bytes, size) };
        const auto written = channel.udp->send_to(buffers, channel.destination, 0, error);
        // A dropped datagram still consumes its sequence number. DTLS retransmits
        // handshake flights. Application datagrams retain their best-effort contract.
        if (Pending(error) || error == asio::error::no_buffer_space)
        {
            channel.lost = true;
            return static_cast<int>(size);
        }
        if (error || written != size + channel.prefix.size())
            return MBEDTLS_ERR_SSL_INTERNAL_ERROR;
        return static_cast<int>(size);
    }

    int SecureChannel::Receive(void* data, unsigned char* bytes, std::size_t size)
    {
        auto& channel = *static_cast<SecureChannel*>(data);
        if (channel.tcp)
        {
            asio::error_code error;
            const auto received = channel.tcp->read_some(asio::buffer(bytes, size), error);
            if (Pending(error))
                return MBEDTLS_ERR_SSL_WANT_READ;
            if (error == asio::error::eof)
                return 0;
            return error ? MBEDTLS_ERR_SSL_INTERNAL_ERROR : static_cast<int>(received);
        }

        const auto packet = std::exchange(channel.input, {});
        if (packet.empty() || packet.size() > size)
            return MBEDTLS_ERR_SSL_WANT_READ;
        std::ranges::copy(packet, bytes);
        return static_cast<int>(packet.size());
    }

    void SecureChannel::SetTimer(void* data, std::uint32_t intermediate, std::uint32_t final)
    {
        auto& channel = *static_cast<SecureChannel*>(data);
        channel.timed = final != 0;
        if (channel.timed)
        {
            const auto now = Clock::now();
            channel.first = now + std::chrono::milliseconds(intermediate);
            channel.last = now + std::chrono::milliseconds(final);
        }
    }

    int SecureChannel::Timer(void* data)
    {
        const auto& channel = *static_cast<SecureChannel*>(data);
        if (!channel.timed)
            return -1;
        const auto now = Clock::now();
        if (now >= channel.last)
            return 2;
        return now >= channel.first ? 1 : 0;
    }
}
