#pragma once

#include <blackout/game/Address.hpp>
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
    // The texture of each stage the 2D drawing asks for, 0 for none, bound when it next
    // draws; the first is the batch's.
    inline constexpr game::Address Material = { 0x0056EF30 };
    // The texture of each stage applyMaterial last bound. Where Material holds the same, the
    // stage keeps what D3DDevice_SetTexture bound since, which other drawing calls directly.
    inline constexpr game::Address AppliedTextures = { 0x002B29B8 };
    // The material applyMaterial last set.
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
