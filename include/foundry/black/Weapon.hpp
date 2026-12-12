#pragma once

#include <foundry/black/Black.hpp>
#include <foundry/black/Character.hpp>

#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

// BLACK's weapons and their animations (USA default.xbe).
namespace black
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
        // The magnification the sight aims at, a scope's second step's, and the share it
        // closes on its zoom in a step.
        float Zoom;
        float HighZoom;
        float Rate;
        // Whether the sight is a scope, which zooms in steps.
        std::uint8_t Scoped;
    };

    static_assert(offsetof(WeaponOptics, Zoom) == 0xB4 && offsetof(WeaponOptics, HighZoom) == 0xB8);
    static_assert(offsetof(WeaponOptics, Rate) == 0xBC && offsetof(WeaponOptics, Scoped) == 0xC0);

    // A weapon the game knows, by the order it numbers them in (WeaponInstance::ID).
    struct WeaponDefinition
    {
        // The hash of its name, as the levels and the spawns name it.
        std::uint64_t Name;
        GPointer<const WeaponOptics> Optics;
        Padding<0x20 - 0x0C> UnknownC;
    };

    static_assert(sizeof(WeaponDefinition) == 0x20 && offsetof(WeaponDefinition, Optics) == 0x08);

    struct WeaponTable
    {
        Padding<0x01> Unknown0;
        std::uint8_t Count;
        Padding<0x04 - 0x02> Unknown2;
        GPointer<const WeaponDefinition> Definitions;
    };

    static_assert(offsetof(WeaponTable, Count) == 0x01 && offsetof(WeaponTable, Definitions) == 0x04);

    // The weapons the game knows, and the pools their instances and fire modes come from.
    struct WeaponDatabase
    {
        GPointer<const WeaponTable> Table;

        // Read by the weapons' construction (0x1C9FBD) and their lookup's callers
        // (0x1DA5AB, 0x1E88D0).
        FOUNDRY_API static GPointer<GPointer<WeaponDatabase>>::Resolved current;
        // The number of the weapon whose name hashes to the one given, or -1; thiscall, the
        // database in ECX, ret 8.
        FOUNDRY_API static GFunction<std::int8_t(InRegister<bjit::guest::Register::ECX, GPointer<WeaponDatabase>>, std::uint64_t)>::Resolved find;

        static WeaponDatabase* get() noexcept
        {
            return current->get();
        }

        // The weapon numbered id, or null.
        const WeaponDefinition* definition(std::uint32_t id) const noexcept
        {
            return Table && Table->Definitions && id < Table->Count ? &Table->Definitions[id] : nullptr;
        }
    };

    struct WeaponInstance
    {
        // The weapon's number, as the trigger profiles list them.
        std::uint8_t ID;
        Padding<0xD8 - 0x1> Unknown1;
        // 1 while the weapon is ready to fire.
        std::uint32_t State;
        // The seconds before the weapon may fire again, which the fire update at 0x1EEFD0
        // counts down by the clock's step.
        float Wait;
        Padding<0xE8 - 0xE0> UnknownE0;
        GPointer<const WeaponDefinition> Definition;
        // The weapon's sight, if it has one to aim down.
        GPointer<WeaponOptics> Optics;
        GPointer<Character> Owner;
        GPointer<PrimaryFireMode> Primary;
        GPointer<SecondaryFireMode> Secondary;
        Padding<0x102 - 0xFC> UnknownFC;
        // A scope's zoom step, 1 or 2.
        std::uint8_t Stage;
        Padding<0x105 - 0x103> Unknown103;
        std::uint8_t Aiming;
        Padding<1> Unknown106;
        // Whether the scope is up, ready to zoom.
        std::uint8_t ScopeReady;

        FOUNDRY_API static GFunction<void(GPointer<WeaponInstance>, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t)>::Resolved updateFire;
        // Gives the instance in EBX's fire modes back to their pool and clears its owner,
        // as the game's swap does before it makes the instance another weapon (0x1E88F3).
        // Plain ret.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EBX, GPointer<WeaponInstance>>)>::Resolved release;
        // (weapon number in AL, owner in ECX, instance in EDX, 0): makes the instance that
        // weapon, the owner's, its fire modes from the pool, loaded as the weapon is
        // given, as the weapons' pool does (0x1CEE49) and the game's swap (0x1E8907).
        // Ret 4.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EAX, std::uint32_t>, InRegister<bjit::guest::Register::ECX, GPointer<Character>>, InRegister<bjit::guest::Register::EDX, GPointer<WeaponInstance>>, std::uint32_t)>::Resolved initialize;
    };

    static_assert(offsetof(WeaponInstance, State) == 0xD8 && offsetof(WeaponInstance, Wait) == 0xDC && offsetof(WeaponInstance, Definition) == 0xE8);
    static_assert(offsetof(WeaponInstance, Optics) == 0xEC && offsetof(WeaponInstance, Owner) == 0xF0 && offsetof(WeaponInstance, Primary) == 0xF4);
    static_assert(offsetof(WeaponInstance, Secondary) == 0xF8 && offsetof(WeaponInstance, Stage) == 0x102);
    static_assert(offsetof(WeaponInstance, Aiming) == 0x105 && offsetof(WeaponInstance, ScopeReady) == 0x107);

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
        GPointer<Character> Owner;
        Padding<0x54 - 0x4> Unknown4;
        GPointer<AnimationClip> Clip;
        Padding<0x5C - 0x58> Unknown58;
        char Name[13];
        Padding<0x90 - 0x69> Unknown69;
        GPointer<AnimationClip> Previous;

        FOUNDRY_API static GFunction<void(GPointer<AnimationController>)>::Resolved update;
    };

    static_assert(offsetof(AnimationController, Clip) == 0x54 && offsetof(AnimationController, Name) == 0x5C);
    static_assert(offsetof(AnimationController, Previous) == 0x90);
}
