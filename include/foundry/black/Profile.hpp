#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <cstddef>
#include <cstdint>

// BLACK's profile manager (USA default.xbe).
namespace black
{
    using foundry::Padding;

    // The profile manager, as far as its work and its messages go. Its message's code takes
    // it in ESI (0x1F3140), its work's start in EDI (0x1FB560).
    struct ProfileManager
    {
        // The work's state: the dispatcher at 0x1F6F60 ends it in Done or Failed.
        enum class Work : std::uint32_t
        {
            Done = 0x1F,
            Failed = 0x20,
        };

        Padding<0x34> Unknown0;
        Work State;
        Padding<0x504 - 0x38> Unknown38;
        // The seconds the message shown holds for.
        float SecondsLeft;
    };

    static_assert(offsetof(ProfileManager, State) == 0x34 && offsetof(ProfileManager, SecondsLeft) == 0x504);
}
