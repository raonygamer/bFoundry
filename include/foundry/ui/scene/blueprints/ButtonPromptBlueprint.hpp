#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/NodeBlueprint.hpp>

#include <cstdint>
#include <string>

namespace foundry::ui::scene
{
    // A footer's prompt: a button's glyph as the device in use shows it, then what the button
    // does, as "SELECT" or "CONFIRM". Its node fits them, side by side, the glyph centred in
    // its slot and the label beside it, its capitals centred on the glyph (Text::Capitals); a page lines prompts up in a
    // stack. Its label is its "label" child's Text, which the page may set again, as from a
    // game string.
    struct FOUNDRY_API ButtonPromptBlueprint final : NodeBlueprint
    {
        // As ButtonGlyph has them.
        std::int32_t Button = 0;
        std::string Key;
        std::string Label;
        float Size = 15.f;
        // The label's; the glyph's, white as the footers draw it.
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };
        Colour GlyphTint = { 1.f, 1.f, 1.f, 1.f };
        // The glyph's size, and the slot it is centred in, which the label follows: as the
        // front end's footers had them, 20, 4 before the label.
        Point Glyph = { 20.f, 20.f };
        float Slot = 20.f;
        // Between the slot and the label.
        float Gap = 4.f;

        // The pad's up and down, or the keyboard's.
        static ButtonPromptBlueprint select(std::string label);
        // Confirm's button, or ENTER.
        static ButtonPromptBlueprint confirm(std::string label);
        // Back's button, or ESCAPE.
        static ButtonPromptBlueprint back(std::string label);

        NodeID construct(NodeTree& tree, NodeID parent) const override;
    };
}
