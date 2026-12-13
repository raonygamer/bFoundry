#include <foundry/ui/scene/blueprints/ButtonPromptBlueprint.hpp>

#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/ButtonGlyph.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <utility>

namespace foundry::ui::scene
{
    namespace
    {
        /// Console index for confirmation artwork.
        constexpr std::int32_t ConfirmButton = 0;
        constexpr std::int32_t BackButton = 1; ///< Console index for return artwork.
        constexpr std::int32_t PadUp = 8;      ///< Console up direction represented by a combined up/down icon.

        /// Pairs controller and keyboard artwork with a caption.
        ///
        /// @param button Controller button index.
        /// @param key Keyboard artwork name.
        /// @param label Prompt caption.
        /// @return A footer prompt ready for construction.
        ButtonPromptBlueprint Prompt(std::int32_t button, std::string key, std::string label)
        {
            ButtonPromptBlueprint made;
            made.Button = button;
            made.Key = std::move(key);
            made.Label = std::move(label);
            return made;
        }
    }

    ButtonPromptBlueprint ButtonPromptBlueprint::Select(std::string label)
    {
        return Prompt(PadUp, "K:UP+DOWN", std::move(label));
    }

    ButtonPromptBlueprint ButtonPromptBlueprint::Confirm(std::string label)
    {
        return Prompt(ConfirmButton, "K:ENTER", std::move(label));
    }

    ButtonPromptBlueprint ButtonPromptBlueprint::Back(std::string label)
    {
        return Prompt(BackButton, "K:ESCAPE", std::move(label));
    }

    NodeID ButtonPromptBlueprint::Construct(NodeTree& tree, NodeID parent) const
    {
        const NodeID made = tree.Create(parent, "prompt");
        Layout& layout = tree.EditLayout(made);
        layout.Width = Length::Fit();
        layout.Height = Length::Fit();
        tree.Add<Stack>(made, Stack{ .Direction = Stack::Axis::Horizontal });

        const NodeID glyph = tree.Create(made, "glyph");
        Layout& glyphLayout = tree.EditLayout(glyph);
        glyphLayout.Width = Length::Fixed(Slot);
        glyphLayout.Height = Length::Fit();
        glyphLayout.Align = { 0.f, 0.5f };
        tree.Add<ButtonGlyph>(glyph, ButtonGlyph{ .Button = Button, .Key = Key, .Natural = Glyph, .Tint = GlyphTint });

        const NodeID label = tree.Create(made, "label");
        Layout& labelLayout = tree.EditLayout(label);
        labelLayout.Width = Length::Fit();
        labelLayout.Height = Length::Fit();
        labelLayout.Margin.Left = Gap;
        labelLayout.Align = { 0.f, 0.5f };
        tree.Add<Text>(label, Text{ .Value = Label, .Size = Size, .Tint = Tint, .Capitals = true });
        return made;
    }
}
