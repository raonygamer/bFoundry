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
        GPointer<CollisionBox> Shape;                  ///< Collision geometry.
        Padding<0x10 - 4> Unknown4;                    ///< Shape data.
        std::array<Vector4, 3> Basis;                  ///< World basis before registration.
        Vector3 Position;                              ///< Initial world origin.
        Padding<4> Unknown4C;                          ///< Homogeneous coordinate.
        GPointer<const std::array<Vector4, 4>> Offset; ///< Optional local transform applied by 0x11749.
        Padding<4> Unknown54;                          ///< Remaining fixture data.
        GPointer<PhysicsBody> Body;                    ///< Solver-owned instance, valid only while registered.
        Padding<0x70 - 0x5C> Unknown5C;                ///< Material and index.
    };

    static_assert(sizeof(PhysicsFixture) == 0x70 && offsetof(PhysicsFixture, Offset) == 0x50 && offsetof(PhysicsFixture, Body) == 0x58);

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
