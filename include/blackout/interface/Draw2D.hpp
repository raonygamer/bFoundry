#pragma once

#include <blackout/game/Address.hpp>
#include <blackout/game/CodeSite.hpp>

#include <cstdint>

// The game's 2D drawing (USA default.xbe), beyond the functions the symbols name: the batch
// it queues rectangles in and the material they are drawn with.
namespace blackout::interface::draw2d
{
    // void (): draws what the batch holds, where its material is about to change.
    inline constexpr game::CodeSite FlushBatch = { 0x000D4C50, "F6 05 ? ? ? ? 10 75 15 56 57 B9 08 00 00 00 BE" };
    // void (): sets the 2D drawing's texture from Material.
    inline constexpr game::CodeSite ApplyMaterial = { 0x00029EF0, "51 A1 ? ? ? ? 53 55 33 DB 3B C3 56 57" };
    // void (rectangle), as an item of a HUD's list: a solid rectangle, {x, y, width, height}
    // then its colour, four floats; the title's fade draws one over the whole screen.
    inline constexpr game::CodeSite SolidRectangle = { 0x000D71A0, "55 8B EC 83 EC 18 8B 45 08 8B 08 F3 0F 10 40 08 F3 0F 58 00" };
    // The texture the batch draws with, 0 for none.
    inline constexpr game::Address Material = { 0x0056EF30 };
    // The material Apply last set.
    inline constexpr game::Address AppliedMaterial = { 0x002F36EC };
    // The vertices the batch holds, 0 while it holds none.
    inline constexpr game::Address VertexCount = { 0x002F3710 };
    // The batch's vertices, BatchCapacity of them, as BatchVertex lays them out.
    inline constexpr game::Address BatchVertices = { 0x00563120 };
    inline constexpr std::uint32_t BatchCapacity = 256;
    // How the batch's vertices make triangles: BatchQuads or BatchStrip.
    inline constexpr game::Address BatchPrimitive = { 0x002F3640 };
    inline constexpr std::uint32_t BatchQuads = 1;
    inline constexpr std::uint32_t BatchStrip = 3;

    struct BatchVertex
    {
        float X, Y, U, V;
        std::uint32_t Colour;
        std::uint32_t Reserved;
    };

    static_assert(sizeof(BatchVertex) == 24);
    // The font the game's 2D text draws in, which it sets at 0xC0400.
    inline constexpr game::Address TextFont = { 0x002F433C };
}
