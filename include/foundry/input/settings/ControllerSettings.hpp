#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/settings/InputPreferences.hpp>

#include <cstdint>

namespace foundry::input
{
    // The controllers' settings, in the settings' "controller" section: how the sticks turn
    // the view, how far they travel before they do, and how hard the motors rumble.
    class FOUNDRY_API ControllerSettings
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
        void Axes(std::int16_t& leftX, std::int16_t& leftY, std::int16_t& rightX, std::int16_t& rightY) const noexcept;

        // Scales the right stick's turn, aimed or not.
        void Look(float& x, float& y, bool aiming) const noexcept
        {
            values.Look(x, y, aiming);
        }

        void Rumble(std::uint16_t& low, std::uint16_t& high) const noexcept;

        bool UsesHoldAim() const noexcept
        {
            return values.On(Control::HoldAim);
        }

        bool HasAimAssist() const noexcept
        {
            return values.On(Control::AimAssist);
        }

        InputPreferences<Control, Count>& GetValues() noexcept
        {
            return values;
        }

    private:
        InputPreferences<Control, Count> values;
    };
}
