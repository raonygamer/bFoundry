#pragma once

#include <foundry/black/Black.hpp>
#include <foundry/black/Physics.hpp>

namespace black
{
    /// Shared in-flight object. Both launch paths use a stride of 0x120 (0x1DD047 and 0x1E361D).
    struct Projectile
    {
        foundry::Padding<0xA0> Unknown0;            ///< Spatial object.
        Vector4 Position;                           ///< World origin at 0x1DDAA8.
        foundry::Padding<0xF0 - 0xB0> UnknownB0;    ///< Physics and model state.
        Vector4 Velocity;                           ///< Written at 0x1DD124 and 0x1DDA81.
        Vector4 ImpactDirection;                    ///< Ray result at 0x1E432E, normalized for the explosion at 0x1E3554.
        foundry::Padding<0x117 - 0x110> Unknown110; ///< Lifetime and flight state.
        std::uint8_t AILaunch;                      ///< Rocket launched ahead of the character (0x1DDC05).
        std::uint8_t Flag;                          ///< Throw flag at 0x1DD156 or rocket launch flag at 0x1DDC0B.
        foundry::Padding<0x120 - 0x119> Unknown119; ///< Tail of the pool entry.

        /// Begins the flight from the muzzle or ahead of an AI firing position.
        /// @note 0x1E364E passes the rocket in ESI, velocity in EAX and the AI flag in BL.
        ///       0x1DDA79 selects the ray origin and 0x1DDC0B stores the flight flags. Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Projectile>>, InRegister<bjit::guest::Register::EAX, GPointer<const Vector4>>, InRegister<bjit::guest::Register::EBX, std::uint32_t>)>::Resolved LaunchRocket;
        /// Advances a loose grenade or launcher round in ECX, including the fuse on a resting grenade.
        /// @note 0x1E4A3A saves ECX in ESI. 0x1E4A4A tests collisions, 0x1E4A54 adds the delta to the timer.
        ///       0x1E4AC3 and 0x1E4ADF detonate a timed grenade. Ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<Projectile>>, float)>::Resolved UpdateGrenade;
        /// Steps one live rocket in ECX by the supplied duration.
        /// @note 0x1E43FA saves ECX in EDI. 0x1E4425 tests the flight path and 0x1E4432 subtracts the frame delta. Ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<Projectile>>, float)>::Resolved UpdateRocket;
    };

    static_assert(sizeof(Projectile) == 0x120 && offsetof(Projectile, ImpactDirection) == 0x100 && offsetof(Projectile, Flag) == 0x118);

    /// Native grenade and rocket allocator.
    struct ProjectilePool
    {
        /// Aligned axes and origin in world space.
        using Transform = std::array<Vector4, 4>;

        static constexpr std::uint32_t Enemy = 0;  ///< Enemy attack.
        static constexpr std::uint32_t Ally = 1;   ///< Friendly AI attack.
        static constexpr std::uint32_t Player = 3; ///< Locally controlled character.

        /// Projectile pool used by the native fire routines.
        /// @note 0x1E328A passes the pool in EDI.
        FOUNDRY_API static GPointer<GPointer<ProjectilePool>>::Resolved Current;

        /// Fires a grenade from a launcher.
        /// @note EDI is the pool. 0x1DCE9A stores the side. Transform, velocity and side, ret 12.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<ProjectilePool>>, GPointer<const Transform>, GPointer<const Vector4>, std::uint32_t)>::Resolved FireGrenade;
        /// Throws a hand grenade.
        /// @note EDI is the pool. 0x1DD00A reads the extra throw flag in addition to the launch arguments, ret 16.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<ProjectilePool>>, GPointer<const Transform>, GPointer<const Vector4>, std::uint32_t, std::uint32_t)>::Resolved ThrowGrenade;
        /// Fires a rocket with a trail effect.
        /// @note ECX is the pool, EDI the side. 0x1E3639 reads the transform, 0x1E3644 the velocity,
        ///       0x1E365B and 0x1E365F the two halves of the trail key. Ret 16.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<ProjectilePool>>, InRegister<bjit::guest::Register::EDI, std::uint32_t>, GPointer<const Transform>, GPointer<const Vector4>, std::uint64_t)>::Resolved FireRocket;

        /// Retires a grenade and schedules its blast.
        /// @note 0x1E368A uses EAX as the pool, 0x1E36B0 finds the projectile passed on the stack.
        ///       0x1E373F reads its side before 0x1E375E dispatches the explosion. Ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<ProjectilePool>>, GPointer<Projectile>)>::Resolved DetonateGrenade;
        /// Retires a rocket, optionally scheduling its blast.
        /// @note 0x1E34C9 uses EAX as the pool. 0x1E34F0 compares with the projectile,
        ///       0x1E354C tests the detonation flag and 0x1E3561 selects the effect. Ret 12.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<ProjectilePool>>, GPointer<Projectile>, std::uint32_t, std::uint32_t)>::Resolved RemoveRocket;

        std::array<Projectile, 32> GrenadePool;     ///< Starts at the base of the pool.
        std::array<Projectile, 16> RocketPool;      ///< Native projectile objects.
        std::array<std::uint32_t, 32> GrenadeSides; ///< Ownership at 0x1DCE9A and 0x1DD040.
        std::array<std::uint32_t, 16> RocketSides;  ///< Ownership at 0x1E3616.
        foundry::Padding<0x40> Unknown36C0;         ///< Remaining per-projectile data.
        std::array<std::uint8_t, 32> Grenades;      ///< Active flags checked at 0x1DCE73 and 0x1DD013.
        std::array<std::uint8_t, 16> Rockets;       ///< Active flags checked at 0x1E35F6.
    };

    static_assert(offsetof(ProjectilePool, RocketSides) == 0x3680 && offsetof(ProjectilePool, Grenades) == 0x3700 && offsetof(ProjectilePool, Rockets) == 0x3720);
}
