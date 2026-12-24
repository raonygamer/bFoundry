#include <foundry/ui/controls/InputView.hpp>

#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/options/GameOptions.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/Navigation.hpp>
#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/blueprints/ButtonPromptBlueprint.hpp>
#include <foundry/ui/scene/components/ButtonGlyph.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <algorithm>
#include <format>
#include <utility>

namespace foundry::ui::controls
{
    namespace
    {
        using namespace scene;
        using options::OptionCaption;
        using screens::Shaded;
        using screens::ShadedFromARGB;

        constexpr Colour Muted = ShadedFromARGB(0xFF8EAC99);     ///< Secondary captions.
        constexpr Colour Accent = ShadedFromARGB(0xFFFFD574);    ///< Active control or question.
        constexpr Colour Highlight = ShadedFromARGB(0xD0426354); ///< Focus bar.
        constexpr Colour Panel = ShadedFromARGB(0xAD07130F);     ///< Table background.
        constexpr float RowSize = 14.f;                          ///< Action and assignment lettering.
        constexpr float SmallSize = 12.f;                        ///< Legend and header lettering.

        /// @param tree Owning screen.
        /// @param parent Container.
        /// @param name Node name for inspection.
        /// @param size Menu font size.
        /// @param align Horizontal pivot.
        /// @return Text component's node.
        NodeID Label(NodeTree& tree, NodeID parent, std::string_view name, float size, float align)
        {
            const auto node = tree.Create(parent, name);
            tree.Add<Text>(node, Text{ .Size = size, .Tint = Shaded, .Align = { align, .5f }, .Font = GetMenuFont().GetAddress(), .Capitals = true });
            return node;
        }
    }

