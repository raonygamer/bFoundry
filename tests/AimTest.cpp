#include <foundry/black/LookController.hpp>
#include <foundry/input/camera/LookInput.hpp>

/// @return Zero if the aim request follows the binding across weapon changes.
int main()
{
    using foundry::input::Aim;
    black::LookController look = {};
    // A shotgun can gain sights after the camera has sampled the trigger.
    // Switch to a magnified weapon and back with the same input device.
    for (const bool magnified : { false, true, false })
    {
        Aim(look, false, false, magnified, { 1.f, true });
        if (!look.AimWanted)
            return 1;
        Aim(look, false, false, magnified, { 0.f, false });
        if (look.AimWanted)
            return 2;
    }

    // At the resistance point a trigger can be pressed with zero extra travel.
    Aim(look, false, false, false, { 0.f, true });
    if (!look.AimWanted)
        return 3;
    Aim(look, true, true, false, { 1.f, true });
    if (look.AimWanted)
        return 4;
    look.AimHeld = 1;
    Aim(look, false, false, false, {});
    if (!look.AimWanted)
        return 5;
    look.AimHeld = 0;
    Aim(look, false, false, true, {});
    if (!look.AimWanted)
        return 6;
    Aim(look, false, true, true, {});
    return look.AimWanted ? 7 : 0;
}
