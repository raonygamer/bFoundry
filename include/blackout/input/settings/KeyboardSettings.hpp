#pragma once

#include <blackout/Export.hpp>

#include <blackout/input/settings/InputPreferences.hpp>

namespace blackout::input
{
    // The mouse's and keyboard's settings, in the settings' "keyboard" section.
    class BLACKOUT_API KeyboardSettings
    {
    public:
        enum class Control : std::size_t
        {
            Horizontal,
            Vertical,
            AimHorizontal,
            AimVertical,
            InvertX,
            InvertY,
            HoldAim,
            WalkSpeed,
            Count
        };

        static constexpr std::size_t Count = static_cast<std::size_t>(Control::Count);
        static const std::array<InputValue, Count> Fields;

        explicit KeyboardSettings(Settings& settings);

        // The left stick's part while walking.
        float walkMultiplier() const noexcept
        {
            return static_cast<float>(m_Values.value(Control::WalkSpeed) / 100.);
        }

        // Scales and inverts the mouse's motion, aimed or not.
        void mouseMotion(float& x, float& y, bool aiming) const noexcept;

        bool holdAim() const noexcept
        {
            return m_Values.on(Control::HoldAim);
        }

        InputPreferences<Control, Count>& values() noexcept
        {
            return m_Values;
        }

    private:
        InputPreferences<Control, Count> m_Values;
    };
}
