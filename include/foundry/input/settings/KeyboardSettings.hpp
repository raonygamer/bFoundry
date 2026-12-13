#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/settings/InputPreferences.hpp>

namespace foundry::input
{
    /// The mouse's and keyboard's settings, in the settings' "keyboard" section.
    class FOUNDRY_API KeyboardSettings
    {
    public:
        /// Mouse response and keyboard movement options.
        enum class Control : std::size_t
        {
            Horizontal,    ///< Horizontal sensitivity outside aim.
            Vertical,      ///< Vertical sensitivity outside aim.
            AimHorizontal, ///< Horizontal sensitivity while aiming.
            AimVertical,   ///< Vertical sensitivity while aiming.
            InvertX,       ///< Reverse horizontal view input.
            InvertY,       ///< Reverse vertical mouse motion.
            HoldAim,       ///< Follow the held button instead of toggling aim.
            WalkSpeed,     ///< Left-stick percentage used while walking.
            Count          ///< End marker excluded from the settings array.
        };

        /// Number of preferences in the section.
        static constexpr std::size_t Count = static_cast<std::size_t>(Control::Count);
        static const std::array<InputValue, Count> Fields; ///< Ordered definitions indexed by Control.

        /// Loads the keyboard section and validates its settings.
        ///
        /// @param settings Runtime settings borrowed for subsequent menu edits.
        explicit KeyboardSettings(Settings& settings);

        /// Resolves the configured walking speed.
        ///
        /// @return Fraction of full left-stick travel.
        float GetWalkMultiplier() const noexcept
        {
            return static_cast<float>(values.Value(Control::WalkSpeed) / 100.);
        }

        /// Applies the selected sensitivities and axis inversions.
        ///
        /// @param x Horizontal turn scaled in place.
        /// @param y Vertical turn scaled in place.
        /// @param aiming Whether to use the aimed sensitivities.
        void MouseMotion(float& x, float& y, bool aiming) const noexcept;

        /// Checks the current aim preference.
        ///
        /// @return True when aim follows the held button.
        bool UsesHoldAim() const noexcept
        {
            return values.On(Control::HoldAim);
        }

        /// Exposes the settings group for menu editing.
        ///
        /// @return A reference to the owned preferences.
        InputPreferences<Control, Count>& GetValues() noexcept
        {
            return values;
        }

    private:
        InputPreferences<Control, Count> values; ///< Validated settings shared with the input hooks.
    };
}
