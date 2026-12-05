#pragma once

#include <blackout/Export.hpp>

#include <blackout/input/dualsense/TriggerProfile.hpp>
#include <blackout/input/motion/MotionTracker.hpp>

#include <blackout/Padding.hpp>

#include <cstddef>
#include <cstdint>

// The player's view, as the game turns and aims it (USA default.xbe).
namespace blackout::input::layout
{
    // The player's look controller, which the camera's update turns by the right stick
    // (0x1BD660 to 0x1BD6C0, in ESI) and the aim's update latches (0x1EC8E8, in EBX).
    struct BLACKOUT_API LookController
    {
        Padding<0x18> Unknown0;
        // The view's turn and tilt, in degrees.
        float Yaw;
        float Pitch;
        Padding<0x45 - 0x20> Unknown20;
        // Whether the player aims down the sight, which the aim button toggles.
        std::uint8_t AimWanted;
        Padding<0xB8 - 0x46> Unknown46;
        // The degrees a second the stick turns the view at, held all the way.
        float YawSpeed;
        float PitchSpeed;
        Padding<0xC8 - 0xC0> UnknownC0;
        // The stick's response curve.
        float StickCurve;
        Padding<0xD8 - 0xCC> UnknownCC;
        // The stick's deflection this frame, which the weapon's sway follows.
        float StickYaw;
        float StickPitch;
        Padding<0x101 - 0xE0> UnknownE0;
        std::uint8_t InvertY;
        Padding<0x104 - 0x102> Unknown102;
        // Whether the aim button is held.
        std::uint8_t AimHeld;

        // Whether the view looks down a sight that zooms: aimed, the stick's turn scaled
        // down by scale.
        bool zoomed(float scale) const noexcept
        {
            return AimWanted != 0 && scale < 1.f;
        }

        // Turns the view by the mouse's counts and the gyro's motion, in a frame the stick
        // turns for scaledSeconds of; the weapon's sway follows as it does the stick's.
        void turn(float mouseX, float mouseY, const CameraTurn& motion, float scaledSeconds);

        // Sets whether the view aims: by the aim trigger's pull where one aims, held where
        // set or where the weapon has no sight to zoom, otherwise as the game toggles it.
        void aim(bool keyboard, bool hold, bool supportsZoom, AimPressure trigger);
    };

    static_assert(offsetof(LookController, Yaw) == 0x18 && offsetof(LookController, Pitch) == 0x1C);
    static_assert(offsetof(LookController, AimWanted) == 0x45 && offsetof(LookController, AimHeld) == 0x104);
    static_assert(offsetof(LookController, YawSpeed) == 0xB8 && offsetof(LookController, PitchSpeed) == 0xBC);
    static_assert(offsetof(LookController, StickCurve) == 0xC8 && offsetof(LookController, StickYaw) == 0xD8);
    static_assert(offsetof(LookController, StickPitch) == 0xDC && offsetof(LookController, InvertY) == 0x101);
}
