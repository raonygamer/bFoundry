#pragma once
#include <array>
#include <blackout/RetailWeaponInstance.hpp>

namespace simulation
{
    struct Player
    {
        blackout::Padding<0x29C> BeforeWeapon;
        blackout::GPointer<retail::WeaponInstance> Weapon;
        blackout::Padding<4> BeforeZoom;
        float Zoom;
        blackout::Padding<0x32C - 0x2A8> BeforeRequest;
        std::uint32_t FireRequest;
    };

    struct PlayerWorld
    {
        static const blackout::GPointer<blackout::GPointer<PlayerWorld>> Current;
        blackout::Padding<0x30> BeforePlayer;
        Player Local;
    };

    inline constexpr blackout::GPointer<blackout::GPointer<PlayerWorld>> PlayerWorld::Current{ 0x2D45D4 };

    struct WeaponMotion
    {
        blackout::Padding<0x104> BeforeSway;
        std::array<float, 2> Sway;
    };

    struct Fade
    {
        blackout::Padding<0x18> BeforeMode;
        std::uint32_t Mode;
        blackout::Padding<8> BeforeActive;
        std::uint16_t Active, Unknown;
    };

    struct AnimationClip
    {
        blackout::Padding<0x10> BeforeType;
        std::uint32_t Type, Unknown, Hash;
        blackout::Padding<0x88 - 0x1C> BeforeFades;
        std::array<Fade, 8> Fades;
        std::int16_t FadeSlot;
    };

    struct AnimationController
    {
        blackout::GPointer<Player> Owner;
        blackout::Padding<0x54 - 4> BeforeClip;
        blackout::GPointer<AnimationClip> Clip;
        blackout::Padding<4> BeforeName;
        char Name[13];
        blackout::Padding<0x90 - 0x69> BeforePrevious;
        blackout::GPointer<AnimationClip> Previous;
    };

    static_assert(offsetof(Player, Zoom) == 0x2A4 && offsetof(Player, FireRequest) == 0x32C);
    static_assert(sizeof(Fade) == 0x28 && offsetof(AnimationClip, Fades) == 0x88 && offsetof(AnimationClip, FadeSlot) == 0x1C8);
    static_assert(offsetof(AnimationController, Name) == 0x5C && offsetof(AnimationController, Previous) == 0x90);
}
