#pragma once
#include "textures/usage/DiscLayouts.hpp"
#include <cstddef>
#include <cstdint>

// The static geometry of a unit on the US disc, as docs/research/level-geometry.md of the host records it
// (default.xbe SHA1 c5bfed25449c8212d7a976f15246e87ead57713f).
namespace preview::layouts
{
    using textures::layouts::UnitHeader;
    using textures::layouts::Zone;
    using textures::layouts::ZoneBatch;

    // at ZoneBatch::Vertices; Data and Draws are relative to it
    struct VertexBatch
    {
        std::uint32_t Common, Data, Lock;
        std::uint32_t Draws, DrawCount; // DrawCount of DrawRecord
        std::uint32_t Stride, Unknown18;
    };

    struct DrawRecord
    {
        float Maximum[3];
        std::uint32_t Unknown0C;
        float Minimum[3];
        std::uint32_t Unknown1C;
        std::uint32_t Primitive; // D3DPRIMITIVETYPE, 6 a triangle strip
        std::uint16_t IndexCount, Unknown26;
        std::uint32_t Indices; // 16-bit, relative to the record
        std::uint32_t Unknown2C;
    };

    // The material classes this preview draws, by the first byte of a material; the second holds its flags.
    namespace material
    {
        inline constexpr std::uint8_t Plain = 0, Lit = 1, PlainBlended = 2, Detail = 12, Decal = 15, LitReflective = 8;
        inline constexpr std::uint8_t CutOut = 0x20, Blended = 0x0E;
    }

    static_assert(sizeof(VertexBatch) == sizeof(ZoneBatch::Vertices));
    static_assert(sizeof(DrawRecord) == 0x30 && offsetof(DrawRecord, Indices) == 0x28);
}
