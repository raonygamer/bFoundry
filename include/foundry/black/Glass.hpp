#pragma once

#include <foundry/black/DrawTexture.hpp>

namespace black
{
    /// Geometry shared by intact panes and shards. USA 0x16AD20 advances by 16 bytes per corner.
    struct GlassPane
    {
        std::array<float, 4> Normal;                 ///< Plane normal and area.
        std::array<std::array<float, 4>, 4> Corners; ///< Positions before attachment.
        std::array<std::array<float, 2>, 4> UV;      ///< Authored coordinates for plain glass.
    };

    /// A streamed unit's intact glass. USA 0x16BA39 tests the low bit first.
    struct GlassUnit
    {
        GPointer<const GlassPane> Panes;     ///< Contiguous world geometry.
        std::int16_t Count;                  ///< Number of panes in the array.
        std::uint16_t Flags;                 ///< Bit one selects authored UVs at USA 0x16B9DE.
        GPointer<const std::uint8_t> Intact; ///< One bit per pane, cleared on destruction.
    };

    /// Unit groups sharing one surface at USA 0x16B990.
    struct GlassMaterial
    {
        GPointer<const DrawTexture> Texture;             ///< Null ends the list.
        std::array<GPointer<const GlassUnit>, 12> Units; ///< Visible streamed units.
        std::uint8_t Count;                              ///< Number of unit pointers.
        foundry::Padding<3> Unknown35;                   ///< End of group.
    };

    /// One simulated fragment. USA 0x16917C compacts these in strides of 0x110.
    struct GlassShard
    {
        GlassPane Shape;                          ///< Triangle or quad in local coordinates.
        std::array<float, 16> Transform;          ///< Local to world matrix at USA 0x16B562.
        foundry::Padding<0x10C - 0xB0> UnknownB0; ///< Physics, material and lifetime.
        std::uint8_t Corners;                     ///< Three or four at USA 0x16B551.
        std::uint8_t Reflective;                  ///< Surface selection at USA 0x16B528.
        foundry::Padding<2> Unknown10E;           ///< End of shard.
    };

    /// USA 0x157720 chains another page after 32 pointers.
    struct GlassPage
    {
        std::uint8_t Count;                                ///< Active prefix.
        foundry::Padding<3> Unknown1;                      ///< Pointer alignment.
        std::array<GPointer<const GlassShard>, 32> Shards; ///< Simulation slots.
        GPointer<const GlassPage> Next;                    ///< Next page for the same material.
    };

    /// Breakable glass at SceneEffects + 0x53EA0. USA 0x169121 rebuilds the material lists each tick.
    struct Glass
    {
        foundry::Padding<0x11164> Unknown0;                   ///< Simulation and collision state.
        std::array<GlassPage, 8> Pages;                       ///< Shared storage for all shard lists.
        std::array<GPointer<const DrawTexture>, 12> Textures; ///< Shard materials, terminated by null.
        std::array<GPointer<const GlassPage>, 12> Heads;      ///< First page per material at USA 0x1576E3.
        std::array<GlassMaterial, 8> Materials;               ///< Intact glass by surface.

        /// USA 0x178C8E passes the glass system in EAX. Tail call to 0x16F920, no stack arguments.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const Glass>>)>::Resolved Draw;
    };

    static_assert(sizeof(GlassPane) == 0x70 && offsetof(GlassPane, UV) == 0x50);
    static_assert(sizeof(GlassUnit) == 12 && offsetof(GlassUnit, Intact) == 8);
    static_assert(sizeof(GlassMaterial) == 0x38 && offsetof(GlassMaterial, Count) == 0x34);
    static_assert(sizeof(GlassShard) == 0x110 && offsetof(GlassShard, Corners) == 0x10C);
    static_assert(sizeof(GlassPage) == 0x88 && offsetof(GlassPage, Next) == 0x84);
    static_assert(offsetof(Glass, Textures) == 0x115A4 && offsetof(Glass, Heads) == 0x115D4 && offsetof(Glass, Materials) == 0x11604);
}