    InputView::InputView(NodeTree& nodes) :
        tree(nodes)
    {
        const auto root = tree.GetRoot();
        *tree.Edit<CanvasScaler>(root) = { .Reference = screens::Stage, .FollowsUIScale = false };
        tree.Add<Fill>(tree.Create(root, "shade"), Fill{ .Tint = ShadedFromARGB(0xAE091210) });
        const auto content = tree.Create(root, "controls");
        auto& box = tree.EditLayout(content);
        box.Maximum.X = 990.f;
        box.Align.X = .5f;
        box.Padding = { 30.f, 16.f, 30.f, 14.f };
        tree.Add<Stack>(content, Stack{});
        const auto strip = [&](std::string_view name, float height)
        {
            const auto node = tree.Create(content, name);
            tree.EditLayout(node).Height = Length::Fixed(height);
            tree.Add<Stack>(node, Stack{ .Direction = Stack::Axis::Horizontal });
            return node;
        };
        const auto bar = strip("navigation", 54.f);
        title = Label(tree, bar, "title", 34.f, 0.f);
        tree.Edit<Text>(title)->Font = GetBigFont().GetAddress();
        tree.EditLayout(title).Width.Value = 1.5f;
        const auto buttons = tree.Create(bar, "sections");
        tree.EditLayout(buttons).Width.Value = 5.6f;
        tree.Add<Stack>(buttons, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = 4.f });
        const auto bumper = [&](int index, std::string key)
        {
            const auto node = tree.Create(buttons, "bumper");
            tree.EditLayout(node).Width = Length::Fixed(23.f);
            tree.Add<ButtonGlyph>(node, ButtonGlyph{ .Button = index, .Key = std::move(key), .Natural = { 23.f, 23.f }, .Tint = Shaded });
            return node;
        };
        bumpers[0] = bumper(5, "K:Q");
        for (auto& tab : tabs)
            tab = Label(tree, buttons, "section", 13.f, .5f);
        tree.EditLayout(tabs[1]).Width.Value = 1.25f;
        bumpers[1] = bumper(4, "K:E");
        position = Label(tree, bar, "position", SmallSize, 1.f);
        tree.Edit<Text>(position)->Tint = Muted;
        const auto table = tree.Create(content, "actions");
        tree.Add<Stack>(table, Stack{ .Spacing = 1.f });
        heading = BuildLine(table);
        tree.Add<Fill>(heading.Row, Fill{ .Tint = ShadedFromARGB(0xDF0A1710) });
        for (auto& line : lines)
        {
            line = BuildLine(table);
            tree.Add<Fill>(line.Row, Fill{ .Tint = Panel });
            for (const auto node : line.Slots)
                tree.Add<Fill>(node, Fill{});
        }
        hint = Label(tree, strip("info", 32.f), "hint", SmallSize, 0.f);
        const auto footer = strip("commands", 31.f);
        for (auto& node : prompts)
        {
            ButtonPromptBlueprint design;
            design.Tint = Shaded;
            design.Size = SmallSize;
            node = design.Construct(tree, footer);
            tree.EditLayout(node).Align.Y = .5f;
            tree.Edit<Text>(tree.Find(node, "label"))->Font = GetMenuFont().GetAddress();
        }
    }

    InputView::Line InputView::BuildLine(NodeID parent)
    {
        Line line;
        line.Row = tree.Create(parent, "line");
        tree.Add<Stack>(line.Row, Stack{ .Direction = Stack::Axis::Horizontal });
        line.Label = Label(tree, line.Row, "caption", RowSize, 0.f);
        tree.EditLayout(line.Label).Width = Length::Fraction(.43f);
        tree.EditLayout(line.Label).Margin.Left = 12.f;
        for (std::size_t i = 0; i < line.Slots.size(); ++i)
        {
            line.Slots[i] = tree.Create(line.Row, "slot");
            line.Values[i] = Label(tree, line.Slots[i], "binding", RowSize, .5f);
            tree.EditLayout(line.Values[i]).Margin = { 6.f, 0.f, 6.f, 0.f };
        }
        return line;
    }

    void InputView::Show(const InputPage& page)
    {
        constexpr std::array Names = { "foundry-input/keyboard", "foundry-input/controller", "foundry-input/touchpad", "foundry-input/settings" };
        tree.Edit<Text>(title)->Value = OptionCaption("foundry-input/control_setup");
        for (std::size_t i = 0; i < tabs.size(); ++i)
        {
            auto& text = *tree.Edit<Text>(tabs[i]);
            text.Value = OptionCaption(Names[i]);
            text.Tint = static_cast<unsigned>(page.Tab) == i ? Accent : Muted;
        }
        tree.Edit<Text>(position)->Value = page.Count ? std::format("{:02} / {:02}", page.Selected + 1, page.Count) : "";
        const auto set = [&](NodeID node, const std::string& value, Colour tint)
        {
            auto& text = *tree.Edit<Text>(node);
            text.Value = value;
            text.Tint = tint;
        };
        const auto split = [&](const Line& line, bool alternate)
        {
            tree.EditLayout(line.Slots[1]).Width = alternate ? Length::Fill() : Length::Fixed(0.f);
            tree.EditTransform(line.Slots[1]).Visible = alternate;
        };
        set(heading.Label, page.Heading, Muted);
        set(heading.Values[0], page.Value, Muted);
        set(heading.Values[1], page.Split ? OptionCaption("foundry-input/alternate") : "", Muted);
        split(heading, page.Split);
        first = std::min(page.Count, page.First);
        visible = std::min(lines.size(), page.Count - first);
        for (std::size_t i = 0; i < lines.size(); ++i)
        {
            const auto& line = lines[i];
            tree.EditTransform(line.Row).Visible = i < visible;
            if (i >= visible)
                continue;
            const auto& row = page.Rows[i];
            const bool active = i + first == page.Selected;
            tree.Edit<Fill>(line.Row)->Tint = active ? Highlight : Panel;
            split(line, row.TwoSlots);
            set(line.Label, row.Label, row.Enabled ? Shaded : Muted);
            for (std::size_t slot = 0; slot < line.Values.size(); ++slot)
            {
                const bool focus = active && row.Enabled && slot == (row.TwoSlots && page.Alternate ? 1 : 0);
                const auto& value = slot ? row.Alternate : row.Primary;
                tree.Edit<Fill>(line.Slots[slot])->Tint = focus ? ShadedFromARGB(0x8D101A11) : ShadedFromARGB(0);
                const auto shown = focus && row.Adjustable ? "<   " + value + "   >" : value;
                const auto ink = !row.Enabled || value == "-" ? Muted : Shaded;
                set(line.Values[slot], shown, focus ? Accent : ink);
            }
        }
        set(hint, page.Hint, page.Alert ? Accent : Muted);
        changed = true;
    }

    void InputView::Prompt(std::size_t index, std::string key, int button, std::string label)
    {
        const auto node = prompts.at(index);
        tree.EditTransform(node).Visible = !label.empty();
        auto& layout = tree.EditLayout(node);
        layout.Width = label.empty() ? Length::Fixed(0.f) : Length::Fit();
        layout.Margin.Right = label.empty() ? 0.f : 19.f;
        auto& glyph = *tree.Edit<ButtonGlyph>(tree.Find(node, "glyph"));
        glyph.Button = button;
        glyph.Key = std::move(key);
        tree.Edit<Text>(tree.Find(node, "label"))->Value = std::move(label);
    }

    void InputView::FitText(NodeID node, float size)
    {
        const auto* metrics = tree.GetSurface().Text;
        const auto space = tree.Slot(node).Width;
        if (!metrics || space <= 0.f)
            return;
        auto& text = *tree.Edit<Text>(node);
        const auto length = metrics->Width(text.Value, size, text.Font);
        text.Size = length > space ? size * space / length : size;
    }

    void InputView::Fit()
    {
        const float span = tree.Slot(heading.Row).Width;
        if (span <= 0.f || !tree.GetSurface().Text || (!changed && width == span))
            return;
        width = span;
        changed = false;
        FitText(title, 34.f);
        FitText(hint, SmallSize);
        for (const auto tab : tabs)
            FitText(tab, 13.f);
        const auto fit = [&](const Line& line, float size)
        {
            FitText(line.Label, size);
            for (const auto node : line.Values)
                FitText(node, size);
        };
        fit(heading, SmallSize);
        for (std::size_t i = 0; i < visible; ++i)
            fit(lines[i], RowSize);
    }

    InputTarget InputView::TargetAt(Point point, std::size_t& index) const
    {
        constexpr std::array Commands = { InputTarget::Back, InputTarget::Select, InputTarget::Clear, InputTarget::Reset };
        for (std::size_t i = 0; i < prompts.size(); ++i)
            if (HitTest(tree, prompts[i], point))
                return Commands[i];
        for (std::size_t i = 0; i < tabs.size(); ++i)
            if (HitTest(tree, tabs[i], point))
            {
                index = i;
                return InputTarget::Tab;
            }
        for (std::size_t i = 0; i < bumpers.size(); ++i)
            if (HitTest(tree, bumpers[i], point))
                return i ? InputTarget::Next : InputTarget::Previous;
        for (std::size_t i = 0; i < visible; ++i)
            if (HitTest(tree, lines[i].Row, point))
            {
                index = first + i;
                return HitTest(tree, lines[i].Slots[1], point) ? InputTarget::Alternate : InputTarget::Row;
            }
        return InputTarget::None;
    }
}
