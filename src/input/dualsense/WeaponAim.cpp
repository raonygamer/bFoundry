#include <blackout/input/dualsense/WeaponAim.hpp>

#include <blackout/input/dualsense/TriggerProfile.hpp>

#include <bjit/Memory.hpp>

#include <algorithm>
#include <cmath>

namespace blackout::input
{
    namespace
    {
        // The share the zoom falls back by in a step, as the sight is let go.
        constexpr bjit::Address ReleaseRate = 0x00295CB8;
    }

    void WeaponAim::apply(fixes::layout::WeaponInstance& weapon, float pressure, float previous, float& next, float frameShare)
    {
        const auto* optics = weapon.Optics.get();
        if (!weapon.Aiming || !optics || (optics->Scoped && (!weapon.ScopeReady || (weapon.Stage != 1 && weapon.Stage != 2))))
        {
            return;
        }
        if (weapon.ID == WA2000 && optics->Scoped)
        {
            const bool high = pressure >= .5f;
            weapon.Stage = high ? 2 : 1;
            const float target = high ? optics->HighZoom : 1.f + 2.f * pressure * (optics->Zoom - 1.f);
            next = previous < target ? std::min(target, previous * std::pow(1.f + optics->Rate, frameShare)) : std::max(target, previous * std::pow(1.f - optics->Rate, frameShare));
            return;
        }
        const float full = optics->Scoped && weapon.Stage == 2 ? optics->HighZoom : optics->Zoom;
        if (pressure >= 1.f || full <= 1.f)
        {
            return;
        }
        const float target = 1.f + pressure * (full - 1.f);
        const float release = bjit::load<float>(ReleaseRate);
        next = previous <= target ? std::min(next, target) : std::max(target, std::min(next, 1.f + (previous - 1.f) * std::pow(1.f - release, frameShare)));
    }
}
