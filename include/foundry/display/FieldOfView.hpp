#pragma once

#include <foundry/Export.hpp>

#include <algorithm>
#include <cstdint>

namespace foundry
{
    class HookGroup;
}

namespace foundry::display
{
    /// Unmagnified angle in degrees before BLACK's zoom divides by magnification.
    inline constexpr int ConsoleFieldOfView = 70;
    inline constexpr int LeastFieldOfView = 45; ///< Lower limit in degrees for the unzoomed view.
    inline constexpr int MostFieldOfView = 140; ///< Upper limit in degrees for the unzoomed view.

    /// Maps BLACK's zoom travel to screen magnification without changing the weapon's aim state.
    struct AimZoom
    {
        float Maximum = 0.f; ///< Magnification relative to the hip view, or zero to keep BLACK's projection.
        float Travel = 0.f;  ///< Full travel for a modded sight, or zero to use the weapon's optics.

        /// @param zoom Current magnification driving BLACK's animation.
        /// @param full Magnification at the last native sight stage.
        /// @return Requested optical magnification, or zero to leave the native view alone.
        constexpr float Magnification(float zoom, float full) const noexcept
        {
            const float end = Travel > 1.f ? Travel : full;
            if (!(Maximum >= 1.f && end > 1.f))
                return 0.f;
            return 1.f + (Maximum - 1.f) * std::clamp((zoom - 1.f) / (end - 1.f), 0.f, 1.f);
        }
    };

    /// Sets a camera override for a weapon across instances and mission changes.
    ///
    /// @param weapon BLACK's weapon ID.
    /// @param zoom View to apply on the next update. Clear with an empty value when the mod stops.
    FOUNDRY_API void SetAimZoom(std::uint8_t weapon, AimZoom zoom) noexcept;

    /// Adjusts the player view, culling frustum and particle scale together. Aiming blends back to the sight's
    /// own magnification.
    ///
    /// @param hooks Group owning all three instruction hooks.
    /// @return False with no hooks installed if any expected game instruction is absent.
    /// @note BLACK draws the held weapon with the world view. A separate weapon view would require a projection
    ///       override for a group of draws, which bRunner does not offer.
    FOUNDRY_API bool WidenView(HookGroup& hooks);

    /// @param angle Vertical field of view of the current particle camera.
    /// @param scale Horizontal projection scale before zoom compensation.
    /// @return Particle distance multiplier for this camera and current zoom.
    FOUNDRY_API float ParticleDistanceScale(float angle, float scale) noexcept;

    /// Selects the view used from the next camera update.
    ///
    /// @param degrees Angle clamped between LeastFieldOfView and MostFieldOfView.
    /// @note Safe to set while the game runs.
    FOUNDRY_API void SetFieldOfView(int degrees);
    /// Reads the current preference independent of zoom.
    ///
    /// @return Unmagnified angle in degrees.
    FOUNDRY_API int GetFieldOfView() noexcept;
}
