#pragma once

#include "fixes/WorldLayout.hpp"

#include <blackout/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

// BLACK's weapons and their animations (USA default.xbe), as far as the fixes use them.
namespace blackout::fixes::layout
{
    struct PrimaryFireMode
    {
        Padding<0x18> Unknown0;
        std::uint16_t Rounds;
    };

    struct SecondaryFireMode
    {
        Padding<0x14> Unknown0;
        std::uint32_t Reserve;
    };

    struct WeaponOptics
    {
        Padding<0xB4> Unknown0;
        // The magnification the sight aims at.
        float Zoom;
    };

    static_assert(offsetof(WeaponOptics, Zoom) == 0xB4);

    struct WeaponInstance
    {
        Padding<0xD8> Unknown0;
        // 1 while the weapon is ready to fire.
        std::uint32_t State;
        // The seconds before the weapon may fire again, which the fire update at 0x1EEFD0
        // counts down by the clock's step.
        float Wait;
        Padding<0xEC - 0xE0> UnknownE0;
        // The weapon's sight, if it has one to aim down.
        bjit::Pointer32<WeaponOptics> Optics;
        bjit::Pointer32<Player> Owner;
        bjit::Pointer32<PrimaryFireMode> Primary;
        bjit::Pointer32<SecondaryFireMode> Secondary;
        Padding<0x105 - 0xFC> UnknownFC;
        std::uint8_t Aiming;
    };

    static_assert(offsetof(WeaponInstance, State) == 0xD8 && offsetof(WeaponInstance, Wait) == 0xDC);
    static_assert(offsetof(WeaponInstance, Optics) == 0xEC && offsetof(WeaponInstance, Owner) == 0xF0 && offsetof(WeaponInstance, Primary) == 0xF4);
    static_assert(offsetof(WeaponInstance, Secondary) == 0xF8 && offsetof(WeaponInstance, Aiming) == 0x105);

    // The weapon's motion in the view; the sway's update at 0x1E6392 has it in EAX.
    struct WeaponMotion
    {
        Padding<0x104> Unknown0;
        // How far the sway closes on the view's motion in a step.
        std::array<float, 2> Sway;
    };

    static_assert(offsetof(WeaponMotion, Sway) == 0x104);

    struct AnimationFade
    {
        Padding<0x18> Unknown0;
        // 2 fades the animation out.
        std::uint32_t Mode;
        Padding<0x24 - 0x1C> Unknown1C;
        std::uint16_t Active;
        Padding<2> Unknown26;
    };

    static_assert(sizeof(AnimationFade) == 0x28 && offsetof(AnimationFade, Mode) == 0x18 && offsetof(AnimationFade, Active) == 0x24);

    struct AnimationClip
    {
        // The hash of the weapon's firing loop.
        static constexpr std::uint32_t FireLoop = 0x6D9D2AC0;

        Padding<0x10> Unknown0;
        std::uint32_t Type;
        Padding<4> Unknown14;
        std::uint32_t Hash;
        // The clip's length in frames, which a reload's blur holds for (0x17B30F).
        float Frames;
        Padding<0x88 - 0x20> Unknown20;
        std::array<AnimationFade, 8> Fades;
        // The fade the clip started last.
        std::int16_t FadeSlot;
    };

    static_assert(offsetof(AnimationClip, Type) == 0x10 && offsetof(AnimationClip, Hash) == 0x18 && offsetof(AnimationClip, Frames) == 0x1C);
    static_assert(offsetof(AnimationClip, Fades) == 0x88 && offsetof(AnimationClip, FadeSlot) == 0x1C8);

    // A player's animation, which the update at 0x17B130 takes as its one argument.
    struct AnimationController
    {
        bjit::Pointer32<Player> Owner;
        Padding<0x54 - 0x4> Unknown4;
        bjit::Pointer32<AnimationClip> Clip;
        Padding<0x5C - 0x58> Unknown58;
        char Name[13];
        Padding<0x90 - 0x69> Unknown69;
        bjit::Pointer32<AnimationClip> Previous;
    };

    static_assert(offsetof(AnimationController, Clip) == 0x54 && offsetof(AnimationController, Name) == 0x5C);
    static_assert(offsetof(AnimationController, Previous) == 0x90);
}
