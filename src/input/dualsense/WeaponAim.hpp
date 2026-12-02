#pragma once
#include <blackout/RetailWeaponInstance.hpp>

namespace input
{
    class WeaponAim
    {
    public:
        static void apply(retail::WeaponInstance& weapon, float pressure, float previous, float& next, float frameShare);

    private:
        static constexpr blackout::GPointer<const float> s_ReleaseRate{ 0x295CB8 };
    };
}
