#pragma once

#include <foundry/game/CodeSite.hpp>

#include <cstdint>

/// Where the interface hooks the game's 2D drawing (USA default.xbe), whose functions and batch are
/// black::Draw2D's and black::Batch2D's.
namespace foundry::interface::draw2d
{
    /// Submission of the game's 2D batch.
    ///
    /// @note The batch's draw (0x2AC00), which applies the textures (black::Draw2D::ApplyMaterial) before it
    ///       draws: call ApplyMaterial; mov eax, [esp+0x10].
    inline constexpr game::CodeSite BatchDraw = { 0x0002AC00, "E8 EB F2 FF FF 8B 44 24 10 8B 4C 24 0C" };
    /// Stage binding comparison inside ApplyMaterial.
    ///
    /// @note black::Draw2D::ApplyMaterial binding each stage's texture where it differs from what it last bound:
    ///       mov eax, [esi*4+Material]; cmp [esi*4+AppliedTextures], eax.
    inline constexpr game::CodeSite ApplyTextures = { 0x00029FB0, "8B 04 B5 ? ? ? ? 39 04 B5 ? ? ? ? 74 0E 50 56 89 04 B5" };

}
