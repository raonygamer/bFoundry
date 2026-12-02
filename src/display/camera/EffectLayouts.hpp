#pragma once
#include <blackout/RetailWeaponInstance.hpp>

namespace display::effects
{
    using blackout::GPointer;
    using blackout::Padding;

    // US particle and muzzle routines use affine matrices with the position in the last row.
    struct alignas(16) Vector
    {
        float Values[4];
    };

    struct Matrix
    {
        static const GPointer<const Matrix> Identity;
        Vector Basis[3], Position;
    };

    inline constexpr GPointer<const Matrix> Matrix::Identity{ 0x5655C0 };
    static_assert(sizeof(Matrix) == 64 && offsetof(Matrix, Position) == 48);

    struct Locators
    {
        Padding<0x38> BeforeIndices;
        std::int32_t Indices[8];
    };

    struct Rig
    {
        Padding<0x50> BeforeLocators;
        GPointer<Locators> Table;
    };

    struct Player
    {
        Padding<0xF0> BeforeView;
        Vector Forward, Eye;
        Padding<0x328 - 0x110> BeforeRig;
        GPointer<Rig> Model;
    };

    struct World
    {
        static const GPointer<GPointer<World>> Current;
        Padding<0x30> BeforePlayer;
        Player LocalPlayer;
    };

    inline constexpr GPointer<GPointer<World>> World::Current{ 0x2D45D4 };
    static_assert(offsetof(World, LocalPlayer) == 0x30 && offsetof(Player, Forward) == 0xF0 && offsetof(Player, Eye) == 0x100 && offsetof(Player, Model) == 0x328);

    struct Effect
    {
        Padding<0x44> BeforeOwner;
        GPointer<Player> Owner;
    };

    struct EffectList
    {
        Padding<0x2440> BeforeLocators;
        std::uint32_t LocatorIndices[80];
    };

    struct Shot
    {
        Padding<4> BeforeWeapon;
        GPointer<retail::WeaponInstance> Weapon;
    };

    struct Bullet
    {
        Padding<0x70> BeforeShot;
        GPointer<Shot> Fired;
    };

    static_assert(offsetof(Bullet, Fired) == 0x70 && offsetof(Effect, Owner) == 0x44 && offsetof(EffectList, LocatorIndices) == 0x2440);
}
