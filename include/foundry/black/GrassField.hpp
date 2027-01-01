#pragma once

#include <foundry/black/DrawMesh.hpp>

namespace black
{
    /// One group of ground-cover placements in the unit geometry arena.
    /// @note USA 0x1607C0 reads the centre, 0x15E038 reads the offsets and 0x1608BC reads their count.
    struct GrassPatch
    {
        std::array<float, 3> Center;           ///< World-space origin.
        Padding<4> UnknownC;                   ///< Unused fourth lane.
        GPointer<const std::uint32_t> Samples; ///< XYZ offset bytes followed by brightness.
        std::int32_t Count;                    ///< Number of placements.
    };

    static_assert(offsetof(GrassPatch, Samples) == 0x10 && offsetof(GrassPatch, Count) == 0x14);

    /// The culling output populated by USA 0x16091E through 0x160940.
    struct VisibleGrass
    {
        GPointer<const GPointer<const GrassPatch>> Patch; ///< Slot in the unit's patch table.
        float Distance;                                   ///< Descending key at USA 0x156F58.
        float Coverage;                                   ///< Continuous detail level before truncation.
        std::uint8_t Count;                               ///< Number of visible placements.
        Padding<3> UnknownD;                              ///< Visibility flags and alignment.
    };

    static_assert(sizeof(VisibleGrass) == 16 && offsetof(VisibleGrass, Count) == 12);

    /// Unit-local ground cover, including the rubble patches in Veblensk.
    /// @note USA 0x176545 supplies unit grass + 0x10 in EBX at 0x17657B.
    ///       0x173948 binds the mesh and 0x173AD9 indexes the strip lengths by detail level.
    struct GrassField
    {
        std::array<float, 4> Bend;                ///< Displacement of the flexible ends of the mesh.
        std::array<float, 4> Wind;                ///< Horizontal direction advanced from world time.
        Padding<8> Unknown20;                     ///< Before the visible list.
        std::array<VisibleGrass, 64> Visible;     ///< At most 63 entries from 0x160919.
        std::uint32_t VisibleCount;               ///< Entries to consume before returning.
        float Radius;                             ///< Placement scale at USA 0x173A4C.
        Padding<8> Unknown430;                    ///< Visibility parameters.
        GPointer<const DrawMesh> Definition;      ///< Reusable strip geometry.
        GPointer<const SurfaceMaterial> Material; ///< Base texture selected at 0x173963.
        Padding<4> Unknown440;                    ///< Draw resources.
        std::uint32_t Levels;                     ///< Prefix count read from a word at USA 0x15E166.
        Padding<16> Unknown448;                   ///< Reserved fields.
        GPointer<const std::uint16_t> Lengths;    ///< Index count per prefix.
        Padding<4> Unknown45C;                    ///< End of draw data.

        /// Submit the visible patches. EBX at USA 0x173910, plain return at 0x173B21.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<GrassField>>)>::Resolved Submit;
        /// Offset and scale of sample brightness at USA 0x15E11F and 0x15E053.
        FOUNDRY_API static GPointer<const std::array<float, 2>>::Resolved Brightness;
    };

    static_assert(offsetof(GrassField, Visible) == 0x28 && offsetof(GrassField, VisibleCount) == 0x428 && offsetof(GrassField, Radius) == 0x42C);
    static_assert(offsetof(GrassField, Definition) == 0x438 && offsetof(GrassField, Material) == 0x43C && offsetof(GrassField, Levels) == 0x444 && offsetof(GrassField, Lengths) == 0x458 && sizeof(GrassField) == 0x460);

    /// Ground-cover stream at USA 0x289D94, loaded for program 0x2A99C0 at 0x17862E.
    struct GrassVertex
    {
        std::array<float, 3> Position; ///< Local position.
        std::uint32_t Placement;       ///< First short selects the packed offset.
        std::uint32_t Color;           ///< BGRA tint and anchor weight.
        std::array<float, 2> UV;       ///< Texture coordinates.
        Padding<4> Unknown1C;          ///< Trailing word.
    };

    static_assert(sizeof(GrassVertex) == 32 && offsetof(GrassVertex, Placement) == 12 && offsetof(GrassVertex, Color) == 16 && offsetof(GrassVertex, UV) == 20);
}
