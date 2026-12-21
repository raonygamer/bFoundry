#include <foundry/ui/mods/ModBrowserView.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/i18n/Message.hpp>
#include <foundry/text/UTF8.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/mods/ModCard.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/Navigation.hpp>
#include <foundry/ui/scene/blueprints/ButtonPromptBlueprint.hpp>
#include <foundry/ui/scene/components/ButtonGlyph.hpp>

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

        constexpr float LineHeight = 18.f;                     ///< Description baseline pitch.
        constexpr float NameSize = 15.f;                       ///< Primary commands and package names.
        constexpr float DetailSize = 12.f;                     ///< Supporting text.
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
            blueprint.Size = DetailSize;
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

        /// Combines siblings horizontally with a shared baseline.
        ///
        /// @param tree Current scene.
        /// @param node Row container.
        /// @param gap Spacing between items.
        void Horizontal(NodeTree& tree, NodeID node, float gap = 10.f)
        {
            tree.Add<Stack>(node, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = gap });
        }

        /// Adds a local highlight behind a focused confirmation.
        ///
        /// @param tree Screen tree.
        /// @param parent Action slot.
        void Highlight(NodeTree& tree, NodeID parent)
        {
            tree.Add<Fill>(tree.Create(parent, "selection"), Fill{ .Tint = ShadedFromARGB(0xFF253C32) });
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

    void ModBrowserView::BuildCard(Card& card, NodeID parent)
    {
        card.Box = tree.Create(parent, "card");
        const auto contentRow = tree.Create(card.Box, "content");
        tree.EditLayout(contentRow).Padding = { 16.f, 0.f, 16.f, 0.f };
        Horizontal(tree, contentRow, 14.f);
        const auto fields = tree.Create(contentRow, "fields");
        tree.Add<Stack>(fields, Stack{ .Justify = .5f });
        card.State = Label(tree, Slot(tree, fields, "status", 22.f), 11.f, Accent);
        card.Name = Label(tree, Slot(tree, fields, "name", 38.f), 28.f, Shaded);
        tree.Edit<Text>(card.Name)->Font = GetBigFont().GetAddress();
        card.Byline = Label(tree, Slot(tree, fields, "version", 21.f), 11.f, Origin);
        const auto icon = screens::Box(tree, contentRow, "placeholder", { 76.f, 76.f });
        tree.EditLayout(icon).Align.Y = .5f;
        tree.Add<Fill>(icon, Fill{ .Tint = ShadedFromARGB(0x80000000) });
        auto& glyph = *tree.Edit<Text>(Label(tree, icon, 44.f, Muted));
        glyph.Font = GetBigFont().GetAddress();
        glyph.Value = "?";
        glyph.Align.X = .5f;
    }

    ModBrowserView::ModBrowserView(NodeTree& nodes) :
        tree(nodes)
    {
        const NodeID root = tree.GetRoot();
        *tree.Edit<CanvasScaler>(root) = { .Reference = screens::Stage, .FollowsUIScale = false };
        tree.Add<Fill>(tree.Create(root, "shade"), Fill{ .Tint = ShadedFromARGB(0xA3091210) });
        const auto content = tree.Create(root, "browser");
        auto& layout = tree.EditLayout(content);
        layout.Maximum.X = 1040.f;
        layout.Align.X = .5f;
        layout.Padding = { 30.f, 18.f, 30.f, 14.f };
        tree.Add<Stack>(content, Stack{});
        const auto bar = Slot(tree, content, "header", 56.f);
        Horizontal(tree, bar);
        const auto title = Label(tree, bar, 34.f, Shaded);
        tree.Edit<Text>(title)->Font = GetBigFont().GetAddress();
        tree.Edit<Text>(title)->Value = Caption("MODS");
        const auto strip = tree.Create(bar, "tabs");
        tree.EditLayout(strip).Width = Length::Fixed(366.f);
        Horizontal(tree, strip, 7.f);
        position = Label(tree, bar, DetailSize, Accent);
        tree.Edit<Text>(position)->Align.X = 1.f;
        const auto bumper = [&](BrowserShortcut shortcut)
        {
            const auto node = tree.Create(strip, "bumper");
            tree.EditLayout(node).Width = Length::Fixed(23.f);
            tree.Add<ButtonGlyph>(node, ButtonGlyph{ .Button = shortcut.Button, .Key = "K:" + std::string(shortcut.Key), .Natural = { 23.f, 23.f }, .Tint = Shaded });
            return node;
        };
        bumpers.front() = bumper(Previous);
        const auto navigation = tree.Create(strip, "navigation");
        const auto catalog = tree.Create(navigation, "catalog");
        Horizontal(tree, catalog, 7.f);
        constexpr std::array Captions = { "INSTALLED", "BROWSE", "UPDATES" };
        for (std::size_t index = 0; index < tabs.size(); ++index)
        {
            tabs[index] = Label(tree, catalog, 13.f, Muted);
            auto& text = *tree.Edit<Text>(tabs[index]);
            text.Value = Caption(Captions[index]);
            text.Align.X = .5f;
            tree.EditLayout(tabs[index]).Width.Value = index == 0 ? 1.25f : 1.f;
        }
        const auto profile = tree.Create(navigation, "profile");
        Horizontal(tree, profile, 7.f);
        for (std::size_t index = 0; index < sections.size(); ++index)
        {
            sections[index] = Label(tree, profile, 13.f, Muted);
            auto& text = *tree.Edit<Text>(sections[index]);
            text.Value = Caption(index == 0 ? "OVERVIEW" : "FILES");
            text.Align.X = .5f;
        }
        bumpers.back() = bumper(Next);
        const auto body = tree.Create(content, "body");
        grid = tree.Create(body, "grid");
        tree.Add<Stack>(grid, Stack{ .Spacing = 11.f });
        const auto cells = tree.Create(grid, "cells");
        tree.Add<Stack>(cells, Stack{ .Spacing = 11.f });
        for (std::size_t row = 0; row < Rows; ++row)
        {
            const auto line = tree.Create(cells, "row");
            Horizontal(tree, line, 12.f);
            for (std::size_t column = 0; column < Columns; ++column)
            {
                auto& card = cards[row * Columns + column];
                BuildCard(card, line);
                tree.Add<ModCard>(card.Box, ModCard{});
            }
        }
        summarySlot = Slot(tree, grid, "summary", 37.f);
        summary = Label(tree, summarySlot, 12.5f, Accent);
        blank = Label(tree, body, NameSize, Accent);
        tree.Edit<Text>(blank)->Align.X = .5f;
        const auto dialog = tree.Create(body, "review");
        tree.Add<Fill>(dialog, Fill{ .Tint = ShadedFromARGB(0xF3091412) });
        pane = tree.Create(dialog, "content");
        tree.EditLayout(pane).Padding = { 0.f, 14.f, 0.f, 15.f };
        tree.Add<Stack>(pane, Stack{});
        const auto header = Slot(tree, pane, "header", 94.f);
        BuildCard(identity, header);
        tree.EditLayout(identity.Box).Margin.Bottom = 12.f;
        heading = Label(tree, header, 31.f, Shaded);
        tree.EditLayout(heading).Margin.Left = 16.f;
        tree.Edit<Text>(heading)->Font = GetBigFont().GetAddress();
        const auto bodyText = Slot(tree, pane, "text", (Lines + 1) * LineHeight);
        tree.EditLayout(bodyText).Padding = { 16.f, 0.f, 16.f, 0.f };
        tree.Add<Stack>(bodyText, Stack{});
        for (NodeID& line : details)
            line = Label(tree, Slot(tree, bodyText, "line", LineHeight), DetailSize, Shaded);
        page = Label(tree, Slot(tree, bodyText, "page", LineHeight), 11.f, Origin);
        tree.Create(pane, "space");
        choices = Slot(tree, pane, "choices", 30.f);
        Horizontal(tree, choices);
        const auto primary = tree.Create(choices, "primary");
        const auto secondary = tree.Create(choices, "secondary");
        tree.EditLayout(choices).Padding = { 16.f, 0.f, 16.f, 0.f };
        const auto choice = [&](NodeID parent, std::string_view name)
        {
            const NodeID button = tree.Create(parent, name);
            Highlight(tree, button);
            const auto label = Label(tree, button, NameSize, Shaded);
            tree.Edit<Text>(label)->Align.X = .5f;
            return button;
        };
        cancel = choice(primary, "cancel");
        accept = choice(secondary, "accept");
        const auto info = Slot(tree, content, "info", 21.f);
        Horizontal(tree, info);
        message = Label(tree, info, 11.f, Accent);
        notice = Label(tree, info, 11.f, Warning);
        tree.EditLayout(notice).Width = Length::Fit();
        const auto footer = Slot(tree, content, "commands", 28.f);
        Horizontal(tree, footer, 0.f);
        back = Prompt(tree, footer, ButtonPromptBlueprint::Back({}));
        confirm = Prompt(tree, footer, ButtonPromptBlueprint::Confirm({}));
        action = Prompt(tree, footer, ButtonPromptBlueprint::Confirm({}));
        scroll = Prompt(tree, footer, ButtonPromptBlueprint::Select(Caption("SCROLL")));
        toggle = Prompt(tree, footer, Shortcut(Toggle, {}));
        import = Prompt(tree, footer, Shortcut(Import, Caption("IMPORT")));
        restart = Prompt(tree, footer, Shortcut(Restart, Caption("RESTART")));
        labels = { screens::GameStringText(tree.Find(confirm, "label"), "$FE_CONFIRM"), screens::GameStringText(tree.Find(back, "label"), "$FE_BACK") };
    }

    void ModBrowserView::Show(const ModCatalog& catalog, std::size_t selected, bool pending, bool moved)
    {
        const auto& entries = catalog.GetEntries();
        if (tab != catalog.GetTab())
        {
            first = 0;
            reveal = 0.f;
        }
        tab = catalog.GetTab();
        pendingRestart = pending;
        for (std::size_t index = 0; index < tabs.size(); ++index)
            tree.Edit<Text>(tabs[index])->Tint = index == static_cast<std::size_t>(tab) ? Shaded : Muted;
        tree.Edit<Text>(tree.Find(import, "label"))->Value = Caption(tab == ModTab::Installed ? "IMPORT" : "REFRESH");
        tree.Edit<Text>(notice)->Value = pending ? Caption("RESTART PENDING") : "";
        empty = selected >= entries.size();
        if (empty)
        {
            scanning = {};
            reveal = 0.f;
            first = 0;
            offset = 0;
            canToggle = false;
            tree.Edit<Text>(position)->Value.clear();
            tree.Edit<Text>(blank)->Value = Message::Upper(catalog.GetMessage());
            description.clear();
            Reflow();
            return;
        }
        const auto count = entries.size();
        first = FirstVisible(first, selected, count);
        slotIndex = selected - first;
        tree.Edit<Text>(position)->Value = std::format("{:02} / {:02}", selected + 1, count);
        for (std::size_t slot = 0; slot < cards.size(); ++slot)
        {
            auto& card = cards[slot];
            const auto at = first + slot;
            tree.EditTransform(card.Box).Visible = at < count;
            if (at >= count)
                continue;
            const auto& mod = entries[at];
            const bool chosen = selected == at;
            auto& background = *tree.Edit<ModCard>(card.Box);
            background.Selected = chosen;
            background.Flash = chosen && moved ? 1.f : 0.f;
            if (chosen && moved)
                scanning = card.Box;
            auto& state = *tree.Edit<Text>(card.State);
            state.Tint = chosen ? Shaded : Accent;
            if (mod.Profile)
            {
                state.Value = Caption(mod.Enabled ? "INSTALLED" : "GET");
                if (!mod.Details->Active.Compatible)
                    state.Value = Caption("UNAVAILABLE");
                else if (mod.Enabled && mod.Available)
                {
                    state.Value = Caption("UPDATE");
                    state.Tint = Warning;
                }
            }
            else
                state.Value = mod.CanToggle() ? Caption(mod.Enabled ? "ENABLED" : "DISABLED") : Caption("REQUIRED");
            tree.Edit<Text>(card.Name)->Tint = chosen ? Shaded : Accent;
            card.FullName = Message::Upper(mod.Name);
            card.FullByline = Message::Upper(mod.Version + "   /   " + mod.Author);
            FitName(card);
        }
        const auto& entry = entries[selected];
        blurb = Message::Upper(entry.Description.empty() ? entry.Status : entry.Description);
        FitSummary();
        identity.FullName = cards[slotIndex].FullName;
        identity.FullByline = Message::Upper(entry.Version + "   /   " + (entry.Author.empty() ? "" : entry.Author + "   /   ") + entry.Source);
        auto& status = *tree.Edit<Text>(identity.State);
        status.Value = Message::Upper(entry.Status);
        status.Tint = entry.Available && entry.Enabled ? Warning : Accent;
        FitName(identity);
        canToggle = entry.CanToggle() || entry.Available;
        auto caption = Caption(entry.Enabled ? "DISABLE" : "ENABLE");
        if (entry.Profile)
            caption = Caption(entry.Enabled ? "UPDATE" : "DOWNLOAD");
        tree.Edit<Text>(tree.Find(toggle, "label"))->Value = caption;
        tree.Edit<Text>(tree.Find(action, "label"))->Value = entry.Profile && canToggle ? caption + "  " + entry.Version : caption;
        description = catalog.Details(selected);
        if (moved)
        {
            offset = 0;
        }
        Reflow();
    }

    void ModBrowserView::FitName(const Card& card)
    {
        Fit(card.Name, card.FullName);
        Fit(card.Byline, card.FullByline);
    }

    void ModBrowserView::FitSummary()
    {
        const float space = tree.Slot(summarySlot).Width;
        auto& field = *tree.Edit<Text>(summary);
        field.Value = blurb;
        field.Align.Y = 0.f;
        if (space <= 0.f || !tree.GetSurface().Text)
            return;
        field.WrapWidth = space;
        field.MaxHeight = 2.f * field.Size;
        const auto wrapped = field.GetLines(tree);
        if (wrapped.size() > 2)
        {
            const auto& metrics = *tree.GetSurface().Text;
            const auto end = Prefix(wrapped[1], metrics, field, space - metrics.Width("...", field.Size, field.Font));
            field.Value = std::string(wrapped.front()) + "\n" + std::string(end) + "...";
        }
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
        if (IsDialog())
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
        if (InProfile())
        {
            for (std::size_t section = 0; section < sections.size(); ++section)
            {
                if (hits(sections[section]))
                {
                    index = section;
                    return BrowserTarget::Section;
                }
            }
            if (hits(bumpers.front()) || hits(bumpers.back()))
            {
                index = focus == BrowserFocus::Files ? 0 : 1;
                return BrowserTarget::Section;
            }
            return hits(action) ? BrowserTarget::Toggle : BrowserTarget::Details;
        }
        for (std::size_t tabIndex = 0; tabIndex < tabs.size(); ++tabIndex)
        {
            if (hits(tabs[tabIndex]))
            {
                index = tabIndex;
                return BrowserTarget::Tab;
            }
        }
        for (std::size_t edge = 0; edge < bumpers.size(); ++edge)
        {
            if (hits(bumpers[edge]))
            {
                index = (static_cast<std::size_t>(tab) + (edge ? 1 : 2)) % tabs.size();
                return BrowserTarget::Tab;
            }
        }
        if (focus == BrowserFocus::Actions)
            return hits(action) ? BrowserTarget::Toggle : BrowserTarget::Details;
        if (hits(import))
        {
            return BrowserTarget::Import;
        }
        if (hits(restart))
        {
            return BrowserTarget::Restart;
        }
        if (hits(toggle))
        {
            return BrowserTarget::Toggle;
        }
        // Keep the return target stable while the pointer is over a fading cell.
        if (reveal > 0.f)
            return BrowserTarget::None;
        for (std::size_t slot = 0; slot < cards.size(); ++slot)
        {
            if (hits(cards[slot].Box))
            {
                index = first + slot;
                return BrowserTarget::List;
            }
        }
        return hits(pane) ? BrowserTarget::Details : BrowserTarget::None;
    }

    bool ModBrowserView::HasActions() const noexcept
    {
        return !empty;
    }

    void ModBrowserView::Focus(BrowserFocus next, std::vector<std::string> changes)
    {
        const bool closing = InDetails() && next == BrowserFocus::List;
        const bool returning = focus == BrowserFocus::Download && (next == BrowserFocus::Actions || next == BrowserFocus::Files);
        if (next == BrowserFocus::Download)
            reviewOffset = offset;
        if (next == BrowserFocus::Files && !returning)
            files = { { "Loading files...", ModDetail::Kind::Source } };
        focus = next;
        if (IsDialog())
            reveal = 0.f;
        else if (returning)
            reveal = 1.f;
        if (closing && reveal > 0.f)
        {
            ShowPrompts();
            return;
        }
        offset = returning ? reviewOffset : 0;
        preview = std::move(changes);
        SelectAction(false);
        Reflow();
    }

    void ModBrowserView::ShowFiles(std::vector<ModDetail> history)
    {
        files = std::move(history);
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

    bool ModBrowserView::IsDialog() const noexcept
    {
        return focus == BrowserFocus::Restart || focus == BrowserFocus::Import || focus == BrowserFocus::Download;
    }

    bool ModBrowserView::InDetails() const noexcept
    {
        return focus == BrowserFocus::Actions || focus == BrowserFocus::Files;
    }

    bool ModBrowserView::InProfile() const noexcept
    {
        return tab != ModTab::Installed && InDetails();
    }

    void ModBrowserView::Reveal()
    {
        const bool transition = InDetails() || (focus == BrowserFocus::List && reveal > 0.f);
        const float progress = reveal * reveal * (3.f - 2.f * reveal);
        auto& cardsLayer = tree.EditTransform(grid);
        cardsLayer.Visible = !empty && (focus == BrowserFocus::List || (transition && reveal < 1.f));
        // Fade the card captions out before the profile text appears over them.
        cardsLayer.Opacity = transition ? std::max(0.f, 1.f - 2.f * progress) : 1.f;
        auto& sheet = tree.EditTransform(tree.Parent(pane));
        sheet.Visible = focus != BrowserFocus::List || transition;
        sheet.Opacity = transition ? std::min(1.f, 2.f * progress) : 1.f;
        tree.EditTransform(pane).Opacity = transition ? std::max(0.f, 2.f * progress - 1.f) : 1.f;
        sheet.Scale = { 1.f, 1.f };
        if (!transition || progress >= 1.f)
            return;

        // The row supplies the vertical offset and the cell supplies the horizontal
        // offset. The grid includes a summary below both rows, so the bottom row
        // does not extend to the bottom edge of the expanded sheet.
        const auto box = cards[slotIndex].Box;
        const auto cell = tree.Slot(box);
        const auto row = tree.Slot(tree.Parent(box));
        const auto full = tree.Slot(tree.Parent(pane));
        if (full.Width > cell.Width && full.Height > cell.Height)
        {
            sheet.Pivot = { cell.X / (full.Width - cell.Width), row.Y / (full.Height - cell.Height) };
            sheet.Scale = { std::lerp(cell.Width / full.Width, 1.f, progress), std::lerp(cell.Height / full.Height, 1.f, progress) };
        }
    }

    void ModBrowserView::ShowPrompts()
    {
        const bool dialog = IsDialog();
        const bool reading = InDetails() && lines.size() > Lines;
        Reveal();
        tree.EditTransform(tree.Parent(tabs.front())).Visible = !InProfile();
        tree.EditTransform(tree.Parent(sections.front())).Visible = InProfile();
        tree.Edit<Text>(sections.front())->Tint = focus == BrowserFocus::Actions ? Shaded : Muted;
        tree.Edit<Text>(sections.back())->Tint = focus == BrowserFocus::Files ? Shaded : Muted;
        tree.EditTransform(blank).Visible = empty && focus == BrowserFocus::List;
        // Hidden children still take space in a stack. Collapse the prompt and its gap together.
        const auto show = [&](NodeID prompt, bool visible)
        {
            tree.EditTransform(prompt).Visible = visible;
            auto& slot = tree.EditLayout(prompt);
            slot.Width = visible ? Length::Fit() : Length::Fixed(0.f);
            slot.Margin.Left = visible ? 15.f : 0.f;
        };
        const bool browsing = focus == BrowserFocus::List;
        show(confirm, dialog || (browsing && HasActions()));
        show(action, canToggle && !dialog && !browsing);
        show(scroll, reading);
        show(toggle, canToggle && browsing);
        show(import, browsing);
        show(restart, pendingRestart && browsing);
        tree.EditLayout(tree.Parent(heading)).Height = Length::Fixed(dialog ? 42.f : 94.f);
        tree.EditLayout(choices).Height = Length::Fixed(dialog ? 30.f : 0.f);
        tree.EditTransform(identity.Box).Visible = !dialog;
        tree.EditTransform(heading).Visible = dialog;
        tree.EditTransform(choices).Visible = dialog;
        std::string_view title = focus == BrowserFocus::Import ? "IMPORT" : "RESTART";
        if (focus == BrowserFocus::Download)
            title = "DOWNLOAD";
        if (dialog)
        {
            tree.Edit<Text>(heading)->Value = Caption(title);
            tree.Edit<Text>(tree.Find(cancel, "label"))->Value = Caption("CANCEL");
            const auto apply = focus == BrowserFocus::Import ? "foundry-i18n/apply" : title;
            tree.Edit<Text>(tree.Find(accept, "label"))->Value = Caption(apply);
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
            if (focus == BrowserFocus::Import || focus == BrowserFocus::Download)
            {
                for (const auto& change : preview)
                {
                    append({ change });
                }
            }
            else if (focus == BrowserFocus::Actions || focus == BrowserFocus::Files)
            {
                for (const auto& paragraph : focus == BrowserFocus::Files ? files : description)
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
        const bool dialog = IsDialog();
        const auto count = dialog ? Preview : Lines;
        const auto pages = (lines.size() + count - 1) / count;
        const auto lastPage = pages ? (pages - 1) * count : 0;
        const auto last = dialog ? lastPage : lines.size() - std::min(lines.size(), count);
        offset = std::min(offset, last);
        auto& reading = tree.Edit<Text>(page)->Value;
        reading.clear();
        if (pages > 1)
            reading = dialog ? std::format("UP / DOWN    {} / {}", offset / count + 1, pages) : std::format("{}-{} / {}", offset + 1, std::min(offset + count, lines.size()), lines.size());
        for (std::size_t index = 0; index < Lines; ++index)
        {
            auto& field = *tree.Edit<Text>(details[index]);
            field.Value.clear();
            field.Size = DetailSize;
            field.Tint = Accent;
            if (dialog && !index)
            {
                field.Value = Caption(focus == BrowserFocus::Import ? "APPLY CHANGES?" : "RESTART THE GAME NOW?");
                if (focus == BrowserFocus::Download)
                    field.Value = Caption("DOWNLOAD NATIVE CODE?");
                field.Tint = focus == BrowserFocus::Download ? Warning : Shaded;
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
        const auto step = IsDialog() ? Preview : 1u;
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
        const float destination = InDetails() ? 1.f : 0.f;
        if (reveal != destination)
        {
            constexpr float OpenFrames = 12.f;
            const float step = frames > 0.f ? frames / OpenFrames : 1.f;
            reveal = std::clamp(reveal + (destination > 0.f ? step : -step), 0.f, 1.f);
            Reveal();
        }
        if (scanning)
        {
            auto& flash = tree.Edit<ModCard>(scanning)->Flash;
            flash = frames > 0.f ? std::max(0.f, flash - frames / 7.f) : 0.f;
            if (flash <= 0.f)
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
        if (clip(identity.Name))
            FitName(identity);
        clip(identity.Byline);
        clip(identity.State);
        if (clip(summarySlot))
            FitSummary();
        for (const auto& card : cards)
        {
            if (clip(card.Name))
                FitName(card);
            clip(card.Byline);
        }
        clip(message);
        clip(notice);
    }
}
