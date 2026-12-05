#pragma once

#include <blackout/Export.hpp>

#include <blackout/input/settings/InputPreferences.hpp>

#include <cstdint>

namespace blackout::input
{
    // The controllers' settings, in the settings' "controller" section: how the sticks turn
    // the view, how far they travel before they do, and how hard the motors rumble.
    class BLACKOUT_API ControllerSettings
    {
    public:
        enum class Control : std::size_t
        {
            Horizontal,
            Vertical,
            AimHorizontal,
            AimVertical,
            InvertX,
            HoldAim,
            AimAssist,
            DeadZone,
            Rumble,
            Count
        };

        static constexpr std::size_t Count = static_cast<std::size_t>(Control::Count);
        static const std::array<InputValue, Count> Fields;

        explicit ControllerSettings(Settings& settings);

        // Inverts the right stick across, as set, and moves the sticks' dead zone from the
        // game's own to the one set.
        void axes(std::int16_t& leftX, std::int16_t& leftY, std::int16_t& rightX, std::int16_t& rightY) const noexcept;

        // Scales the right stick's turn, aimed or not.
        void look(float& x, float& y, bool aiming) const noexcept
        {
            m_Values.look(x, y, aiming);
        }

        void rumble(std::uint16_t& low, std::uint16_t& high) const noexcept;

        bool holdAim() const noexcept
        {
            return m_Values.on(Control::HoldAim);
        }

        bool aimAssist() const noexcept
        {
            return m_Values.on(Control::AimAssist);
        }

        InputPreferences<Control, Count>& values() noexcept
        {
            return m_Values;
        }

    private:
        InputPreferences<Control, Count> m_Values;
    };
}
