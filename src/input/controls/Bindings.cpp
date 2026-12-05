#include <blackout/input/controls/Bindings.hpp>

#include <blackout/settings/Settings.hpp>

#include <string>

namespace blackout::input
{
    namespace
    {
        constexpr std::string_view Section = "controller";
        constexpr std::string_view Key = "controller_layout";
    }

    Bindings::Bindings(Settings& settings, std::function<std::int32_t()> pressed, std::function<bool()> cancelled) :
        m_Settings(settings),
        m_Pressed(std::move(pressed)),
        m_Cancelled(std::move(cancelled))
    {
        const std::string saved = m_Settings.text(Section, Key, GamepadLayout::Buttons);
        if (saved.size() == GamepadLayout::Count && std::ranges::is_permutation(saved, GamepadLayout::Buttons))
        {
            std::ranges::copy(saved, m_Layout.Keys.begin());
        }
        else
        {
            reset();
        }
    }

    GamepadLayout Bindings::layout() const
    {
        std::scoped_lock lock(m_Mutex);
        return m_Layout;
    }

    void Bindings::remap(const GamepadLayout& layout, std::array<std::uint8_t, 8>& analog, std::uint16_t& buttons) noexcept
    {
        if (layout.original())
        {
            return;
        }
        std::array<std::uint8_t, 8> outputs = {};
        std::uint16_t digital = 0;
        for (std::int32_t i = 0; i < static_cast<std::int32_t>(GamepadLayout::Count); i++)
        {
            const std::int32_t source = layout.physical(i);
            const std::uint8_t pressure = source < 8 ? analog[source] : static_cast<std::uint8_t>((buttons >> (source - 8) & 1) * 255);
            if (i < 8)
            {
                outputs[i] = pressure;
            }
            else if (pressure >= 32)
            {
                digital |= static_cast<std::uint16_t>(1u << (i - 8));
            }
        }
        analog = outputs;
        buttons = digital;
    }

    void Bindings::capture(GamepadCapture& state, std::int32_t action)
    {
        if (action < 0 || static_cast<std::size_t>(action) >= GamepadLayout::Count)
        {
            state.Done = true;
        }
        if (state.Done)
        {
            return;
        }
        const std::int32_t button = m_Pressed();
        if (m_Cancelled())
        {
            state.Finishing = true;
        }
        if (button < 0)
        {
            state.Armed = true;
            state.Done = state.Finishing;
            return;
        }
        if (!state.Armed || state.Finishing)
        {
            return;
        }
        state.Finishing = true;
        {
            std::scoped_lock lock(m_Mutex);
            const std::int32_t other = m_Layout.action(button);
            if (other == action || other < 0)
            {
                return;
            }
            std::swap(m_Layout.Keys[action], m_Layout.Keys[other]);
            m_Settings.setText(Section, Key, m_Layout.text());
        }
        m_Settings.save();
    }

    void Bindings::reset()
    {
        std::scoped_lock lock(m_Mutex);
        m_Layout = {};
        m_Settings.setText(Section, Key, m_Layout.text());
    }
}
