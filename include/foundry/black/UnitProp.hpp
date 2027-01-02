#pragma once

#include <foundry/black/Black.hpp>
#include <foundry/black/DrawMesh.hpp>
#include <foundry/black/UnitFile.hpp>

namespace black
{
    using foundry::Padding;

    struct PhysicsAssembly;
    struct PhysicsSystem;
    struct PhysicsGroup;
    struct UnitProp;
    struct World;

    /// One damage state of a prop's model, or one of its components.
    struct PropPart
    {
        Padding<0x5A> Unknown0;         ///< Parts shown and limits.
        std::uint8_t Flags;             ///< Scripted among others.
        Padding<0xC8 - 0x5B> Unknown5B; ///< Physics and effects.
        std::uint32_t Chain;            ///< Nonzero for a part the unit keeps a table of (0x1C7359).
        std::int16_t Next;              ///< Next damage state, -1 for destruction.
        std::uint8_t States;            ///< How many states follow, more than one for a compound prop (0x1C7405).
        Padding<0xD0 - 0xCF> UnknownCF; ///< Alignment.

        /// Flags' bit of a prop the unit counts and gives room of its own (0x1CD55D).
        static constexpr std::uint8_t Scripted = 0x20;
    };

    /// A prop's model, as the prop constructors read it.
    struct PropModel
    {
        std::array<float, 3> Centre;    ///< Centre of the sphere around it, in its own space.
        float Radius;                   ///< The sphere's radius in metres.
        Padding<0x48 - 0x10> Unknown10; ///< Parts and materials.
        GPointer<PropPart> Parts;       ///< States, the components' first.
        Padding<0x5C - 0x4C> Unknown4C; ///< Frame metadata.
        std::int32_t TransformCount;    ///< Number of component poses allocated at USA 0x1D183D.
        Padding<4> Unknown60;           ///< Before Parents.
        GPointer<std::int32_t> Parents; ///< Each component's parent, -1 for the root (0x15A560).
        std::uint8_t StateCount;        ///< How many Parts has.
        std::uint8_t ComponentCount;    ///< How many components it is made of.
        std::uint8_t ShapeCount;        ///< Components supplying shapes at 0x1B5F60 and 0x1D18F3.
        Padding<1> Unknown6B;           ///< Last detail level.

        /// @return Whether a compact prop shows it rather than a compound one, as the unit's counts choose (0x1C73FD).
        bool IsCompact() const noexcept
        {
            return ComponentCount == 1 && Parts[0].States <= 1;
        }

        /// @return Whether the unit's own tables know props of it, which only the props of the unit's file enter.
        bool IsRegistered() const noexcept
        {
            for (std::uint32_t index = 0; index < ComponentCount; ++index)
            {
                if (Parts[index].Chain != 0 && !IsCompact())
                {
                    return true;
                }
                if (Parents[index] == -1 && (Parts[index].Flags & PropPart::Scripted) != 0)
                {
                    return true;
                }
            }
            return false;
        }
    };

    static_assert(offsetof(PropPart, Flags) == 0x5A && offsetof(PropPart, Chain) == 0xC8 && offsetof(PropPart, Next) == 0xCC && offsetof(PropPart, States) == 0xCE && sizeof(PropPart) == 0xD0);
    static_assert(offsetof(PropModel, Parts) == 0x48 && offsetof(PropModel, Parents) == 0x64 && offsetof(PropModel, ComponentCount) == 0x69);
    static_assert(offsetof(PropModel, ShapeCount) == 0x6A && sizeof(PropModel) == 0x6C);

