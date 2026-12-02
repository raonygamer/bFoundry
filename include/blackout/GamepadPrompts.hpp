#pragma once
#include <blackout/GamepadBindings.hpp>
#include <blackout/GamepadEffects.hpp>

namespace blackout
{
    struct ActiveGamepad
    {
        GamepadDevice (*Read)();

        GamepadDevice read() const
        {
            return Read();
        }
    };

    inline constexpr char ActiveGamepadService[] = "input.gamepad.active.1";

    // Borrowed names identify the text label and artwork for the active device.
    struct GamepadPrompts
    {
        ButtonPrompt (*Physical)(int);
        ButtonPrompt (*Action)(int);

        ButtonPrompt physical(int index) const
        {
            return Physical(index);
        }

        ButtonPrompt action(int actionIndex) const
        {
            return Action(actionIndex);
        }
    };

    inline constexpr char GamepadPromptsService[] = "interface.gamepad.prompts.1";
}
