#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/SceneInput.hpp>

#include <array>
#include <bitset>
#include <optional>

namespace runner
{
    class Input;
}

namespace foundry::input
{
    class Controls;
}

namespace foundry::ui::scene
{
    /// Samples the active controller through the ports and host keyboard and pointer through bRunner, resolving
    /// presses and repeats once per frame.
    class FOUNDRY_API InputSampler
    {
    public:
        /// Starts a sampler borrowing the available input services for its lifetime.
        ///
        /// @param hostInput Keyboard, pointer and text source, null to omit them.
        /// @param playerControls Active controller, wheel and device state, null to omit them.
        InputSampler(runner::Input* hostInput, input::Controls* playerControls) noexcept :
            input(hostInput),
            controls(playerControls)
        {
        }

        /// Uses the next sample as the baseline for transitions, preserving directional repeat timers.
        void Reset() noexcept
        {
            fresh = true;
        }

        /// Resolves actions, repeats, raw keys and pointer changes once for the stack.
        ///
        /// @param delta Seconds since the last sample.
        /// @param width Width in canvas units for mapping the cursor.
        /// @param text Gather typed characters and reserve Backspace for text editing.
        /// @return Input remaining to be consumed by scenes from top to bottom.
        SceneInput Sample(float delta, float width, bool text);

        /// Tests whether the last sample should keep game input captured.
        ///
        /// @return True for a held key, menu action, controller press or primary pointer button.
        bool IsAnythingHeld() const noexcept
        {
            return anythingHeld;
        }

    private:
        /// Combines pad and keyboard levels before text-specific Backspace handling.
        ///
        /// @return Held state by menu command.
        std::array<bool, SceneInput::ActionCount> GetActionsHeld() const;

        runner::Input* input;      ///< Optional borrowed host input.
        input::Controls* controls; ///< Optional borrowed player and device state.
        bool fresh = true;         ///< Whether the next sample establishes a transition baseline.
        /// Last action levels for detecting new presses.
        std::array<bool, SceneInput::ActionCount> held = {};
        /// Seconds until each held action repeats.
        std::array<float, SceneInput::ActionCount> repeat = {};
        std::bitset<SceneInput::KeyCount> keys; ///< Last keyboard sample indexed by USB usage.
        std::optional<Point> pointer;           ///< Previous optional position for movement detection.
        bool button = false;                    ///< Previous primary pointer button state.
        bool wheelUp = false;                   ///< Previous upward wheel binding level.
        bool wheelDown = false;                 ///< Previous downward wheel binding level.
        bool anythingHeld = false;              ///< Last capture decision before scenes consume input.
    };
}
