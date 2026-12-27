#pragma once

#include <foundry/network/Transport.hpp>

#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>

namespace foundry::network
{
    namespace detail
    {
        class Credentials;
        class SecureChannel;
    }

    /// SHA-256 of a peer's DER SubjectPublicKeyInfo, stable across certificate renewals.
    struct FOUNDRY_API Fingerprint
    {
        std::array<std::uint8_t, 32> Bytes = {}; ///< Network order digest bytes.

        /// @param text Exactly 64 hexadecimal digits.
        /// @return A complete nonzero key identifier, or no value on malformed input.
        static std::optional<Fingerprint> Parse(std::string_view text) noexcept;
        /// @return All 64 lowercase digits, suitable for out-of-band pinning.
        std::string Text() const;
        /// @param other Public key identifier to compare.
        /// @return Whether both identifiers name the same public key.
        bool operator==(const Fingerprint& other) const = default;
    };

    /// Shareable local credential. The runtime keeps private keys out of packet and context metadata.
    /// @note Use on the title thread, including creation and final release.
    class FOUNDRY_API NetworkIdentity
    {
    public:
        /// @return A new in-memory identity for one session or a provider failure.
        static std::expected<NetworkIdentity, Error> Generate();
        /// @param file Owner-only file. An existing invalid key is never replaced.
        /// @return A stable installation identity, created on first use, or an error.
        static std::expected<NetworkIdentity, Error> Open(const std::filesystem::path& file);
        /// @param name Local snake_case identifier for the profile.
        /// @return Identity kept in bRunner's private user settings, outside mod packages.
        static std::expected<NetworkIdentity, Error> Profile(std::string_view name);
        /// @return Shareable public key pin. A moved-from identity returns zero.
        Fingerprint GetFingerprint() const noexcept;

    private:
        friend class detail::SecureChannel;
        /// @param material Provider-owned key and certificate.
        explicit NetworkIdentity(std::shared_ptr<detail::Credentials> material) noexcept;

        std::shared_ptr<detail::Credentials> keys; ///< Lifetime shared by the registration and its channels.
    };

    /// Optional 128-bit bearer credential, exchanged only inside an authenticated channel.
    struct FOUNDRY_API AccessToken
    {
        static constexpr std::size_t Size = 16;    ///< Encoded token length in bytes.
        std::array<std::uint8_t, Size> Bytes = {}; ///< Never advertise or log the secret.

        /// @return A fresh token, or no value if the provider is unavailable.
        static std::optional<AccessToken> Generate() noexcept;
        /// @param text Exactly 32 hexadecimal digits.
        /// @return Complete token, or no value on zero or malformed input.
        static std::optional<AccessToken> Parse(std::string_view text) noexcept;
        /// @return Lowercase digits suitable for sharing in a private invitation.
        std::string Text() const;
        /// @param presented Incoming credential.
        /// @return Whether the size matches and a constant-time comparison succeeds.
        bool Matches(std::span<const std::uint8_t> presented) const noexcept;
    };

    /// Immutable registration policy, checked before opening a socket.
    /// Supplying a local identity requires authenticated transport in both directions.
    struct NetworkSecurity
    {
        bool LANOnly = false;                      ///< Limit admission and discovery to local, link-local and private addresses.
        std::optional<NetworkIdentity> Local;      ///< Endpoint credential for TLS and DTLS.
        std::optional<Fingerprint> ExpectedServer; ///< Mandatory for authenticated clients. Servers admit by peer key.
        std::optional<AccessToken> Token;          ///< Optional extra admission check before the first peer or packet callback.
    };

    /// @param output Buffer for a fresh nonce or secret. Contents are invalid on failure.
    /// @return Whether the runtime's cryptographic random generator filled the entire buffer.
    [[nodiscard]] FOUNDRY_API bool RandomBytes(std::span<std::uint8_t> output) noexcept;
}
