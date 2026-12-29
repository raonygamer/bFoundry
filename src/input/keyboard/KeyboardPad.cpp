#include <foundry/input/keyboard/KeyboardPad.hpp>

#include <foundry/input/controls/BindingResolver.hpp>

#include <array>

namespace foundry::input
{
    namespace
    {
        /// Physical arrow keys in console D-pad bit order.
        constexpr std::array<KeyCode, 4> Arrows = { keys::Up, keys::Down, keys::Left, keys::Right };
    }

    KeyboardPad::KeyboardPad(const DesktopKeys& desktopKeys, const KeyboardMapping& keyboardMapping) noexcept :
        keys(desktopKeys),
        mapping(keyboardMapping)
    {
    }

    void KeyboardPad::ApplyPause(KeyboardSample& sample, bool menu)
    {
        if (!sample.Pause)
        {
            pause = PauseAction::Released;
        }
        else if (pause == PauseAction::Released)
        {
            pause = menu ? PauseAction::Back : PauseAction::Start;
        }
        if (pause == PauseAction::Start)
        {
            sample.Pad.Buttons |= foundry::host::ControllerPad::Start;
        }
        else if (pause == PauseAction::Back && menu)
        {
            sample.Pad.Analog[foundry::host::ControllerPad::B] = 255;
        }
    }

    KeyboardSample KeyboardPad::Sample(bool playing, bool menu, bool typing)
    {
        return Sample(playing, menu, typing, {});
    }

    KeyboardSample KeyboardPad::Sample(bool playing, bool menu, bool typing, const KeyMask& consumed)
    {
        return Resolved(playing, menu, typing, BindingResolver::Keyboard(mapping, playing, menu, consumed));
    }

    KeyboardSample KeyboardPad::Resolved(bool playing, bool menu, bool typing, std::optional<std::uint32_t> actions)
    {
        std::scoped_lock lock(mutex);
        std::uint16_t arrows = 0;
        for (std::size_t i = 0; i < Arrows.size(); i++)
        {
            arrows |= keys.Held(Arrows[i]) ? static_cast<std::uint16_t>(1u << i) : 0;
        }
        const bool enter = keys.Held(keys::Enter);
        const bool back = keys.Held(keys::Backspace);
        const bool space = !playing && !typing && keys.Held(keys::Space);
        const bool mouseBack = menu && keys.Held(keys::RightButton);
        if (waitForRelease)
        {
            if (arrows != 0 || enter || back || space || mouseBack || mapping.IsAnyHeld())
            {
                return {};
            }
            waitForRelease = false;
        }
        KeyboardSample result = actions ? mapping.Report(*actions, playing, typing) : mapping.Sample(playing, menu, typing);
        ApplyPause(result, menu);
        if ((!playing && !typing && (enter || space)) || std::chrono::steady_clock::now() < confirmUntil)
        {
            result.Pad.Analog[foundry::host::ControllerPad::A] = 255;
        }
        if ((!playing && !typing && back) || mouseBack)
        {
            result.Pad.Analog[foundry::host::ControllerPad::B] = 255;
        }
        if (!playing)
        {
            result.Pad.Buttons |= arrows;
        }
        result.Used = result.Used || arrows != 0 || enter || back || space || mouseBack || result.Pause;
        return result;
    }

    void KeyboardPad::Suspend()
    {
        std::scoped_lock lock(mutex);
        waitForRelease = true;
        pause = PauseAction::Released;
        confirmUntil = {};
    }

    bool KeyboardPad::IsReady() const
    {
        std::scoped_lock lock(mutex);
        return !waitForRelease;
    }

    void KeyboardPad::TapConfirm()
    {
        std::scoped_lock lock(mutex);
        confirmUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(80);
    }
}
