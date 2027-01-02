#pragma once

#include <charconv>
#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace foundry
{
    /// Three-component contract version. The four bytes occupy the original ABI revision slot.
    struct alignas(4) Version
    {
        std::uint16_t Major = 0; ///< Incompatible contract generation.
        std::uint8_t Minor = 0;  ///< Backwards-compatible additions.
        std::uint8_t Patch = 0;  ///< Compatible corrections.

        /// @param other Version in the same domain.
        /// @return Lexicographic ordering by major, minor and patch.
        constexpr auto operator<=>(const Version& other) const noexcept = default;

        /// @param minimum Oldest version understood by the consumer.
        /// @return Whether this provider can serve the required contract.
        constexpr bool Supports(Version minimum) const noexcept
        {
            return Major == minimum.Major && *this >= minimum;
        }

        /// @return Loader query argument, least significant component first in memory on supported targets.
        constexpr std::uint32_t Pack() const noexcept
        {
            return Major | (std::uint32_t(Minor) << 16) | (std::uint32_t(Patch) << 24);
        }

        /// @param bits Encoded loader query.
        /// @return Contract version.
        static constexpr Version Unpack(std::uint32_t bits) noexcept
        {
            return { static_cast<std::uint16_t>(bits), static_cast<std::uint8_t>(bits >> 16), static_cast<std::uint8_t>(bits >> 24) };
        }

        /// @return Canonical manifest and diagnostic spelling.
        std::string ToString() const
        {
            return std::to_string(Major) + "." + std::to_string(Minor) + "." + std::to_string(Patch);
        }

        /// @param text Three unsigned decimal components without leading zeros.
        /// @return Parsed version or no value on malformed input or overflow.
        static std::optional<Version> Parse(std::string_view text) noexcept
        {
            const auto read = [&](auto& part, bool last)
            {
                if (text.empty())
                    return false;
                const auto* begin = text.data();
                const auto* end = begin + text.size();
                const auto result = std::from_chars(begin, end, part);
                if (result.ec != std::errc{} || (result.ptr - begin > 1 && *begin == '0'))
                    return false;
                if (last)
                    return result.ptr == end;
                if (result.ptr == end || *result.ptr != '.')
                    return false;
                text.remove_prefix(result.ptr - begin + 1);
                return true;
            };
            Version value;
            if (read(value.Major, false) && read(value.Minor, false) && read(value.Patch, true))
                return value;
            return std::nullopt;
        }
    };

    static_assert(sizeof(Version) == 4 && alignof(Version) == 4);

    /// Header release, independent of the loader and individual service contracts.
    inline constexpr Version SDKVersion = { 2, 0, 0 };
}
