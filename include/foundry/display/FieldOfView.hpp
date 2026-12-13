#pragma once

#include <foundry/Export.hpp>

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

    /// Adjusts the player view, culling frustum and particle scale together. Aiming blends back to the sight's
    /// own magnification.
    ///
    /// @param hooks Group owning all three instruction hooks.
    /// @return False with no hooks installed if any expected game instruction is absent.
    /// @note BLACK draws the held weapon with the world view. A separate weapon view would require a projection
    ///       override for a group of draws, which bRunner does not offer.
    FOUNDRY_API bool WidenView(HookGroup& hooks);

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
