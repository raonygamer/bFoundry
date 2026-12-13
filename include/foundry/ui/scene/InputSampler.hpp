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
    // Reads the frame's input for the scene stack: the controller in use through the ports,
    // the keyboard and the pointer through bRunner's input, with the menu actions' presses
    // and repeats.
    class FOUNDRY_API InputSampler
    {
    public:
        // Either may be null, which leaves its part of the input empty; both outlive the
        // sampler.
        InputSampler(runner::Input* hostInput, input::Controls* playerControls) noexcept :
            input(hostInput),
            controls(playerControls)
        {
        }

        // The next sample takes what is held as it is, with nothing pressed.
        void Reset() noexcept
        {
            fresh = true;
        }

        // The frame's input: delta the seconds since the last, width the canvas's, text
        // whether typed text is gathered rather than Backspace going Back.
        SceneInput Sample(float delta, float width, bool text);

        // Whether anything was held as last sampled: an action, a key or the pointer's button.
        bool IsAnythingHeld() const noexcept
        {
            return anythingHeld;
        }

    private:
        std::array<bool, SceneInput::ActionCount> GetActionsHeld() const;

        runner::Input* input;
        input::Controls* controls;
        bool fresh = true;
        std::array<bool, SceneInput::ActionCount> held = {};
        // Seconds until each held action repeats.
        std::array<float, SceneInput::ActionCount> repeat = {};
        std::bitset<SceneInput::KeyCount> keys;
        std::optional<Point> pointer;
        bool button = false;
        bool wheelUp = false;
        bool wheelDown = false;
        bool anythingHeld = false;
    };
}
