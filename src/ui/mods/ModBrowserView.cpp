#include <foundry/ui/mods/ModBrowserView.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/i18n/Message.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/text/UTF8.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/Navigation.hpp>
#include <foundry/ui/scene/blueprints/ButtonPromptBlueprint.hpp>
#include <foundry/ui/scene/components/ButtonSelector.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <algorithm>
#include <format>
#include <utility>

namespace foundry::ui::mods
{
    namespace
    {
        using namespace scene;
        using i18n::Message;
        using screens::Shaded;
        using screens::ShadedFromARGB;

        constexpr float RowHeight = 26.f;                      ///< Height of the common menu selector.
        constexpr float PromptPitch = 23.f;                    ///< Space for button art and a capital band.
        constexpr float LineHeight = 18.f;                     ///< Description baseline pitch.
        constexpr float NameSize = 15.f;                       ///< Primary commands and package names.
        constexpr float DetailSize = 12.f;                     ///< Supporting text.
        constexpr float Arm = 23.f;                            ///< Rail to selector bar.
        constexpr float Inset = Arm + 8.f;                     ///< Text inside the open selector.
        constexpr Colour Muted = ShadedFromARGB(0xFF6F917C);   ///< Inactive menu text.
        constexpr Colour Accent = ShadedFromARGB(0xFFB2CBB9);  ///< Heading and secondary prompts.
        constexpr Colour Origin = ShadedFromARGB(0xFF8CB199);  ///< Install source.
        constexpr Colour Warning = ShadedFromARGB(0xFFFFD560); ///< Restart and dependency notices.

        /// Creates a fixed-height slot spanning the containing column.
        ///
        /// @param tree Owning tree.
        /// @param parent Stack receiving the next item.
        /// @param name Node name for scene inspection.
        /// @param height Reserved height in canvas units.
        /// @return Empty slot.
        NodeID Slot(NodeTree& tree, NodeID parent, std::string_view name, float height)
        {
            const NodeID node = tree.Create(parent, name);
            tree.EditLayout(node).Height = Length::Fixed(height);
            return node;
        }

        /// Creates a text field centred by its capital band.
        ///
        /// @param tree Owning tree.
        /// @param parent Field bounds.
        /// @param size Nominal menu font size.
        /// @param tint Pre-ramp ink.
        /// @return Text node.
        NodeID Label(NodeTree& tree, NodeID parent, float size, Colour tint)
        {
            const NodeID node = tree.Create(parent, "label");
            tree.Add<Text>(node, Text{ .Size = size, .Tint = tint, .Align = { 0.f, 0.5f }, .Font = GetMenuFont().GetAddress(), .Capitals = true });
            return node;
        }

        /// Fits a native controller and keyboard prompt into a command slot.
        ///
        /// @param tree Owning tree.
        /// @param parent Command slot.
        /// @param blueprint Artwork and caption.
        /// @return Prompt group.
        NodeID Prompt(NodeTree& tree, NodeID parent, ButtonPromptBlueprint blueprint)
        {
            blueprint.Tint = Shaded;
            blueprint.Size = NameSize;
            const NodeID node = blueprint.Construct(tree, parent);
            tree.EditLayout(node).Align.Y = 0.5f;
            tree.Edit<Text>(tree.Find(node, "label"))->Font = GetMenuFont().GetAddress();
            return node;
        }

        /// Pairs a shortcut's sampled button with its artwork.
        ///
        /// @param binding Keyboard and controller choices.
        /// @param caption Action label.
        /// @return Device-aware button specification.
        ButtonPromptBlueprint Shortcut(BrowserShortcut binding, std::string caption)
        {
            ButtonPromptBlueprint result;
            result.Button = binding.Button;
            result.Key = "K:" + std::string(binding.Key);
            result.Label = std::move(caption);
            return result;
        }

