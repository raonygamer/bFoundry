#pragma once

#include <array>
#include <cstddef>

namespace blackout
{
    // Size bytes of a game layout that are not known yet, kept as they are. A layout names
    // its padding Unknown followed by its offset in hexadecimal, as
    // Padding<0x24 - 0x20> Unknown20.
    template <std::size_t Size>
    class Padding
    {
        static_assert(Size > 0);

    public:
        static constexpr std::size_t size() noexcept
        {
            return Size;
        }

    private:
        std::array<std::byte, Size> m_Bytes;
    };

    static_assert(sizeof(Padding<3>) == 3 && alignof(Padding<3>) == 1);
}
