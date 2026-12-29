#pragma once

#include <foundry/Export.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>

namespace foundry::network
{
    inline constexpr std::size_t MaxTCPPacket = 65535;     ///< Maximum serialized TCP packet, application header included.
    inline constexpr std::size_t MaxUDPPacket = 65507 - 8; ///< Maximum serialized UDP packet, before the association token.

    /// Per-context UDP application budget. Larger values can require IP fragmentation.
    struct DatagramOptions
    {
        std::size_t MaxPacketSize = 1200; ///< Application header included. The transport adds a routing token and any DTLS overhead.
    };

    inline constexpr std::size_t MaxAdvertisement = 256; ///< Maximum serialized server listing, including packet header.

    /// Permitted, open or negotiated network protocols. A send selects one.
    enum class Transport : std::uint8_t
    {
        None = 0, ///< Disconnected, or select the context default for a send.
        TCP = 1,  ///< Ordered stream with length-prefixed packets.
        UDP = 2,  ///< One packet per datagram.
        Both = 3  ///< TCP and UDP on the same logical connection.
    };

    /// @param available Protocols offered.
    /// @param requested Nonempty subset required.
    /// @return Whether all requested protocols are available.
    constexpr bool Supports(Transport available, Transport requested) noexcept
    {
        const auto mask = static_cast<unsigned>(requested);
        return mask && mask <= static_cast<unsigned>(Transport::Both) && (static_cast<unsigned>(available) & mask) == mask;
    }

    /// Host binding or remote address. Listening defaults to loopback.
    struct Endpoint
    {
        std::string Address = "127.0.0.1"; ///< Numeric IPv4 or IPv6 address.
        std::uint16_t Port = 0;            ///< Zero requests an ephemeral listening port.
    };

    /// @param address Numeric IPv4 or IPv6 address.
    /// @return Whether a LAN-only endpoint may connect to this address.
    FOUNDRY_API bool IsLANAddress(std::string_view address);

    /// @return Interface address chosen by the IPv4 broadcast route, if available.
    /// @note No packet is sent. This cannot discover a router's public address.
    FOUNDRY_API std::optional<std::string> LocalIPv4();

    /// Why a network operation could not be accepted.
    enum class Error : std::uint8_t
    {
        InvalidOwner,         ///< The caller is outside its mod lifetime.
        InvalidName,          ///< Malformed or incorrectly scoped identifier.
        NameInUse,            ///< Duplicate name or collision with an existing registration.
        InvalidOptions,       ///< Invalid bounds or ambiguous default protocol.
        Closed,               ///< Expired registration, endpoint or peer.
        AlreadyOpen,          ///< This context already owns a transport.
        UnsupportedTransport, ///< Disabled protocol or one the peer did not establish.
        InvalidEndpoint,      ///< Invalid address or destination port.
        OpenFailed,           ///< The OS refused to open, bind or listen.
        EncodingFailed,       ///< Invalid packet or payload too large for this transport.
        QueueFull,            ///< Bounded output queue exhausted.
        TimedOut,             ///< Handshake or peer liveness deadline passed.
        Protocol,             ///< Peer sent invalid connection or stream framing.
        Disconnected,         ///< Remote endpoint left or a socket failed.
        Stopped,              ///< The owner closed this endpoint.
        Identity,             ///< The local identity could not be loaded or generated.
        Authentication,       ///< Peer could not prove the expected identity.
        Restricted,           ///< Endpoint outside the configured network scope.
    };

    using Result = std::expected<void, Error>; ///< Success or the reason a request was refused.

    /// @param error Network operation failure.
    /// @return Stable diagnostic for logs and tests.
    FOUNDRY_API std::string_view Describe(Error error) noexcept;
}
