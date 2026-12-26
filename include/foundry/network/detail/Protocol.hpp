#pragma once

#include <foundry/Identifier.hpp>
#include <foundry/network/Transport.hpp>

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace foundry::network::detail
{
    /// Control traffic never reaches packet subscribers. Zero is reserved for
    /// controls both as the TCP packet type and as the UDP association token.
    enum class Command : std::uint8_t
    {
        Hello = 1, ///< Initiator identifies a fresh attempt.
        Challenge, ///< Server assigns a token for UDP confirmation.
        Confirm,   ///< Client proves the UDP return path.
        Ready,     ///< All requested protocols are paired.
        Alive,     ///< Idle peer heartbeat.
        Goodbye    ///< Best-effort UDP close.
    };

    /// Fixed-size transport handshake. Multi-byte fields use the packet byte order.
    struct FOUNDRY_API Control
    {
        static constexpr std::uint16_t Version = 1; ///< Connection protocol revision.
        static constexpr std::size_t Size = 36;     ///< Exact encoded size.
        Command Action;                             ///< Protocol step.
        Transport Protocols;                        ///< Requested pair or single protocol.
        Identifier Context;                         ///< Reject connections to a different context.
        std::uint64_t Attempt;                      ///< Initiator's nonce, echoed in every response.
        std::uint64_t Token;                        ///< Server's per-connection UDP association.

        /// @return A complete control datagram, also usable inside a TCP frame.
        std::array<std::uint8_t, Size> Encode() const noexcept;
        /// @param bytes One exact control message.
        /// @return A validated message or empty for wrong format, version or bounds.
        static std::optional<Control> Parse(std::span<const std::uint8_t> bytes) noexcept;
    };

    /// Double-buffered output for an ordered byte stream. The in-flight storage
    /// is never resized while a socket is using it. Both buffers keep their capacity.
    class FOUNDRY_API FrameQueue
    {
    public:
        static constexpr std::size_t Prefix = sizeof(std::uint32_t); ///< Little-endian frame length.
        static constexpr std::size_t Limit = 256 * 1024;             ///< Upper bound on outstanding bytes per peer.

        /// @param bytes Complete application or control frame.
        /// @return False for invalid size or backpressure.
        bool Push(std::span<const std::uint8_t> bytes);
        /// @return Next batch when no write is outstanding, otherwise empty.
        std::span<const std::uint8_t> Start() noexcept;
        /// Releases a completed write's bytes.
        void Finish() noexcept;
        /// @param prefix Encoded frame size.
        /// @return Zero if outside the supported frame size range.
        static std::uint32_t GetLength(std::span<const std::uint8_t> prefix) noexcept;

    private:
        std::vector<std::uint8_t> writing; ///< Held steady through completion.
        std::vector<std::uint8_t> pending; ///< Coalesced subsequent frames.
    };
}
