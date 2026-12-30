#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

/// @file
/// The player's view, as the game turns and aims it (USA default.xbe).

namespace black
{
    using foundry::Padding;

    struct Character;
    struct PadDevice;

    /// Life-cycle callbacks shared by the player and death controllers.
    /// @note The handover at 0x1D54FD calls Leave on the outgoing controller and Enter on its successor.
    struct ControllerMethods
    {
        Padding<4> Unknown0;                                                           ///< First virtual method.
        GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<void>>)> Enter; ///< Starts this controller.
        GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<void>>)> Leave; ///< Releases this controller.
    };

    /// Controller driving the player during the death sequence.
    struct DeathController
    {
        GPointer<ControllerMethods> Methods; ///< Native callbacks.

        /// Updates the fall and eventually requests a pause and mission failure at 0x1C6CAD.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<DeathController>>)>::Resolved Update;
    };

    /// View angles, stick response and aiming state for the player.
    ///
    /// @note The player's look controller, which the camera's update turns by the right stick (0x1BD660 to
    ///       0x1BD6C0, in ESI) and the aim's update latches (0x1EC8E8, in EBX).
    struct LookController
    {
        GPointer<ControllerMethods> Methods; ///< Native callbacks.
        Padding<0x18 - 4> Unknown4;          ///< Unmapped bytes before Yaw.
        /// The view's turn and tilt, in degrees.
        float Yaw;
        float Pitch;                    ///< Vertical tilt in degrees.
        float Speed;                    ///< Movement rate read from the active controller at 0x1F0A59.
        Padding<0x45 - 0x24> Unknown24; ///< Unmapped bytes before AimWanted.
        /// Whether the player aims down the sight, which the aim button toggles.
        std::uint8_t AimWanted;
        Padding<0x60 - 0x46> Unknown46; ///< Unmapped bytes before Move.
        /// Physical movement direction formed at 0x1CC77C, then scaled by Speed and the step at 0x1F0A63.
        std::array<float, 4> Move;
        Padding<0x8C - 0x70> Unknown70; ///< Unmapped bytes before Body.
        GPointer<Character> Body;       ///< Owner read on event 5 at 0x1D54D7.
        Padding<0xA8 - 0x90> Unknown90; ///< Unmapped bytes before Pad.
        GPointer<PadDevice> Pad;        ///< Assigned controller read at 0x1EC495.
        Padding<0xB8 - 0xAC> UnknownAC; ///< Unmapped bytes before YawSpeed.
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
        float Strafe;                      ///< Right minus left after action mapping at 0x1EC5EB.
        float Forward;                     ///< Forward minus reverse after action mapping at 0x1EC5A5.
        Padding<0x101 - 0xE8> UnknownE8;   ///< Unmapped bytes before InvertY.
        std::uint8_t InvertY;              ///< Whether vertical stick input reverses tilt.
        Padding<0x104 - 0x102> Unknown102; ///< Unmapped bytes before AimHeld.
        /// Whether the aim button is held.
        std::uint8_t AimHeld;
        Padding<0x110 - 0x105> Unknown105; ///< Unmapped bytes before DeathSequence.
        std::int32_t DeathSequence;        ///< Positive selects a scripted death at 0x1D54CE.

        /// Handles a character message in the player's normal controller.
        /// @note ECX is the controller. Event 5 hands it to the death controller (0x1D54C0, ret 16).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<LookController>>, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t)>::Resolved Message;

        /// Activates the controller, requesting mission failure if the owner is dead (0x1BD360).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<LookController>>)>::Resolved Enter;

        /// Samples movement, aim and weapon input for this player.
        /// @note The controller is in ECX at 0x1EC450. Both exits use a plain ret (0x1ED1A3 and 0x1ED1D6).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<LookController>>)>::Resolved ReadInput;

        /// Checks for a sight that slows rotation.
        ///
        /// @param scale Multiplier applied to the stick's turning rate.
        /// @return True while aiming with @p scale below one.
        bool IsZoomed(float scale) const noexcept
        {
            return AimWanted != 0 && scale < 1.f;
        }
    };

    static_assert(offsetof(ControllerMethods, Leave) == 8);
    static_assert(offsetof(LookController, Body) == 0x8C && offsetof(LookController, DeathSequence) == 0x110);
    static_assert(offsetof(LookController, Yaw) == 0x18 && offsetof(LookController, Pitch) == 0x1C);
    static_assert(offsetof(LookController, AimWanted) == 0x45 && offsetof(LookController, AimHeld) == 0x104);
    static_assert(offsetof(LookController, Move) == 0x60);
    static_assert(offsetof(LookController, Speed) == 0x20 && offsetof(LookController, Strafe) == 0xE0 && offsetof(LookController, Forward) == 0xE4);
    static_assert(offsetof(LookController, Pad) == 0xA8);
    static_assert(offsetof(LookController, YawSpeed) == 0xB8 && offsetof(LookController, PitchSpeed) == 0xBC);
    static_assert(offsetof(LookController, StickCurve) == 0xC8 && offsetof(LookController, StickYaw) == 0xD8);
    static_assert(offsetof(LookController, StickPitch) == 0xDC && offsetof(LookController, InvertY) == 0x101);
}
