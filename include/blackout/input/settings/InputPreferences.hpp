#pragma once

#include <blackout/input/settings/InputValue.hpp>
#include <blackout/settings/Settings.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <mutex>
#include <span>
#include <string>
#include <string_view>

namespace blackout::input
{
    // A group of input settings, kept in the settings' section feature: read as made, read
    // on any thread, and changed by the options menu, which saves them.
    template <class Control, std::size_t Count>
    class InputPreferences
    {
    public:
        InputPreferences(Settings& settings, std::string_view feature, const std::array<InputValue, Count>& fields) :
            m_Settings(settings),
            m_Feature(feature),
            m_Fields(fields)
        {
            const auto horizontal = static_cast<std::size_t>(Control::Horizontal);
            const auto vertical = static_cast<std::size_t>(Control::Vertical);
            for (std::size_t i = 0; i < Count; i++)
            {
                // Where there is no vertical setting, the view tilts as fast as it turns.
                const double fallback = i == vertical ? value(static_cast<Control>(horizontal)) : m_Fields[i].Default;
                const double read = m_Fields[i].validate(m_Settings.real(m_Feature, m_Fields[i].Name, fallback));
                m_Values[i].store(read, std::memory_order_relaxed);
                m_Settings.setReal(m_Feature, m_Fields[i].Name, read);
            }
        }

        double value(Control control) const noexcept
        {
            return m_Values[static_cast<std::size_t>(control)].load(std::memory_order_relaxed);
        }

        bool on(Control control) const noexcept
        {
            return value(control) != 0.;
        }

        // Scales the view's turn by the sensitivities, aimed or not.
        void look(float& x, float& y, bool aiming) const noexcept
        {
            x *= static_cast<float>(value(aiming ? Control::AimHorizontal : Control::Horizontal));
            y *= static_cast<float>(value(aiming ? Control::AimVertical : Control::Vertical));
        }

        // Steps the setting step times, saving it where it changed, and returns it as the menu
        // shows it.
        std::string step(Control control, std::int32_t step)
        {
            const auto i = static_cast<std::size_t>(control);
            std::scoped_lock lock(m_Mutex);
            double current = m_Values[i].load(std::memory_order_relaxed);
            std::string text = m_Fields[i].describe(current, step);
            if (step != 0)
            {
                m_Values[i].store(current, std::memory_order_relaxed);
                m_Settings.setReal(m_Feature, m_Fields[i].Name, current);
            }
            return text;
        }

        void reset()
        {
            std::scoped_lock lock(m_Mutex);
            for (std::size_t i = 0; i < Count; i++)
            {
                m_Values[i].store(m_Fields[i].Default, std::memory_order_relaxed);
                m_Settings.setReal(m_Feature, m_Fields[i].Name, m_Fields[i].Default);
            }
        }

    private:
        Settings& m_Settings;
        std::string m_Feature;
        const std::array<InputValue, Count>& m_Fields;
        std::array<std::atomic<double>, Count> m_Values = {};
        std::mutex m_Mutex;
    };
}
