#pragma once

#include <blackout/game/CodeSite.hpp>

#include <cstdint>

// The game's 2D drawing (USA default.xbe), beyond its functions in namespace black: the batch
// it queues rectangles in and the material they are drawn with.
namespace blackout::interface::draw2d
{
    // The batch's draw (0x2AC00), which applies the textures (black::Draw2D::applyMaterial)
    // before it draws: call applyMaterial; mov eax, [esp+0x10].
    inline constexpr game::CodeSite BatchDraw = { 0x0002AC00, "E8 EB F2 FF FF 8B 44 24 10 8B 4C 24 0C" };
    // black::Draw2D::applyMaterial binding each stage's texture where it differs from what
    // it last bound: mov eax, [esi*4+Material]; cmp [esi*4+AppliedTextures], eax.
    inline constexpr game::CodeSite ApplyTextures = { 0x00029FB0, "8B 04 B5 30 EF 56 00 39 04 B5 B8 29 2B 00" };
    // How black::Batch2D::primitive makes triangles of the batch's vertices.
    // black::Batch2D::vertices holds this many.
    inline constexpr std::uint32_t BatchCapacity = 256;
    inline constexpr std::uint32_t BatchQuads = 1;
    inline constexpr std::uint32_t BatchStrip = 3;

    struct BatchVertex
    {
        float X, Y, U, V;
        std::uint32_t Colour;
        std::uint32_t Reserved;
    };

    static_assert(sizeof(BatchVertex) == 24);
}
