#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/Weapon.hpp>

namespace foundry::input
{
    /// The sight's zoom as the aim trigger's pull sets it, rather than all or nothing.
    class FOUNDRY_API WeaponAim
    {
    public:
        /// Limits the game's zoom step to the pressure-selected target, leaving inactive or unready optics alone.
        ///
        /// @note The two-stage profile selects the upper stage at half travel.
        /// @param weapon Game instance currently held by the local player.
        /// @param pressure Normalized trigger travel beyond actuation.
        /// @param previous Magnification before the update.
        /// @param next Magnification proposed by the game, adjusted in place.
        /// @param frameShare Elapsed fraction of a console frame.
        static void Apply(black::WeaponInstance& weapon, float pressure, float previous, float& next, float frameShare);
    };
}
