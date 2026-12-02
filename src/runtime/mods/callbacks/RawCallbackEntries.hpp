#pragma once
#include <blackout/Runtime.hpp>

namespace mods
{
    class RawCallbackEntries
    {
    public:
        static blackout::GuestFunction resolve(std::uint32_t address) noexcept;
    };
}
