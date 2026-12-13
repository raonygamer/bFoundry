#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <cstddef>
#include <cstdint>

/// @file
/// BLACK's profile manager (USA default.xbe).

namespace black
{
    using foundry::Padding;

    /// The profile manager, as far as its work and its messages go.
    ///
    /// @note Its message's code takes it in ESI (0x1F3140), its work's start in EDI (0x1FB560).
    struct ProfileManager
    {
        /// Terminal states of the profile dispatcher.
        ///
        /// @note The work's state: the dispatcher at 0x1F6F60 ends it in Done or Failed.
        enum class Work : std::uint32_t
        {
            Done = 0x1F,   ///< Operation completed successfully.
            Failed = 0x20, ///< Operation ended in an error.
        };

        Padding<0x34> Unknown0;          ///< Unmapped bytes before State.
        Work State;                      ///< Current stage of the active profile operation.
        Padding<0x504 - 0x38> Unknown38; ///< Unmapped bytes before SecondsLeft.
        /// The seconds the message shown holds for.
        float SecondsLeft;
    };

    static_assert(offsetof(ProfileManager, State) == 0x34 && offsetof(ProfileManager, SecondsLeft) == 0x504);
}
