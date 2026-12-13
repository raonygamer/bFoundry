#pragma once

#include <array>
#include <cstddef>

namespace foundry
{
    /// Bytes of a game layout that are not known yet, kept as they are.
    ///
    /// A layout names its padding Unknown followed by its offset in hexadecimal, as
    /// `Padding<0x24 - 0x20> Unknown20`.
    ///
    /// @tparam Size The bytes it takes, at least one.
    template <std::size_t Size>
    class Padding
    {
        static_assert(Size > 0);

    public:
        /// @return The bytes it takes, Size.
        static constexpr std::size_t GetSize() noexcept
        {
            return Size;
        }

    private:
        std::array<std::byte, Size> bytes; ///< The bytes, as the game left them.
    };

    static_assert(sizeof(Padding<3>) == 3 && alignof(Padding<3>) == 1);
}
