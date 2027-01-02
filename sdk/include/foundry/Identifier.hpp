#pragma once

#include <compare>
#include <cstdint>
#include <functional>
#include <string_view>

namespace foundry
{
    /// Stable FNV-1a code of an ASCII namespace, a colon and a local name.
    /// Valid names give the same value in a constant expression and at run time.
    /// A zero code is reserved for missing or invalid identifiers.
    struct Identifier
    {
        std::uint64_t Value = 0; ///< Code used for comparisons and little-endian wire fields.

        /// Creates the empty identifier.
        constexpr Identifier() noexcept = default;

        /// @param space Namespace supplied by the mod manifest.
        /// @param name Local name without its namespace.
        constexpr Identifier(std::string_view space, std::string_view name) noexcept
        {
            if (IsName(space) && IsName(name))
                Value = Append(Append(Append(14695981039346656037ull, space), ":"), name);
        }

        /// @param qualified Fully qualified name with exactly one colon.
        constexpr explicit Identifier(std::string_view qualified) noexcept
        {
            const auto split = qualified.find(':');
            if (split != std::string_view::npos)
                *this = Identifier(qualified.substr(0, split), qualified.substr(split + 1));
        }

        /// @param text Unqualified name.
        /// @return True for up to 64 lowercase ASCII letters, digits and single
        ///         internal underscores, beginning with a letter.
        static constexpr bool IsName(std::string_view text) noexcept
        {
            if (text.empty() || text.size() > 64 || text.front() < 'a' || text.front() > 'z')
                return false;
            bool separator = false;
            for (const char c : text)
            {
                if (c == '_')
                {
                    if (separator)
                        return false;
                    separator = true;
                }
                else
                {
                    if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9'))
                        return false;
                    separator = false;
                }
            }
            return !separator;
        }

        /// @return Whether there is a usable identifier.
        constexpr explicit operator bool() const noexcept
        {
            return Value != 0;
        }

        /// @param other Code to compare.
        /// @return Stable ordering by unsigned code.
        constexpr auto operator<=>(const Identifier& other) const noexcept = default;

    private:
        /// @param code Accumulator after the preceding bytes.
        /// @param text Bytes to append without a terminator.
        /// @return Updated accumulator, modulo two to the 64th power.
        static constexpr std::uint64_t Append(std::uint64_t code, std::string_view text) noexcept
        {
            for (const unsigned char c : text)
                code = (code ^ c) * 1099511628211ull;
            return code;
        }
    };

    static_assert(sizeof(Identifier) == 8);
}

namespace std
{
    /// Uses the existing stable code for standard unordered containers.
    template <>
    struct hash<foundry::Identifier>
    {
        /// @param id Stable qualified identifier.
        /// @return The already computed hash, narrowed only on 32-bit hosts.
        constexpr std::size_t operator()(foundry::Identifier id) const noexcept
        {
            return static_cast<std::size_t>(id.Value);
        }
    };
}
