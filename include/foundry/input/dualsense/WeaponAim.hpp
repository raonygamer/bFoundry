#pragma once

#include <foundry/Export.hpp>

#include <foundry/fixes/WeaponLayout.hpp>

namespace foundry::input
{
    // The sight's zoom as the aim trigger's pull sets it, rather than all or nothing.
    class FOUNDRY_API WeaponAim
    {
    public:
        // Sets next, the zoom the weapon's update reached from previous in a step of
        // frameShare of the console's, by pressure, the trigger's pull from 0 to 1.
        static void apply(fixes::layout::WeaponInstance& weapon, float pressure, float previous, float& next, float frameShare);
    };
}
