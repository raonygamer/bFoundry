#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/settings/InputPreferences.hpp>

namespace foundry::input
{
    // The mouse's and keyboard's settings, in the settings' "keyboard" section.
    class FOUNDRY_API KeyboardSettings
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
        float GetWalkMultiplier() const noexcept
        {
            return static_cast<float>(values.Value(Control::WalkSpeed) / 100.);
        }

        // Scales and inverts the mouse's motion, aimed or not.
        void MouseMotion(float& x, float& y, bool aiming) const noexcept;

        bool UsesHoldAim() const noexcept
        {
            return values.On(Control::HoldAim);
        }

        InputPreferences<Control, Count>& GetValues() noexcept
        {
            return values;
        }

    private:
        InputPreferences<Control, Count> values;
    };
}
