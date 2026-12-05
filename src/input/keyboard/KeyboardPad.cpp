#include <blackout/input/keyboard/KeyboardPad.hpp>

#include <array>

namespace blackout::input
{
    namespace
    {
        constexpr std::array<KeyCode, 4> Arrows = { keys::Up, keys::Down, keys::Left, keys::Right };
    }

    KeyboardPad::KeyboardPad(const DesktopKeys& keys, const KeyboardMapping& mapping) noexcept :
        m_Keys(keys),
        m_Mapping(mapping)
    {
    }

    void KeyboardPad::applyPause(KeyboardSample& sample, bool menu)
    {
        if (!sample.Pause)
        {
            m_Pause = PauseAction::Released;
        }
        else if (m_Pause == PauseAction::Released)
        {
            m_Pause = menu ? PauseAction::Back : PauseAction::Start;
        }
        if (m_Pause == PauseAction::Start)
        {
            sample.Pad.Buttons |= brunner::ControllerPad::Start;
        }
        else if (m_Pause == PauseAction::Back && menu)
        {
            sample.Pad.Analog[brunner::ControllerPad::B] = 255;
        }
    }

    KeyboardSample KeyboardPad::sample(bool playing, bool menu, bool typing)
    {
        std::scoped_lock lock(m_Mutex);
        std::uint16_t arrows = 0;
        for (std::size_t i = 0; i < Arrows.size(); i++)
        {
            arrows |= m_Keys.held(Arrows[i]) ? static_cast<std::uint16_t>(1u << i) : 0;
        }
        const bool enter = m_Keys.held(keys::Enter);
        const bool back = m_Keys.held(keys::Backspace);
        const bool space = !playing && !typing && m_Keys.held(keys::Space);
        const bool mouseBack = menu && m_Keys.held(keys::RightButton);
        if (m_WaitForRelease)
        {
            if (arrows != 0 || enter || back || space || mouseBack || m_Mapping.anyHeld())
            {
                return {};
            }
            m_WaitForRelease = false;
        }
        KeyboardSample result = m_Mapping.sample(playing, menu, typing);
        applyPause(result, menu);
        if ((!playing && !typing && (enter || space)) || std::chrono::steady_clock::now() < m_ConfirmUntil)
        {
            result.Pad.Analog[brunner::ControllerPad::A] = 255;
        }
        if ((!playing && !typing && back) || mouseBack)
        {
            result.Pad.Analog[brunner::ControllerPad::B] = 255;
        }
        if (!playing)
        {
            result.Pad.Buttons |= arrows;
        }
        result.Used = result.Used || arrows != 0 || enter || back || space || mouseBack || result.Pause;
        return result;
    }

    void KeyboardPad::suspend()
    {
        std::scoped_lock lock(m_Mutex);
        m_WaitForRelease = true;
        m_Pause = PauseAction::Released;
        m_ConfirmUntil = {};
    }

    bool KeyboardPad::ready() const
    {
        std::scoped_lock lock(m_Mutex);
        return !m_WaitForRelease;
    }

    void KeyboardPad::tapConfirm()
    {
        std::scoped_lock lock(m_Mutex);
        m_ConfirmUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(80);
    }
}
