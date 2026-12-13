#pragma once

#include <foundry/black/Black.hpp>
#include <foundry/black/UnitFile.hpp>

namespace black
{
    struct PhysicsSystem;
    struct UnitProp;
    struct World;

    /// @note Both activation loops at 0x1EB4BC dispatch through these slots.
    struct PropMethods
    {
        Padding<0x48> Unknown0;                                                                  ///< Per-frame and rendering methods.
        GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<UnitProp>>)> Reset;       ///< Restores the placement.
        Padding<0x60 - 0x4C> Unknown4C;                                                          ///< Other prop methods.
        GFunction<bool(InRegister<bjit::guest::Register::ECX, GPointer<UnitProp>>)> SkipPhysics; ///< Tests for a separate physics path.
    };

    /// Common prefix of both unit pools. See docs/prop-pools.md for the US image's references.
    struct UnitProp
    {
        GPointer<PropMethods> Methods;     ///< Virtual table.
        Padding<0x8 - 0x4> Unknown4;       ///< Object state.
        std::array<std::uint32_t, 2> Key;  ///< Placement identity.
        Padding<0xB0 - 0x10> Unknown10;    ///< Includes transform and embedded spatial node.
        GPointer<void> Next;               ///< World list link.
        GPointer<void> Physics;            ///< Registered physics record, if any.
        Padding<0x110 - 0xB8> UnknownB8;   ///< Object state.
        GPointer<void> Binding;            ///< Link into a stage script.
        GPointer<PropPlacement> Placement; ///< Resident unit transform and keys.
        GPointer<void> Model;              ///< Resource dictionary entry.
        Padding<0x139 - 0x11C> Unknown11C; ///< Runtime component links.
        std::uint8_t Static;               ///< Bypasses physics registration.
        Padding<1> Unknown13A;             ///< State.
        std::uint8_t Active;               ///< World membership checked at 0x1CE270.

        /// Registers physics as in the activation loop at 0x1EB51A.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, std::uint32_t>, InRegister<bjit::guest::Register::ECX, std::int32_t>, GPointer<PhysicsSystem>, GPointer<UnitProp>, std::uint32_t)>::Resolved RegisterPhysics;
        /// Inserts the prop and its spatial node into the world.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<UnitProp>>, GPointer<World>)>::Resolved Attach;
        /// Removes the prop, including physics and spatial membership.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<UnitProp>>, InRegister<bjit::guest::Register::EDI, GPointer<World>>, std::uint32_t)>::Resolved Detach;
    };

    /// @note 0x1EB536 advances one compact object.
    struct CompactProp
    {
        UnitProp Object;                   ///< Shared state.
        Padding<0x1D0 - 0x13C> Unknown13C; ///< Compact components.
    };

    /// @note 0x1EB5B7 advances one compound object.
    struct CompoundProp
    {
        UnitProp Object;                   ///< Shared state.
        Padding<0x200 - 0x13C> Unknown13C; ///< Compound components.
    };

    static_assert(offsetof(PropMethods, Reset) == 0x48 && offsetof(PropMethods, SkipPhysics) == 0x60);
    static_assert(offsetof(UnitProp, Placement) == 0x114 && offsetof(UnitProp, Active) == 0x13B);
    static_assert(sizeof(CompactProp) == 0x1D0 && sizeof(CompoundProp) == 0x200);
}