        /// Builds one side of the film window with the corresponding front-end curtain and tick marks.
        ///
        /// @param tree Screen tree.
        /// @param parent Horizontal stack containing both sides and the exposed part of the movie.
        /// @param left Whether the curtain extends left from the rail.
        /// @return Vertical stack occupying the curtain.
        NodeID Column(NodeTree& tree, NodeID parent, bool left)
        {
            const NodeID panel = tree.Create(parent, left ? "packages" : "profile");
            auto& layout = tree.EditLayout(panel);
            layout.Width = Length::Fraction(.43f);
            layout.Minimum.X = 301.f;
            layout.Maximum.X = 416.f;
            auto ruler = screens::Ruler(left ? RulerType::RollingBar : RulerType::Line);
            ruler.Scrolls = interface::MenuTiming::HasAnimations();
            const NodeID origin = ruler.Construct(tree, panel);
            auto& anchor = tree.EditLayout(origin);
            anchor.Align = { left ? 1.f : 0.f, .5f };
            if (left)
                anchor.Margin.Right = ruler.GetRailBack();
            else
                anchor.Margin.Left = -ruler.GetRailBack();
            const NodeID column = tree.Create(panel, "content");
            tree.EditLayout(column).Padding = { Inset, 26.f, Inset, 17.f };
            tree.Add<Stack>(column, Stack{});
            return column;
        }

        /// Installs the same scan and selector arms used by the other front-end menus.
        ///
        /// @param tree Screen tree.
        /// @param parent Row to enclose.
        /// @return Selector behind the label.
        NodeID Highlight(NodeTree& tree, NodeID parent)
        {
            const NodeID box = tree.Create(parent, "selection");
            auto& margin = tree.EditLayout(box).Margin;
            margin.Left = margin.Right = -Inset;
            tree.Add<ButtonSelector>(box, ButtonSelector{ .Movie = ButtonSelector::Clip::Menu, .Lines = Shaded, .BoxLeft = Arm, .BarWidth = 2.f });
            return box;
        }

        /// Aligns large headings with the corresponding counter in the same row.
        ///
        /// @param tree Screen tree.
        /// @param parent Containing column.
        /// @param counter Receives the trailing fitted text node.
        /// @return Large title field in the remaining space.
        NodeID Header(NodeTree& tree, NodeID parent, NodeID& counter)
        {
            const NodeID header = Slot(tree, parent, "header", 42.f);
            tree.Add<Stack>(header, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = 10.f });
            const NodeID label = Label(tree, header, 31.f, Shaded);
            tree.Edit<Text>(label)->Font = GetBigFont().GetAddress();
            counter = Label(tree, header, DetailSize, Accent);
            tree.EditLayout(counter).Width = Length::Fit();
            return label;
        }

        /// Fits an unbroken name or identifier without splitting a UTF-8 character.
        ///
        /// @param value Remaining text.
        /// @param metrics Widths supplied by the current surface.
        /// @param field Font and size of the destination.
        /// @param available Width left after any trailing artwork or punctuation.
        /// @return The fitting prefix, with one character at minimum for forward progress.
        std::string_view Prefix(std::string_view value, const TextMeasure& metrics, const Text& field, float available)
        {
            auto rest = value;
            std::size_t length = 0;
            while (!rest.empty())
            {
                text::NextCodePoint(rest);
                const auto next = value.size() - rest.size();
                if (length && metrics.Width(value.substr(0, next), field.Size, field.Font) > available)
                {
                    break;
                }
                length = next;
            }
            return value.substr(0, length);
        }

