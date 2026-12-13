#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <cstddef>
#include <cstdint>

/// @file
/// The player's view, as the game turns and aims it (USA default.xbe).

namespace black
{
    using foundry::Padding;

    /// View angles, stick response and aiming state for the player.
    ///
    /// @note The player's look controller, which the camera's update turns by the right stick (0x1BD660 to
    ///       0x1BD6C0, in ESI) and the aim's update latches (0x1EC8E8, in EBX).
    struct LookController
    {
        Padding<0x18> Unknown0; ///< Unmapped bytes before Yaw.
        /// The view's turn and tilt, in degrees.
        float Yaw;
        float Pitch;                    ///< Vertical tilt in degrees.
        Padding<0x45 - 0x20> Unknown20; ///< Unmapped bytes before AimWanted.
        /// Whether the player aims down the sight, which the aim button toggles.
        std::uint8_t AimWanted;
        Padding<0xB8 - 0x46> Unknown46; ///< Unmapped bytes before YawSpeed.
        /// The degrees a second the stick turns the view at, held all the way.
        float YawSpeed;
        float PitchSpeed;               ///< Degrees of tilt per second at full deflection.
        Padding<0xC8 - 0xC0> UnknownC0; ///< Unmapped bytes before StickCurve.
        /// The stick's response curve.
        float StickCurve;
        Padding<0xD8 - 0xCC> UnknownCC; ///< Unmapped bytes before StickYaw.
        /// The stick's deflection this frame, which the weapon's sway follows.
        float StickYaw;
        float StickPitch;                  ///< Vertical deflection used by the view this frame.
        Padding<0x101 - 0xE0> UnknownE0;   ///< Unmapped bytes before InvertY.
        std::uint8_t InvertY;              ///< Whether vertical stick input reverses tilt.
        Padding<0x104 - 0x102> Unknown102; ///< Unmapped bytes before AimHeld.
        /// Whether the aim button is held.
        std::uint8_t AimHeld;

        /// Checks for a sight that slows rotation.
        ///
        /// @param scale Multiplier applied to the stick's turning rate.
        /// @return True while aiming with @p scale below one.
        bool IsZoomed(float scale) const noexcept
        {
            return AimWanted != 0 && scale < 1.f;
        }
    };

    static_assert(offsetof(LookController, Yaw) == 0x18 && offsetof(LookController, Pitch) == 0x1C);
    static_assert(offsetof(LookController, AimWanted) == 0x45 && offsetof(LookController, AimHeld) == 0x104);
    static_assert(offsetof(LookController, YawSpeed) == 0xB8 && offsetof(LookController, PitchSpeed) == 0xBC);
    static_assert(offsetof(LookController, StickCurve) == 0xC8 && offsetof(LookController, StickYaw) == 0xD8);
    static_assert(offsetof(LookController, StickPitch) == 0xDC && offsetof(LookController, InvertY) == 0x101);
}
