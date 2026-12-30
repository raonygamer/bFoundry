#pragma once

#include <foundry/black/Physics.hpp>

namespace black
{
    /// Shape dispatch table used by the USA narrow phase.
    struct ShapeMethods
    {
        std::uint32_t Kind;                                      ///< Box is kind four.
        FOUNDRY_API static GPointer<ShapeMethods>::Resolved Box; ///< Static box dispatch table.
    };

    struct World;

    /// What a ray through the world met first.
    struct alignas(16) WorldHit
    {
        /// Static level sectors only, excluding props, characters and transient contacts.
        static constexpr std::uint32_t Geometry = 1;

        /// The surfaces a character stands on: sectors and props, as its ground probe asks for (0x1DF696).
        static constexpr std::uint32_t Ground = 0xA1;

        Vector4 Point;                  ///< Nearest intersection.
        Vector4 Normal;                 ///< Surface normal.
        float Fraction;                 ///< Distance along the segment, normalized to its length.
        GPointer<void> Entity;          ///< The prop or character met, or null for a sector.
        std::uint32_t Material;         ///< Surface flags and footstep material.
        std::uint32_t Flags;            ///< Additional hit classification.
        std::int32_t Sector;            ///< Unit of the sector met, or -1.
        Padding<0x40 - 0x34> Unknown34; ///< Alignment.

        /// Traces a segment through the world.
        ///
        /// @note (start in EAX, end in ECX, world, what to meet, two zeros, result): ret 0x14, AL set on a hit. Both
        ///       points are loaded aligned to 16 bytes (0x1DAFFC). Bit 0 of the mask meets the sectors (0x1DB081) and
        ///       the others kinds of objects (0x1DB11F).
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EAX, GPointer<const Vector4>>, InRegister<bjit::guest::Register::ECX, GPointer<const Vector4>>, GPointer<World>, std::uint32_t, std::uint32_t, std::uint32_t, GPointer<WorldHit>)>::Resolved Trace;
    };

    static_assert(offsetof(WorldHit, Fraction) == 0x20 && offsetof(WorldHit, Sector) == 0x30 && sizeof(WorldHit) == 0x40);

    /// Box descriptor consumed by the game's collision routines.
    struct CollisionBox
    {
        std::array<Vector4, 4> Transform; ///< Local basis and origin.
        Vector3 Half;                     ///< Distances to the faces.
        Padding<0x58 - 0x4C> Unknown4C;   ///< Shape parameters.
        GPointer<ShapeMethods> Methods;   ///< Shared dispatch table.
        std::uint32_t Flags;              ///< One for a solid box.
    };

    static_assert(sizeof(CollisionBox) == 0x60 && offsetof(CollisionBox, Methods) == 0x58);

    /// Single rigid body definition read by the USA fixture constructor at 0xA0C50.
    struct BodyDefinition
    {
        GPointer<CollisionBox> Shape;   ///< Borrowed for the lifetime of the assembly.
        Padding<0x10 - 4> Unknown4;     ///< Shape metadata.
        Vector3 InverseInertia;         ///< Principal inverse moments.
        Padding<4> Unknown1C;           ///< Vector padding.
        float InverseMass;              ///< Reciprocal dynamic mass.
        float Mass;                     ///< Dynamic mass.
        std::array<float, 4> Motion;    ///< Motion coefficients copied into the body.
        Padding<0x40 - 0x38> Unknown38; ///< Body options.
        Vector3 Surface;                ///< Material coefficients.
        Padding<0xA0 - 0x4C> Unknown4C; ///< Remaining definition data.
    };

    static_assert(sizeof(BodyDefinition) == 0xA0 && offsetof(BodyDefinition, Surface) == 0x40);

    /// Assembly description consumed at 0x7BB10.
    struct PhysicsDefinition
    {
        std::uint32_t Count;             ///< Number of rigid bodies.
        GPointer<BodyDefinition> Bodies; ///< Array of Count definitions.
        Padding<0x20 - 8> Unknown8;      ///< Constraint and exclusion tables, zero for a standalone body.
    };

    /// Fixture allocated inline after the assembly header.
    struct PhysicsFixture
    {
        GPointer<CollisionBox> Shape;   ///< Collision geometry.
        Padding<0x10 - 4> Unknown4;     ///< Shape data.
        std::array<Vector4, 3> Basis;   ///< World basis before registration.
        Vector3 Position;               ///< Initial world origin.
        Padding<0x58 - 0x4C> Unknown4C; ///< Homogeneous coordinate and mass references.
        GPointer<PhysicsBody> Body;     ///< Solver-owned instance, valid only while registered.
        Padding<0x70 - 0x5C> Unknown5C; ///< Material and index.
    };

    static_assert(sizeof(PhysicsFixture) == 0x70 && offsetof(PhysicsFixture, Body) == 0x58);

    /// One solver registration. Its inline fixtures follow the header on a 16-byte boundary.
    struct PhysicsAssembly
    {
        std::uint32_t Index;               ///< Index in the solver registration table.
        Padding<4> Unknown4;               ///< Pair exclusions.
        std::uint32_t Count;               ///< Number of fixtures.
        GPointer<PhysicsFixture> Fixtures; ///< Inline fixture array.
        Padding<8> Unknown10;              ///< Constraints.
        std::uint32_t Layer;               ///< Collision mask used at 0x7D746.
        Padding<4> Unknown1C;              ///< End padding.

        /// Constructs an assembly in caller-provided storage including its fixtures.
        FOUNDRY_API static GFunction<GPointer<PhysicsAssembly>(GPointer<PhysicsAssembly>, GPointer<PhysicsDefinition>)>::Resolved Construct;
        /// Activates a registered dynamic assembly.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<PhysicsAssembly>>)>::Resolved Wake;
    };

    static_assert(sizeof(PhysicsAssembly) == 0x20 && offsetof(PhysicsAssembly, Layer) == 0x18);
}
