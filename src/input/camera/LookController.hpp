#pragma once
#include <blackout/ControllerMotion.hpp>
#include <blackout/GamepadEffects.hpp>
#include <blackout/Padding.hpp>

namespace input
{
    // Retail player controller at the look and aim instruction sites.
    struct LookController
    {
        blackout::Padding<0x18> BeforeLook;
        float Yaw, Pitch;
        blackout::Padding<0x45 - 0x20> BeforeAim;
        std::uint8_t AimWanted;
        blackout::Padding<0xB8 - 0x46> BeforeSpeed;
        float YawSpeed, PitchSpeed;
        blackout::Padding<8> BeforeCurve;
        float StickCurve;
        blackout::Padding<0xD8 - 0xCC> BeforeStick;
        float StickYaw, StickPitch;
        blackout::Padding<0x101 - 0xE0> BeforeInvert;
        std::uint8_t InvertY;
        blackout::Padding<2> BeforeHeld;
        std::uint8_t AimHeld;

        bool zoomed(float scale) const;
        void turn(float mouseX, float mouseY, const blackout::CameraTurn& motion, float scaledSeconds);
        void aim(bool keyboard, bool hold, bool supportsZoom, blackout::AimPressure trigger);
    };

    static_assert(offsetof(LookController, Yaw) == 0x18 && offsetof(LookController, Pitch) == 0x1C);
    static_assert(offsetof(LookController, AimWanted) == 0x45 && offsetof(LookController, AimHeld) == 0x104);
    static_assert(offsetof(LookController, YawSpeed) == 0xB8 && offsetof(LookController, PitchSpeed) == 0xBC);
    static_assert(offsetof(LookController, StickCurve) == 0xC8 && offsetof(LookController, StickYaw) == 0xD8 && offsetof(LookController, StickPitch) == 0xDC);
    static_assert(offsetof(LookController, InvertY) == 0x101);
}
