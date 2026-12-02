#include "KeyboardPad.hpp"

namespace input
{
    KeyboardPad KeyboardPad::s_Instance;

    void KeyboardPad::applyPause(blackout::KeyboardSample& sample, bool menu)
    {
        if (!sample.Pause)
            m_Pause = PauseAction::Released;
        else if (m_Pause == PauseAction::Released)
            m_Pause = menu ? PauseAction::Back : PauseAction::Start;

        // Keep the action chosen on key-down when a held key takes the game into or out of pause.
        if (m_Pause == PauseAction::Start)
            sample.Buttons |= 1u << 4;
        else if (m_Pause == PauseAction::Back && menu)
            sample.Analog[1] = 255;
    }

    blackout::KeyboardSample KeyboardPad::sample(bool playing, bool menu, bool typing)
    {
        std::lock_guard lock(m_Mutex);
        std::uint16_t arrows{};
        for (std::size_t i = 0; i < m_Arrows.size(); ++i)
            if (m_Hardware->held(m_Arrows[i]))
                arrows |= static_cast<std::uint16_t>(1u << i);

        const bool enter = m_Hardware->held(m_Enter);
        const bool back = m_Hardware->held(m_Backspace);
        const bool space = (!playing && !typing) && m_Hardware->held(m_Space);
        const bool mouseBack = menu && m_Hardware->held(m_RightMouse);
        if (m_WaitForRelease)
        {
            if (arrows || enter || back || space || mouseBack || m_Bindings->anyHeld())
                return {};
            m_WaitForRelease = false;
        }

        auto result = m_Bindings->sample(playing, menu, typing);
        applyPause(result, menu);
        if ((!playing && !typing && (enter || space)) || std::chrono::steady_clock::now() < m_ConfirmUntil)
            result.Analog[0] = 255;
        if ((!playing && !typing && back) || mouseBack)
            result.Analog[1] = 255;
        if (!playing)
            result.Buttons |= arrows;
        result.Used |= arrows || enter || back || space || mouseBack || result.Pause;
        return result;
    }

    void KeyboardPad::tapConfirm()
    {
        std::lock_guard lock(s_Instance.m_Mutex);
        s_Instance.m_ConfirmUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(80);
    }

    bool KeyboardPad::publish(const blackout::ModAPI& api, const blackout::KeyboardHardware& hardware, const blackout::KeyboardBindings& bindings)
    {
        auto& pad = s_Instance;
        pad.m_Hardware = &hardware;
        pad.m_Bindings = &bindings;
        pad.m_Arrows = { hardware.code("Up"), hardware.code("Down"), hardware.code("Left"), hardware.code("Right") };
        pad.m_Enter = hardware.code("Enter");
        pad.m_Space = hardware.code("Space");
        pad.m_Backspace = hardware.code("Backspace");
        pad.m_RightMouse = hardware.code("RMB");
        pad.m_Pause = PauseAction::Released;
        pad.m_WaitForRelease = false;
        pad.m_ConfirmUntil = {};

        return api.publishService(blackout::KeyboardPadService, &service());
    }

    const blackout::KeyboardPad& KeyboardPad::service()
    {
        static constexpr blackout::KeyboardPad s_Pad{ [](bool playing, bool menu, bool typing)
        {
            return s_Instance.sample(playing, menu, typing);
        }, []
        {
            std::lock_guard lock(s_Instance.m_Mutex);
            s_Instance.m_WaitForRelease = true;
            s_Instance.m_Pause = PauseAction::Released;
            s_Instance.m_ConfirmUntil = {};
        }, []
        {
            std::lock_guard lock(s_Instance.m_Mutex);
            return !s_Instance.m_WaitForRelease;
        }, tapConfirm };
        return s_Pad;
    }
}
