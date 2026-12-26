#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace foundry::host
{
    class Presentation;
}

namespace foundry::interface
{
    /// The colours bRunner shows the game's frames in for a player with a colour vision deficiency: Machado's
    /// simulation of the deficiency at full severity, then Fidaner's daltonization, which moves the difference
    /// the eye loses into channels it still sees.
    class FOUNDRY_API ColourVision
    {
    public:
        /// Index of the colour correction applied during presentation.
        enum Mode : std::int32_t
        {
            Off,          ///< Leave the frame's colours unchanged.
            Protanopia,   ///< Compensate for loss of long-wavelength cone response.
            Deuteranopia, ///< Compensate for loss of medium-wavelength cone response.
            Tritanopia,   ///< Compensate for loss of short-wavelength cone response.
            ModeCount     ///< Number of selectable settings including Off.
        };

        /// Supplies the choices displayed by the settings menu.
        ///
        /// @return Uppercase labels in Mode order, excluding ModeCount.
        static std::vector<std::string> GetNames();

        /// Starts with colour correction disabled.
        ///
        /// @param display Borrowed presentation target, null for a run without output.
        explicit ColourVision(foundry::host::Presentation* display) noexcept :
            presentation(display)
        {
        }

        /// Reads the selected correction.
        ///
        /// @return The stored mode, including when no display is attached.
        Mode GetMode() const noexcept
        {
            return mode;
        }

        /// Stores the clamped selection and updates the display if one is present.
        ///
        /// @param modeNumber Menu index clamped to the range from Off through Tritanopia.
        void SetMode(std::int32_t modeNumber);

    private:
        /// Selects a precomputed RGB correction.
        ///
        /// @param mode Correction requested by the menu.
        /// @return Row-major coefficients, or no matrix for Off and out-of-range modes.
        static std::optional<std::array<float, 9>> Matrix(Mode mode);

        foundry::host::Presentation* presentation; ///< Borrowed output receiving matrix changes, possibly null.
        Mode mode = Off;                           ///< Last selection retained by the interface.
    };
}
