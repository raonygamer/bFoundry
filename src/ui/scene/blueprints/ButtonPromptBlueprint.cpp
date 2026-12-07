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
        // By the console's controller's order.
        constexpr std::int32_t ConfirmButton = 0;
        constexpr std::int32_t BackButton = 1;
        constexpr std::int32_t PadUp = 8;

        ButtonPromptBlueprint prompt(std::int32_t button, std::string key, std::string label)
        {
            ButtonPromptBlueprint made;
            made.Button = button;
            made.Key = std::move(key);
            made.Label = std::move(label);
            return made;
        }
    }

    ButtonPromptBlueprint ButtonPromptBlueprint::select(std::string label)
    {
        return prompt(PadUp, "K:UP+DOWN", std::move(label));
    }

    ButtonPromptBlueprint ButtonPromptBlueprint::confirm(std::string label)
    {
        return prompt(ConfirmButton, "K:ENTER", std::move(label));
    }

    ButtonPromptBlueprint ButtonPromptBlueprint::back(std::string label)
    {
        return prompt(BackButton, "K:ESCAPE", std::move(label));
    }

    NodeID ButtonPromptBlueprint::construct(NodeTree& tree, NodeID parent) const
    {
        const NodeID made = tree.create(parent, "prompt");
        Layout& layout = tree.editLayout(made);
        layout.Width = Length::fit();
        layout.Height = Length::fit();
        tree.add<Stack>(made, Stack{ .Direction = Stack::Axis::Horizontal });

        const NodeID glyph = tree.create(made, "glyph");
        Layout& glyphLayout = tree.editLayout(glyph);
        glyphLayout.Width = Length::fixed(Slot);
        glyphLayout.Height = Length::fit();
        glyphLayout.Align = { 0.f, 0.5f };
        tree.add<ButtonGlyph>(glyph, ButtonGlyph{ .Button = Button, .Key = Key, .Natural = Glyph, .Tint = GlyphTint });

        const NodeID label = tree.create(made, "label");
        Layout& labelLayout = tree.editLayout(label);
        labelLayout.Width = Length::fit();
        labelLayout.Height = Length::fit();
        labelLayout.Margin.Left = Gap;
        labelLayout.Align = { 0.f, 0.5f };
        tree.add<Text>(label, Text{ .Value = Label, .Size = Size, .Tint = Tint, .Capitals = true });
        return made;
    }
}
