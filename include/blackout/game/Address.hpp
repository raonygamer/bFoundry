#pragma once

#include <blackout/Runner.hpp>

#include <bjit/Memory.hpp>

#include <concepts>

// The runtime names the game's functions and data by their addresses in the USA release, as
// bRunner does; the release being run, the runner's, maps them to its own.
namespace blackout::game
{
    // What the USA release has at Value, in the release being run.
    struct Address
    {
        bjit::Address Value;

        // Valid once the runtime has started.
        operator bjit::Address() const noexcept
        {
            return runner().address(Value);
        }

        template <std::integral T>
        constexpr Address operator+(T offset) const noexcept
        {
            return { static_cast<bjit::Address>(Value + offset) };
        }
    };
}
