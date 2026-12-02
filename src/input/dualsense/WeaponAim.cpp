#include "WeaponAim.hpp"
#include "TriggerProfile.hpp"
#include <algorithm>
#include <cmath>

namespace input
{
    void WeaponAim::apply(retail::WeaponInstance& weapon, float pressure, float previous, float& next, float frameShare)
    {
        if (!weapon.Aiming || !weapon.Optics || (weapon.Optics->Scoped && (!weapon.ScopeReady || (weapon.Stage != 1 && weapon.Stage != 2))))
            return;
        if (weapon.ID == WA2000 && weapon.Optics->Scoped)
        {
            const bool high = pressure >= .5f;
            weapon.Stage = high ? 2 : 1;
            const float target = high ? weapon.Optics->HighZoom : 1 + 2 * pressure * (weapon.Optics->Zoom - 1);
            next = previous < target ? std::min(target, previous * std::pow(1 + weapon.Optics->Rate, frameShare))
                                     : std::max(target, previous * std::pow(1 - weapon.Optics->Rate, frameShare));
            return;
        }
        const float full = weapon.Optics->Scoped && weapon.Stage == 2 ? weapon.Optics->HighZoom : weapon.Optics->Zoom;
        if (pressure >= 1 || full <= 1)
            return;
        const float target = 1 + pressure * (full - 1);
        next = previous <= target ? std::min(next, target) : std::max(target, std::min(next, 1 + (previous - 1) * std::pow(1 - *s_ReleaseRate, frameShare)));
    }
}