        /// Looks up an uppercase menu caption in the active language.
        ///
        /// @param key Translation key or fallback.
        /// @return Display text.
        std::string Caption(std::string_view key)
        {
            return GetRuntime().GetTexts().Caption(key, true);
        }
    }

    ModBrowserView::ModBrowserView(NodeTree& nodes) :
        tree(nodes)
    {
        const NodeID root = tree.GetRoot();
        *tree.Edit<CanvasScaler>(root) = { .Reference = screens::Stage, .FollowsUIScale = false };
        const NodeID columns = tree.Create(root, "browser");
        tree.Add<Stack>(columns, Stack{ .Direction = Stack::Axis::Horizontal });
        const NodeID left = Column(tree, columns, true);
        tree.Create(columns, "film");
        pane = Column(tree, columns, false);
        const NodeID title = Header(tree, left, position);
        tree.Edit<Text>(title)->Value = Caption("MODS");
        heading = Header(tree, pane, version);
        const NodeID installed = Label(tree, Slot(tree, left, "section", 36.f), DetailSize, Accent);
        tree.Edit<Text>(installed)->Value = Caption("INSTALLED");
        for (Row& row : rows)
        {
            const NodeID slot = Slot(tree, left, "mod", RowHeight);
            row.Box = Highlight(tree, slot);
            const NodeID fields = tree.Create(slot, "fields");
            tree.Add<Stack>(fields, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = 8.f });
            row.Name = Label(tree, fields, NameSize, Muted);
            row.State = Label(tree, fields, DetailSize, Accent);
            tree.EditLayout(row.State).Width = Length::Fit();
        }
        tree.Create(left, "space");
        message = Label(tree, Slot(tree, left, "result", PromptPitch), 11.f, Accent);
        notice = Label(tree, Slot(tree, left, "warning", PromptPitch), 11.f, Warning);
        const NodeID navigation = Slot(tree, left, "navigation", PromptPitch);
        select = Prompt(tree, navigation, ButtonPromptBlueprint::Select({}));
        scroll = Prompt(tree, navigation, ButtonPromptBlueprint::Select(Caption("SCROLL")));
        confirm = Prompt(tree, Slot(tree, left, "confirm", PromptPitch), ButtonPromptBlueprint::Confirm({}));
        back = Prompt(tree, Slot(tree, left, "back", PromptPitch), ButtonPromptBlueprint::Back({}));

        for (NodeID& line : details)
        {
            line = Label(tree, Slot(tree, pane, "line", LineHeight), DetailSize, Shaded);
        }
        page = Label(tree, Slot(tree, pane, "page", LineHeight), 11.f, Origin);
        tree.Create(pane, "space");
        restart = Prompt(tree, Slot(tree, pane, "restart", PromptPitch), Shortcut(Restart, Caption("RESTART GAME")));
        const NodeID primary = Slot(tree, pane, "action", PromptPitch);
        toggle = Prompt(tree, primary, Shortcut(Toggle, {}));
        action = tree.Create(primary, "focused");
        Highlight(tree, action);
        Prompt(tree, action, ButtonPromptBlueprint::Confirm({}));
        locked = Label(tree, primary, 12.f, Muted);
        const NodeID secondary = Slot(tree, pane, "package", PromptPitch);
        import = Prompt(tree, secondary, Shortcut(Import, Caption("IMPORT")));
        const auto choice = [&](NodeID parent, std::string_view name)
        {
            const NodeID button = tree.Create(parent, name);
            Highlight(tree, button);
            Label(tree, button, NameSize, Shaded);
            return button;
        };
        cancel = choice(primary, "cancel");
        accept = choice(secondary, "accept");
        labels = { screens::GameStringText(tree.Find(select, "label"), "$FE_SELECT"), screens::GameStringText(tree.Find(confirm, "label"), "$FE_CONFIRM"), screens::GameStringText(tree.Find(back, "label"), "$FE_BACK") };
    }

    void ModBrowserView::Show(const ModCatalog& catalog, std::size_t selected, bool pending, bool moved)
    {
        const auto& entries = catalog.GetEntries();
        if (selected >= entries.size())
        {
            return;
        }
        pendingRestart = pending;
        const auto count = std::min(Rows, entries.size());
        first = std::min(first, entries.size() - count);
        const auto earliest = selected < count ? 0 : selected + 1 - count;
        first = std::clamp(first, earliest, selected);
        tree.Edit<Text>(position)->Value = std::format("{:02} / {:02}", selected + 1, entries.size());
        highlighted = selected - first;
        for (std::size_t slot = 0; slot < Rows; ++slot)
        {
            Row& row = rows[slot];
            const bool chosen = selected == first + slot;
            tree.EditTransform(row.Box).Visible = chosen;
            if (chosen && moved)
            {
                scanning = row.Box;
                tree.Edit<ButtonSelector>(scanning)->Scan = 0.f;
            }
            Text& name = *tree.Edit<Text>(row.Name);
            Text& state = *tree.Edit<Text>(row.State);
            name.Tint = chosen ? Shaded : Muted;
            state.Tint = name.Tint;
            name.Size = chosen ? NameSize * 1.1f : NameSize;
            if (slot < count)
            {
                const auto& mod = entries[first + slot];
                row.FullName = Message::Upper(mod.Name);
                state.Value = mod.CanToggle() ? Caption(mod.Enabled ? "foundry-i18n/on" : "foundry-i18n/off") : Caption("REQUIRED");
            }
            else
            {
                row.FullName.clear();
                state.Value.clear();
            }
            FitName(row);
        }
        const auto& entry = entries[selected];
        fullHeading = Message::Upper(entry.Name);
        tree.Edit<Text>(version)->Value = Message::Upper(entry.Version);
        canToggle = entry.CanToggle();
        const auto caption = Caption(entry.Enabled ? "DISABLE" : "ENABLE");
        tree.Edit<Text>(tree.Find(toggle, "label"))->Value = caption;
        tree.Edit<Text>(tree.Find(action, "prompt/label"))->Value = caption;
        tree.Edit<Text>(locked)->Value = Caption("CANNOT BE DISABLED");
        tree.Edit<Text>(notice)->Value = pending ? Caption("RESTART PENDING") : "";
        description = catalog.Details(selected);
        if (moved)
        {
            offset = 0;
        }
        Reflow();
    }

    void ModBrowserView::FitName(const Row& row)
    {
        Fit(row.Name, row.FullName);
    }

    void ModBrowserView::Fit(NodeID node, const std::string& text)
    {
        Text& name = *tree.Edit<Text>(node);
        const auto* metrics = tree.GetSurface().Text;
        const float space = tree.Slot(node).Width;
        if (!metrics || space <= 0.f || metrics->Width(text, name.Size, name.Font) <= space)
        {
            name.Value = text;
            return;
        }
        constexpr std::string_view Ellipsis = "...";
        name.Value = Prefix(text, *metrics, name, space - metrics->Width(Ellipsis, name.Size, name.Font));
        name.Value += Ellipsis;
    }

    BrowserTarget ModBrowserView::TargetAt(Point point, std::size_t& index) const
    {
        const auto hits = [&](NodeID node)
        {
            return HitTest(tree, node, point);
        };
        if (hits(confirm))
        {
            return BrowserTarget::Confirm;
        }
        if (hits(back))
        {
            return BrowserTarget::Back;
        }
        if (focus == BrowserFocus::Import || focus == BrowserFocus::Restart)
        {
            if (hits(cancel))
            {
                return BrowserTarget::Cancel;
            }
            if (hits(accept))
            {
                return BrowserTarget::Accept;
            }
            return hits(pane) ? BrowserTarget::Details : BrowserTarget::None;
        }
        if (hits(import))
        {
            return BrowserTarget::Import;
        }
        if (hits(restart))
        {
            return BrowserTarget::Restart;
        }
        if (hits(toggle) || hits(action))
        {
            return BrowserTarget::Toggle;
        }
        if (hits(select) || hits(scroll))
        {
            return BrowserTarget::Select;
        }
        for (std::size_t slot = 0; slot < Rows; ++slot)
        {
            if (hits(tree.Parent(rows[slot].Box)))
            {
                index = first + slot;
                return BrowserTarget::List;
            }
        }
        return hits(pane) ? BrowserTarget::Details : BrowserTarget::None;
    }

    bool ModBrowserView::HasActions() const noexcept
    {
        return canToggle || lines.size() > Lines;
    }

    void ModBrowserView::Focus(BrowserFocus next, std::vector<std::string> changes)
    {
        focus = next;
        offset = 0;
        preview = std::move(changes);
        SelectAction(false);
        Reflow();
    }

    void ModBrowserView::SelectAction(bool affirmative)
    {
        for (const auto& [node, chosen] : { std::pair{ cancel, !affirmative }, std::pair{ accept, affirmative } })
        {
            tree.EditTransform(tree.Find(node, "selection")).Visible = chosen;
            auto& label = *tree.Edit<Text>(tree.Find(node, "label"));
            label.Tint = chosen ? Shaded : Muted;
        }
    }

    void ModBrowserView::ShowPrompts()
    {
        const bool dialog = focus == BrowserFocus::Restart || focus == BrowserFocus::Import;
        const bool reading = focus == BrowserFocus::Actions && lines.size() > Lines;
        tree.EditTransform(rows[highlighted].Box).Visible = focus == BrowserFocus::List;
        tree.EditTransform(confirm).Visible = dialog || (focus == BrowserFocus::List && HasActions());
        tree.EditTransform(toggle).Visible = canToggle && focus == BrowserFocus::List;
        tree.EditTransform(action).Visible = canToggle && focus == BrowserFocus::Actions;
        tree.EditTransform(locked).Visible = !canToggle && !dialog;
        tree.EditTransform(import).Visible = !dialog;
        tree.EditTransform(restart).Visible = pendingRestart && !dialog;
        tree.EditTransform(select).Visible = dialog || focus == BrowserFocus::List;
        tree.EditTransform(scroll).Visible = reading;
        tree.EditTransform(cancel).Visible = dialog;
        tree.EditTransform(accept).Visible = dialog;
        Fit(heading, dialog ? Caption(focus == BrowserFocus::Import ? "IMPORT" : "RESTART") : fullHeading);
        tree.EditTransform(version).Visible = !dialog;
        if (dialog)
        {
            tree.Edit<Text>(tree.Find(cancel, "label"))->Value = Caption("CANCEL");
            tree.Edit<Text>(tree.Find(accept, "label"))->Value = Caption(focus == BrowserFocus::Import ? "foundry-i18n/apply" : "RESTART");
        }
    }

    void ModBrowserView::Reflow()
    {
        width = tree.Slot(details.front()).Width;
        lines.clear();
        const auto* measure = tree.GetSurface().Text;
        if (width > 0.f && measure)
        {
            const auto append = [&](const ModDetail& paragraph)
            {
                const float size = paragraph.Role == ModDetail::Kind::Heading ? NameSize : DetailSize;
                const Text field = { .Value = Message::Upper(paragraph.Text), .Size = size, .Font = GetMenuFont().GetAddress(), .WrapWidth = width };
                if (field.Value.empty())
                {
                    lines.emplace_back();
                }
                for (auto line : field.GetLines(tree))
                {
                    // IDs and filenames can be wider than one field even without spaces.
                    if (line.empty() || measure->Width(line, size, field.Font) <= width)
                    {
                        lines.push_back({ std::string(line), paragraph.Role });
                        continue;
                    }
                    while (!line.empty())
                    {
                        const auto part = Prefix(line, *measure, field, width);
                        lines.push_back({ std::string(part), paragraph.Role });
                        line.remove_prefix(part.size());
                    }
                }
            };
            if (focus == BrowserFocus::Import)
            {
                for (const auto& change : preview)
                {
                    append({ change });
                }
            }
            else if (focus != BrowserFocus::Restart)
            {
                for (const auto& paragraph : description)
                {
                    append(paragraph);
                }
            }
        }
        ShowLines();
        ShowPrompts();
    }

    void ModBrowserView::ShowLines()
    {
        const bool dialog = focus == BrowserFocus::Import || focus == BrowserFocus::Restart;
        const auto count = dialog ? Preview : Lines;
        const auto pages = (lines.size() + count - 1) / count;
        const auto lastPage = pages ? (pages - 1) * count : 0;
        const auto last = dialog ? lastPage : lines.size() - std::min(lines.size(), count);
        offset = std::min(offset, last);
        auto& reading = tree.Edit<Text>(page)->Value;
        reading.clear();
        if (pages > 1)
            reading = dialog ? std::format("LEFT / RIGHT    {} / {}", offset / count + 1, pages) : std::format("{}-{} / {}", offset + 1, std::min(offset + count, lines.size()), lines.size());
        for (std::size_t index = 0; index < Lines; ++index)
        {
            auto& field = *tree.Edit<Text>(details[index]);
            field.Value.clear();
            field.Size = DetailSize;
            field.Tint = Accent;
            if (dialog && !index)
            {
                field.Value = Caption(focus == BrowserFocus::Import ? "APPLY PACKAGE CHANGES?" : "RESTART THE GAME NOW?");
                field.Tint = Accent;
                field.Size = DetailSize;
            }
            else if (!dialog || index <= count)
            {
                const auto at = offset + index - static_cast<std::size_t>(dialog);
                if (at < lines.size())
                {
                    const ModDetail& line = lines[at];
                    field.Value = line.Text;
                    switch (line.Role)
                    {
                    case ModDetail::Kind::Heading:
                        field.Size = NameSize;
                        field.Tint = Shaded;
                        break;
                    case ModDetail::Kind::Source:
                        field.Tint = Origin;
                        break;
                    case ModDetail::Kind::Notice:
                        field.Tint = Warning;
                        break;
                    default:
                        break;
                    }
                }
            }
        }
    }

    bool ModBrowserView::Scroll(bool forward)
    {
        const auto step = focus == BrowserFocus::Import ? Preview : 1u;
        const auto before = offset;
        offset = forward ? offset + step : offset - std::min(step, offset);
        ShowLines();
        return before != offset;
    }

    void ModBrowserView::SetMessage(std::string text)
    {
        tree.Edit<Text>(message)->Value = Message::Upper(text);
    }

    void ModBrowserView::Update(float frames)
    {
        for (auto& label : labels)
        {
            label.Refresh(tree);
        }
        if (scanning)
        {
            auto& scan = tree.Edit<ButtonSelector>(scanning)->Scan;
            scan = frames > 0.f ? std::min(ButtonSelector::ScanFrames, scan + frames) : ButtonSelector::ScanFrames;
            if (scan >= ButtonSelector::ScanFrames)
                scanning = {};
        }
        if (tree.Slot(details.front()).Width != width)
        {
            Reflow();
        }
        const auto clip = [&](NodeID node)
        {
            const Rect bounds = tree.Slot(node);
            const Rect rect = { 0.f, 0.f, bounds.Width, bounds.Height };
            if (tree.GetTransform(node).Clip != rect)
            {
                tree.EditTransform(node).Clip = rect;
                return true;
            }
            return false;
        };
        const auto fitBox = [&](NodeID node)
        {
            const float available = std::max(0.f, tree.Slot(node).Width - 2.f * Arm);
            if (tree.GetComponent<ButtonSelector>(node)->BoxWidth != available)
                tree.Edit<ButtonSelector>(node)->BoxWidth = available;
        };
        if (clip(heading) && focus != BrowserFocus::Restart && focus != BrowserFocus::Import)
            Fit(heading, fullHeading);
        fitBox(tree.Find(action, "selection"));
        fitBox(tree.Find(cancel, "selection"));
        fitBox(tree.Find(accept, "selection"));
        for (const Row& row : rows)
        {
            fitBox(row.Box);
            if (clip(row.Name))
            {
                FitName(row);
            }
        }
        clip(message);
        clip(notice);
    }
}
