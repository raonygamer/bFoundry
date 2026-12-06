#pragma once

#include <blackout/Runner.hpp>

#include <bjit/Memory.hpp>

#include <concepts>

namespace blackout
{
    // An address in the game's USA release, by which the runtime names the game's code and
    // data as bRunner does; the release being run, the runner's, maps it to its own.
    struct GAddress
    {
        bjit::Address Value;

        // Valid once the runtime has started.
        operator bjit::Address() const noexcept
        {
            return runner().address(Value);
        }

        template <std::integral T>
        constexpr GAddress operator+(T offset) const noexcept
        {
            return { static_cast<bjit::Address>(Value + offset) };
        }
    };
}
