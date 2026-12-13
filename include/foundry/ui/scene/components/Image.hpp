#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

#include <cstdint>

namespace foundry::ui::scene
{
    class NodeTree;
    class Painter;

    // An image in its node's slot: part of a texture the game has made, or one of the
    // prompts' artwork's images. Its node fits its Natural size.
    struct FOUNDRY_API Image
    {
        enum class Source : std::uint8_t
        {
            // ID is the title-memory address of the texture's Direct3D header; UV its part.
            Texture,
            // ID is the prompts' artwork's image, 1 plus its index (PromptAtlas), its ink
            // centred in the box it is drawn in.
            Prompt
        };

        enum class Scaling : std::uint8_t
        {
            // Over the whole slot, its shape the slot's.
            Stretch,
            // As large as fits in the slot, its shape its Natural size's, placed by Align.
            Contain,
            // Over the whole slot, its shape its Natural size's, cut to the slot around
            // Align: a texture only, a prompt being contained.
            Cover
        };

        Source Kind = Source::Texture;
        std::uint32_t ID = 0;
        Rect UV = { 0.f, 0.f, 1.f, 1.f };
        // Its size, in its node's units, and its shape where it is not stretched.
        Point Natural = {};
        Scaling Fit = Scaling::Stretch;
        Point Align = { 0.5f, 0.5f };
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };

        Point ContentSize(const NodeTree& tree) const;
        void Draw(Painter& painter, Point size) const;
    };
}
