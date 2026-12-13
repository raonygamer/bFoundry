#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/settings/InputPreferences.hpp>

#include <cstdint>

namespace foundry::input
{
    /// The controllers' settings, in the settings' "controller" section: how the sticks turn the view, how far
    /// they travel before they do, and how hard the motors rumble.
    class FOUNDRY_API ControllerSettings
    {
    public:
        /// Controller response options in settings order.
        enum class Control : std::size_t
        {
            Horizontal,    ///< Horizontal sensitivity outside aim.
            Vertical,      ///< Vertical sensitivity outside aim.
            AimHorizontal, ///< Horizontal sensitivity while aiming.
            AimVertical,   ///< Vertical sensitivity while aiming.
            InvertX,       ///< Reverse horizontal view input.
            HoldAim,       ///< Follow the held button instead of toggling aim.
            AimAssist,     ///< Allow the game's slowdown and target attraction.
            DeadZone,      ///< Fraction of each axis ignored around rest.
            Rumble,        ///< Percentage of each requested motor speed.
            Count          ///< End marker excluded from the settings array.
        };

        /// Number of preferences in the section.
        static constexpr std::size_t Count = static_cast<std::size_t>(Control::Count);
        static const std::array<InputValue, Count> Fields; ///< Ordered definitions indexed by Control.

        /// Reads the controller section and validates its settings.
        ///
        /// @param settings Runtime settings borrowed for subsequent menu edits.
        explicit ControllerSettings(Settings& settings);

        /// Moves both sticks' dead zones to the requested fraction and applies right-stick horizontal inversion.
        ///
        /// @param leftX Left horizontal position adjusted in place.
        /// @param leftY Left vertical position adjusted in place.
        /// @param rightX Right horizontal position adjusted in place.
        /// @param rightY Right vertical position adjusted in place.
        void Axes(std::int16_t& leftX, std::int16_t& leftY, std::int16_t& rightX, std::int16_t& rightY) const noexcept;

        /// Scales the right-stick turn using the selected sensitivities.
        ///
        /// @param x Horizontal turn scaled in place.
        /// @param y Vertical turn scaled in place.
        /// @param aiming Whether to use the aimed sensitivities.
        void Look(float& x, float& y, bool aiming) const noexcept
        {
            values.Look(x, y, aiming);
        }

        /// Applies the chosen intensity, saturating each motor at its maximum.
        ///
        /// @param low Low-frequency motor request updated in place.
        /// @param high High-frequency motor request updated in place.
        void Rumble(std::uint16_t& low, std::uint16_t& high) const noexcept;

        /// Checks the current aim preference.
        ///
        /// @return True when aim follows the held button.
        bool UsesHoldAim() const noexcept
        {
            return values.On(Control::HoldAim);
        }

        /// Checks the assist preference.
        ///
        /// @return True when controller input may use BLACK's aim assistance.
        bool HasAimAssist() const noexcept
        {
            return values.On(Control::AimAssist);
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
