#pragma once

#include <foundry/network/Identity.hpp>

#include <asio/ip/tcp.hpp>
#include <asio/ip/udp.hpp>
#include <mbedtls/ssl.h>
#include <mbedtls/ssl_cookie.h>

#include <chrono>

namespace foundry::network::detail
{
    /// Per-listener DTLS anti-amplification cookie provider shared by pending clients.
    class Cookies
    {
    public:
        /// Initialize one cookie key.
        Cookies();
        /// Erase the cookie key.
        ~Cookies();
        Cookies(const Cookies&) = delete;
        Cookies& operator=(const Cookies&) = delete;

        mbedtls_ssl_cookie_ctx Context; ///< Owned until the last socket closes.
        bool Ready = false;             ///< Refuse to serve unverified addresses on initialization failure.
    };

    /// Result of a bounded, nonblocking record operation.
    enum class Progress
    {
        Done,   ///< Handshake complete or bytes transferred.
        Read,   ///< Wait for input or a DTLS retransmission.
        Write,  ///< Wait for stream output space.
        Cookie, ///< Stateless address challenge sent. Discard the handshake state.
        Failed, ///< End of stream or fatal alert.
    };

    /// A TLS stream, a standalone DTLS channel or an authenticated stream's companion DTLS channel.
    /// All operations run on the network service's polling thread.
    class SecureChannel
    {
    public:
        static constexpr std::size_t Maximum = 16384;  ///< DTLS application record limit.
        static constexpr std::size_t Overhead = 64;    ///< Space for the record header, explicit nonce and tag.
        static constexpr std::size_t Handshake = 1200; ///< Minimum receive budget even for tiny application messages.

        /// Initialize one empty provider context.
        SecureChannel();
        /// Release pending handshake, session keys and provider state.
        ~SecureChannel();
        SecureChannel(const SecureChannel&) = delete;
        SecureChannel& operator=(const SecureChannel&) = delete;

        /// @param policy Credential and server identity required by this context.
        /// @param server Whether to accept incoming connections.
        /// @param socket Already connected nonblocking socket.
        /// @return Whether the channel can negotiate TLS.
        bool Stream(const NetworkSecurity& policy, bool server, asio::ip::tcp::socket& socket);

        /// @param policy Local credentials and server pin.
        /// @param socket Listener's or client's UDP socket.
        /// @param peer Datagram sender or destination.
        /// @param token Outer association prefix, zero for standalone UDP.
        /// @param stream Already authenticated TLS channel for dual-transport sessions.
        /// @param cookies Listener cookie provider, null on a client.
        /// @param budget Maximum application bytes per packet.
        /// @return Whether DTLS can be started for this destination.
        bool Datagram(const NetworkSecurity& policy, asio::ip::udp::socket& socket, const asio::ip::udp::endpoint& peer, std::uint64_t token, SecureChannel* stream, Cookies* cookies, std::size_t budget);

        /// @return Current handshake status. A successful handshake includes peer authentication.
        Progress Advance();
        /// @param destination Remaining stream space or space for one complete UDP message.
        /// @return Status and the number of plaintext bytes delivered.
        std::pair<Progress, std::size_t> Read(std::span<std::uint8_t> destination);
        /// @param source Framed stream data or one complete UDP message.
        /// @return Status and the number of plaintext bytes consumed.
        std::pair<Progress, std::size_t> Write(std::span<const std::uint8_t> source);
        /// @param packet One encrypted datagram, borrowed until the current receive callback returns.
        void Input(std::span<const std::uint8_t> packet) noexcept;
        /// @return Whether peer authentication finished successfully.
        bool Ready() const noexcept;
        /// @return Authenticated public key after negotiation.
        const Fingerprint& Remote() const noexcept;
        /// @return Endpoint to which this DTLS association is bound.
        const asio::ip::udp::endpoint& Destination() const noexcept;

    private:
        /// @param policy Local credential and server pin.
        /// @param server Listener role.
        /// @param stream Companion stream, or null for certificate authentication.
        /// @param cookies DTLS listener provider.
        /// @return Whether all security options were accepted.
        bool Configure(const NetworkSecurity& policy, bool server, SecureChannel* stream, Cookies* cookies);
        /// @param stream Authenticated TLS 1.3 stream.
        /// @return True after binding DTLS to the same handshake.
        bool Bind(SecureChannel& stream);
        /// @param data Channel under verification.
        /// @param certificate Parsed peer certificate.
        /// @param depth Depth in the chain.
        /// @param flags Provider validation errors.
        /// @return Zero for an accepted key, a fatal certificate error otherwise.
        static int Verify(void* data, mbedtls_x509_crt* certificate, int depth, std::uint32_t* flags);
        /// @param data Channel owning the transfer.
        /// @param bytes Encoded records.
        /// @param size Bytes to send.
        /// @return Bytes sent or a provider error.
        static int Send(void* data, const unsigned char* bytes, std::size_t size);
        /// @param data Channel owning the transfer.
        /// @param bytes Encrypted record buffer.
        /// @param size Capacity of the buffer.
        /// @return Bytes received or a provider error.
        static int Receive(void* data, unsigned char* bytes, std::size_t size);
        /// @param data Channel timer.
        /// @param intermediate Initial timeout in milliseconds.
        /// @param final Final timeout, zero to cancel.
        static void SetTimer(void* data, std::uint32_t intermediate, std::uint32_t final);
        /// @param data Channel timer.
        /// @return Mbed TLS timer state.
        static int Timer(void* data);

        using Clock = std::chrono::steady_clock;  ///< Retransmission deadlines follow wall time.
        mbedtls_ssl_config config;                ///< Borrowed by the session until destruction.
        mbedtls_ssl_context session;              ///< Keys, record sequence and receive window.
        std::shared_ptr<Credentials> credentials; ///< Keep key handles valid until the provider releases them.
        std::optional<Fingerprint> expected;      ///< Required remote key on a client.
        Fingerprint remote;                       ///< Verified after CertificateVerify and Finished.
        asio::ip::tcp::socket* tcp = nullptr;     ///< Single connected stream, owned by the driver.
        asio::ip::udp::socket* udp = nullptr;     ///< Shared datagram socket.
        asio::ip::udp::endpoint destination;      ///< Peer address for UDP only.
        std::span<const std::uint8_t> input;      ///< Current borrowed datagram.
        std::array<std::uint8_t, 8> prefix = {};  ///< Public routing token for a dual-transport link.
        Clock::time_point first;                  ///< Intermediate timer deadline.
        Clock::time_point last;                   ///< Final timer deadline.
        bool timed = false;                       ///< Timer armed.
        bool ready = false;                       ///< Handshake succeeded.
        bool lost = false;                        ///< Datagram dropped by local socket backpressure.
    };
}
