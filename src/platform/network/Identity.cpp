#include "Credentials.hpp"
#include "IdentityFile.hpp"

#include <foundry/Identifier.hpp>

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>
#include <mbedtls/platform_util.h>

#include <charconv>
#include <utility>

namespace foundry::network
{
    namespace
    {
        /// Temporary DER buffer scrubbed on success and every error path.
        struct Secret
        {
            std::array<std::uint8_t, 256> Bytes = {}; ///< Bounded to the local P-256 key format.

            /// Erase all copies made for the filesystem.
            ~Secret()
            {
                mbedtls_platform_zeroize(Bytes.data(), Bytes.size());
            }
        };

        /// @tparam Value Network identifier or access credential.
        /// @param text Exact hexadecimal representation.
        /// @return Decoded nonzero bytes of the requested width.
        template <typename Value>
        std::optional<Value> ParseBytes(std::string_view text) noexcept
        {
            Value result;
            if (text.size() != 2 * result.Bytes.size())
                return {};
            for (auto& byte : result.Bytes)
            {
                const auto* end = text.data() + 2;
                const auto parsed = std::from_chars(text.data(), end, byte, 16);
                if (parsed.ec != std::errc{} || parsed.ptr != end)
                    return {};
                text.remove_prefix(2);
            }
            if (result.Bytes == Value{}.Bytes)
                return {};
            return result;
        }

        /// @param bytes Key fingerprint or access credential.
        /// @return Exact-width lowercase hexadecimal text.
        std::string FormatBytes(std::span<const std::uint8_t> bytes)
        {
            constexpr std::string_view Digits = "0123456789abcdef";
            std::string text;
            text.reserve(bytes.size() * 2);
            for (const auto byte : bytes)
            {
                text.push_back(Digits[byte >> 4]);
                text.push_back(Digits[byte & 15]);
            }
            return text;
        }
    }

    std::optional<Fingerprint> Fingerprint::Parse(std::string_view text) noexcept
    {
        return ParseBytes<Fingerprint>(text);
    }

    std::string Fingerprint::Text() const
    {
        return FormatBytes(Bytes);
    }

    std::optional<AccessToken> AccessToken::Generate() noexcept
    {
        AccessToken token;
        if (!RandomBytes(token.Bytes) || token.Bytes == AccessToken{}.Bytes)
            return {};
        return token;
    }

    std::optional<AccessToken> AccessToken::Parse(std::string_view text) noexcept
    {
        return ParseBytes<AccessToken>(text);
    }

    std::string AccessToken::Text() const
    {
        return FormatBytes(Bytes);
    }

    NetworkIdentity::NetworkIdentity(std::shared_ptr<detail::Credentials> material) noexcept :
        keys(std::move(material))
    {
    }

    std::expected<NetworkIdentity, Error> NetworkIdentity::Generate()
    {
        auto material = std::make_shared<detail::Credentials>();
        if (!material->Initialize({}))
            return std::unexpected(Error::Identity);
        return NetworkIdentity(std::move(material));
    }

    std::expected<NetworkIdentity, Error> NetworkIdentity::Open(const std::filesystem::path& file)
    {
        Secret key;
        const auto length = detail::ReadIdentity(file, key.Bytes);
        if (!length)
            return std::unexpected(Error::Identity);
        auto material = std::make_shared<detail::Credentials>();
        if (!material->Initialize(std::span(key.Bytes).first(*length)))
            return std::unexpected(Error::Identity);
        if (!*length)
        {
            const int bytes = mbedtls_pk_write_key_der(&material->Key, key.Bytes.data(), key.Bytes.size());
            if (bytes <= 0 || !detail::WriteIdentity(file, std::span(key.Bytes).last(static_cast<std::size_t>(bytes))))
                return std::unexpected(Error::Identity);
        }
        return NetworkIdentity(std::move(material));
    }

    std::expected<NetworkIdentity, Error> NetworkIdentity::Profile(std::string_view name)
    {
        if (!Identifier::IsName(name))
            return std::unexpected(Error::InvalidName);
        const std::unique_ptr<char, decltype(&SDL_free)> base(SDL_GetPrefPath("", "brunner"), SDL_free);
        if (!base)
            return std::unexpected(Error::Identity);
        const auto directory = std::filesystem::path(reinterpret_cast<const char8_t*>(base.get())) / "network";
        std::error_code error;
        std::filesystem::create_directories(directory, error);
        if (error)
            return std::unexpected(Error::Identity);
        return Open(directory / (std::string(name) + ".key"));
    }

    Fingerprint NetworkIdentity::GetFingerprint() const noexcept
    {
        return keys ? keys->ID : Fingerprint{};
    }
}
