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
        InputSampler(runner::Input* input, input::Controls* controls) noexcept :
            m_Input(input),
            m_Controls(controls)
        {
        }

        // The next sample takes what is held as it is, with nothing pressed.
        void reset() noexcept
        {
            m_Fresh = true;
        }

        // The frame's input: delta the seconds since the last, width the canvas's, text
        // whether typed text is gathered rather than Backspace going Back.
        SceneInput sample(float delta, float width, bool text);

        // Whether anything was held as last sampled: an action, a key or the pointer's button.
        bool anythingHeld() const noexcept
        {
            return m_AnythingHeld;
        }

    private:
        std::array<bool, SceneInput::ActionCount> actionsHeld() const;

        runner::Input* m_Input;
        input::Controls* m_Controls;
        bool m_Fresh = true;
        std::array<bool, SceneInput::ActionCount> m_Held = {};
        // Seconds until each held action repeats.
        std::array<float, SceneInput::ActionCount> m_Repeat = {};
        std::bitset<SceneInput::KeyCount> m_Keys;
        std::optional<Point> m_Pointer;
        bool m_Button = false;
        bool m_WheelUp = false;
        bool m_WheelDown = false;
        bool m_AnythingHeld = false;
    };
}
