#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/NodeBlueprint.hpp>

#include <cstdint>
#include <string>

namespace foundry::ui::scene
{
    /// Builds a fitted footer prompt with device artwork beside a caption such as SELECT or CONFIRM.
    ///
    /// The glyph sits in a centred slot and the caption aligns its capital band to the glyph. Pages can stack
    /// prompts and refresh the Text on the label child from a game string.
    struct FOUNDRY_API ButtonPromptBlueprint final : NodeBlueprint
    {
        /// Controller artwork index in ButtonGlyph order.
        std::int32_t Button = 0;
        std::string Key;   ///< Keyboard artwork name for the same action.
        std::string Label; ///< Initial text of the label child.
        float Size = 15.f; ///< Label font size in local units.
        /// Colour of the caption.
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };
        /// Glyph colour, white by default as in the menu footers.
        Colour GlyphTint = { 1.f, 1.f, 1.f, 1.f };
        /// Natural icon dimensions in the footer's local units.
        Point Glyph = { 20.f, 20.f };
        float Slot = 20.f; ///< Width reserved for the centred glyph before the gap.
        /// Between the slot and the label.
        float Gap = 4.f;

        /// Makes a vertical navigation prompt.
        ///
        /// @param label Caption displayed beside the glyph.
        /// @return Prompt with pad up/down or keyboard up/down artwork.
        static ButtonPromptBlueprint Select(std::string label);
        /// Makes an acceptance prompt.
        ///
        /// @param label Caption displayed beside the glyph.
        /// @return Prompt with the confirmation button or Enter.
        static ButtonPromptBlueprint Confirm(std::string label);
        /// Makes a return prompt.
        ///
        /// @param label Caption displayed beside the glyph.
        /// @return Prompt with the back button or Escape.
        static ButtonPromptBlueprint Back(std::string label);

        /// Adds a fitted horizontal stack with a glyph and a label centred on its capitals.
        ///
        /// @param tree Tree receiving the prompt.
        /// @param parent Node to append the prompt to.
        /// @return Root of the new prompt.
        NodeID Construct(NodeTree& tree, NodeID parent) const override;
    };
}
