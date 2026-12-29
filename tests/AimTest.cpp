#include <foundry/black/LookController.hpp>
#include <foundry/display/FieldOfView.hpp>
#include <foundry/input/camera/LookInput.hpp>
#include <runner/tests/Suite.hpp>

/// @return Zero if the aim request follows the binding across weapon changes.
static int Run()
{
    using foundry::display::AimZoom;
    using foundry::input::Aim;
    // Opting out restores the original projection. Unity still goes through the aim animation.
    static_assert(AimZoom{}.Magnification(5.f, 5.f) == 0.f);
    static_assert(AimZoom{ 1.f }.Magnification(2.f, 2.f) == 1.f);
    static_assert(AimZoom{ 2.f }.Magnification(1.f, 1.f) == 0.f);
    static_assert(AimZoom{ 2.f, 1.2f }.Magnification(1.2f, 1.f) == 2.f);
    static_assert(AimZoom{ 1.5f }.Magnification(1.75f, 2.5f) == 1.25f);
    // Both stages stay on the same curve as the analog trigger.
    static_assert(AimZoom{ 2.f }.Magnification(1.f, 5.f) == 1.f);
    static_assert(AimZoom{ 2.f }.Magnification(2.f, 5.f) == 1.25f);
    static_assert(AimZoom{ 2.f }.Magnification(5.1f, 5.f) == 2.f);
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

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
