#pragma once

#include <foundry/black/DrawMesh.hpp>

namespace black
{
    struct Character;

    /// Relocated model fields read by the two loops at USA 0x1736BF and 0x173804.
    struct CasingModel
    {
        /// Signed byte displacements from the model's tables.
        struct Offsets
        {
            std::int16_t Material;   ///< Surface description.
            std::int16_t Parameters; ///< Per-strip data.
        };

        Padding<0x1C> Unknown0;               ///< Resource header.
        GPointer<const DrawMesh> Mesh;        ///< First mesh of the model.
        GPointer<const Offsets> Selection;    ///< Material for the first mesh.
        Padding<0x14> Unknown24;              ///< Other mesh tables.
        GPointer<const std::byte> Materials;  ///< Base for the material offset.
        Padding<4> Unknown3C;                 ///< Other attributes.
        GPointer<const std::byte> Parameters; ///< Base for the parameter offset.
    };

    static_assert(offsetof(CasingModel, Mesh) == 0x1C && offsetof(CasingModel, Selection) == 0x20);
    static_assert(offsetof(CasingModel, Materials) == 0x38 && offsetof(CasingModel, Parameters) == 0x40);

    /// Live ejections followed by four groups of settled cartridges at USA 0x173650.
    struct CasingList
    {
        /// One of fourteen animated slots, starting at list + 0x30.
        struct Moving
        {
            std::uint32_t Active;            ///< Zero for a free slot.
            Padding<0xC> Unknown4;           ///< Simulation state.
            DrawTransform Pose;              ///< Local to Owner until released.
            Padding<0x24> Unknown50;         ///< Motion and lifetime.
            GPointer<const Character> Owner; ///< Optional parent at USA 0x1736F8.
            std::uint8_t Model;              ///< Index into Models.
            Padding<7> Unknown79;            ///< Remaining flags.
        };

        /// One stationary mesh with a rotation around the vertical axis.
        struct Placement
        {
            std::array<float, 4> Position; ///< World coordinates.
            float Angle;                   ///< Yaw in degrees at USA 0x173824.
            Padding<0xC> Unknown14;        ///< Unused lanes.
        };

        /// Three independent placement arrays. USA 0x17388E advances the model by two.
        struct Group
        {
            std::uint32_t Active;                           ///< Nonzero for a resident group.
            std::uint8_t Visible;                           ///< Set by the simulation.
            Padding<0xB> Unknown5;                          ///< Before the placements.
            std::array<std::array<Placement, 32>, 3> Items; ///< Models one, three and five.
            std::array<std::uint8_t, 3> Counts;             ///< Active prefix of each array.
            Padding<0xD> UnknownC13;                        ///< Remaining group state.
        };

        Padding<0x30> Unknown0;                            ///< Pool state.
        std::array<Moving, 14> Slots;                      ///< In flight.
        std::array<Group, 4> Groups;                       ///< At rest.
        std::array<GPointer<const CasingModel>, 6> Models; ///< Relocated mesh definitions.
        /// USA 0x1EEAA5 and 0x173906 push the pool, ret 4 at 0x1738DE.
        FOUNDRY_API static GFunction<void(GPointer<const CasingList>)>::Resolved Draw;
    };

    static_assert(offsetof(CasingList::Moving, Pose) == 0x10 && offsetof(CasingList::Moving, Owner) == 0x74 && offsetof(CasingList::Moving, Model) == 0x78);
    static_assert(sizeof(CasingList::Moving) == 0x80 && sizeof(CasingList::Placement) == 0x20 && sizeof(CasingList::Group) == 0xC20);
    static_assert(offsetof(CasingList::Group, Counts) == 0xC10 && offsetof(CasingList, Groups) == 0x730 && offsetof(CasingList, Models) == 0x37B0);
}