    /// @note Both activation loops at 0x1EB4BC dispatch through these slots.
    struct PropMethods
    {
        Padding<0x48> Unknown0;                                                                  ///< Per-frame and rendering methods.
        GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<UnitProp>>)> Reset;       ///< Restores the placement.
        Padding<0x60 - 0x4C> Unknown4C;                                                          ///< Other prop methods.
        GFunction<bool(InRegister<bjit::guest::Register::ECX, GPointer<UnitProp>>)> SkipPhysics; ///< Tests for a separate physics path.
    };

    /// @note USA 0x1ED72C through 0x1ED740 read the prop's first physics body.
    struct PropCollider
    {
        Padding<0x30> Unknown0;             ///< Contact state.
        GPointer<UnitProp> Owner;           ///< Back link cleared at 0xDBBCE.
        GPointer<PhysicsAssembly> Assembly; ///< Active solver registration.
        Padding<4> Unknown38;               ///< Replacement score at 0xDC2DC.
        std::uint8_t Dynamic;               ///< Set at 0xE087B.
        Padding<0x50 - 0x3D> Unknown3D;     ///< Contact flags and trailing state.
    };

    static_assert(offsetof(PropCollider, Owner) == 0x30 && offsetof(PropCollider, Assembly) == 0x34);
    static_assert(offsetof(PropCollider, Dynamic) == 0x3C && sizeof(PropCollider) == 0x50);

    /// Common prefix of both unit pools. See docs/prop-pools.md for the US image's references.
    struct UnitProp
    {
        GPointer<PropMethods> Methods;             ///< Virtual table.
        Padding<0x8 - 0x4> Unknown4;               ///< Object state.
        std::array<std::uint32_t, 2> Key;          ///< Placement identity.
        Padding<0x70 - 0x10> Unknown10;            ///< Spatial node.
        std::array<std::array<float, 4>, 3> Basis; ///< Prop axes used for local impacts at USA 0x16C4E9.
        std::array<float, 4> Position;             ///< Origin used for the player impact direction at 0x1ED853.
        GPointer<void> Next;                       ///< World list link.
        GPointer<PropCollider> Physics;            ///< Registered physics record, if any.
        Padding<0x110 - 0xB8> UnknownB8;           ///< Object state.
        GPointer<void> Binding;                    ///< Link into a stage script.
        GPointer<PropPlacement> Placement;         ///< Resident unit transform and keys.
        GPointer<void> Model;                      ///< Resource dictionary entry.
        Padding<0x124 - 0x11C> Unknown11C;         ///< Runtime component links.
        std::uint32_t ImpactSide;                  ///< Source team propagated at 0x1B5E40 and used for a fatal impact at 0x1DFD0F.
        Padding<0x139 - 0x128> Unknown128;         ///< Physics state.
        std::uint8_t Static;                       ///< Bypasses physics registration.
        Padding<1> Unknown13A;                     ///< State.
        std::uint8_t Active;                       ///< World membership checked at 0x1CE270.

        /// @return Current prop transform, including the translation row at +0xA0.
        DrawTransform GetTransform() const noexcept
        {
            return { { Basis[0], Basis[1], Basis[2], Position } };
        }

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
        Padding<0x1A0 - 0x13C> Unknown13C; ///< Compact components.
        float Health;                      ///< Remaining durability.
        std::int32_t State;                ///< Damage state or -1 once destroyed (0x1E8C50).
        Padding<0x1D0 - 0x1A8> Unknown1A8; ///< State flags.
        /// Damages the compact prop in ESI. 0x1E8C9D subtracts the damage, ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<CompactProp>>, float)>::Resolved Damage;
        /// Changes state, optionally to destruction (EAX object, destruction flag and zero, 0x1E3DB0).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<CompactProp>>, std::uint32_t, std::uint32_t)>::Resolved Change;

        /// Makes a compact prop of a placement, its parts from Allocator::Reserve.
        ///
        /// @note (prop in EBX, placement in EDX): plain ret. Follows 0x16110, which sets Methods. Looks its model up
        ///       by key and reads it without a null check (0x1CFFD8).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<UnitProp>>, InRegister<bjit::guest::Register::EDX, GPointer<PropPlacement>>)>::Resolved Construct;
        /// The virtual table of a compact prop.
        FOUNDRY_API static GPointer<PropMethods>::Resolved Methods;
    };

    /// @note 0x1EB5B7 advances one compound object.
    struct CompoundProp
    {
        UnitProp Object; ///< Shared state.

        /// One entry of the damage table indexed at 0x1E5070.
        struct Component
        {
            float Health;        ///< Remaining durability.
            std::int32_t State;  ///< Current damage state or -1.
            Padding<4> Unknown8; ///< Physics flags.
        };

        Padding<4> Unknown13C;                         ///< Before the alternate root.
        DrawTransform Root;                            ///< Shared root selected at USA 0x16C48A.
        Padding<0x19C - 0x180> Unknown180;             ///< Component metadata.
        GPointer<const DrawTransform> Transforms;      ///< Component poses at USA 0x16C475.
        GPointer<Component> Parts;                     ///< Damage table.
        GPointer<const std::int32_t> TransformIndices; ///< Per-component transform or -1 for root at USA 0x16C466.
        Padding<0x1B8 - 0x1A8> Unknown1A8;             ///< Component metadata.
        GPointer<PhysicsGroup> Group;                  ///< Shared body chosen at 0x1D1A89, null for an independent prop.
        Padding<0x1F0 - 0x1BC> Unknown1BC;             ///< Component state.
        std::uint32_t UseRoot;                         ///< Nonzero selects Root for unmapped parts (USA 0x16C482).
        Padding<1> Unknown1F4;                         ///< Before Count.
        std::uint8_t Count;                            ///< Table length.
        std::uint8_t ShapeCount;                       ///< Upper bound on component indices at USA 0x163A17.
        Padding<0x200 - 0x1F7> Unknown1F7;             ///< Trailing flags.
        /// Damages one component of the compound prop in EAX.
        /// @note 0x1E5074 indexes the damage table by the first argument. Part, damage and flags, ret 12.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<CompoundProp>>, std::uint32_t, float, std::uint32_t)>::Resolved Damage;
        /// Changes the indexed component (EAX object, part and destruction flag, 0x1E4B80).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<CompoundProp>>, std::uint32_t, std::uint32_t)>::Resolved Change;

        /// Makes a compound prop of a placement, its parts from Allocator::Reserve.
        ///
        /// @note (prop in ESI, placement in EDX, the unit's shared bodies): ret 4. Follows 0x16120, which sets
        ///       Methods. Null for the shared bodies gives the prop its own, as 0x1D1A96 does once they run out.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<UnitProp>>, InRegister<bjit::guest::Register::EDX, GPointer<PropPlacement>>, GPointer<void>)>::Resolved Construct;
        /// The virtual table of a compound prop.
        FOUNDRY_API static GPointer<PropMethods>::Resolved Methods;
    };

    static_assert(offsetof(PropMethods, Reset) == 0x48 && offsetof(PropMethods, SkipPhysics) == 0x60);
    static_assert(offsetof(PropModel, TransformCount) == 0x5C);
    static_assert(offsetof(CompoundProp, Root) == 0x140 && offsetof(CompoundProp, Transforms) == 0x19C && offsetof(CompoundProp, TransformIndices) == 0x1A4);
    static_assert(offsetof(CompoundProp, UseRoot) == 0x1F0 && offsetof(CompoundProp, ShapeCount) == 0x1F6);
    static_assert(offsetof(UnitProp, Basis) == 0x70 && offsetof(UnitProp, Position) == 0xA0 && offsetof(UnitProp, Physics) == 0xB4);
    static_assert(offsetof(UnitProp, Placement) == 0x114 && offsetof(UnitProp, ImpactSide) == 0x124 && offsetof(UnitProp, Active) == 0x13B);
    static_assert(sizeof(CompactProp) == 0x1D0 && sizeof(CompoundProp) == 0x200);
    static_assert(offsetof(CompoundProp, Group) == 0x1B8);
    static_assert(offsetof(CompactProp, State) == 0x1A4 && offsetof(CompoundProp, Parts) == 0x1A0 && offsetof(CompoundProp, Count) == 0x1F5);
}
