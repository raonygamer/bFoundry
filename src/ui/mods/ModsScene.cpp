#include <foundry/ui/mods/ModsScene.hpp>

#include <foundry/i18n/Captions.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/mods/ModImports.hpp>
#include <foundry/mods/ModManager.hpp>
#include <foundry/ui/options/OptionControls.hpp>
#include <foundry/ui/parts/MenuRow.hpp>
#include <foundry/ui/parts/Prompt.hpp>
#include <foundry/ui/parts/Selector.hpp>
#include <foundry/ui/widgets/Animation.hpp>
#include <foundry/ui/widgets/Shapes.hpp>
#include <foundry/ui/widgets/Tween.hpp>
#include <foundry/ui/widgets/Widget.hpp>

#include <runner/Presentation.hpp>

#include <algorithm>
#include <format>

namespace foundry::ui::mods
{
    namespace
    {
        using scene::MenuAction;

        // The options movies' stage, centred in the 4:3 area as the menus show it.
        constexpr scene::Point Stage = { 640.f, 480.f };
        // As Blackout Legacy laid the page out, in stage units: the list from its left, its
        // rows' pitch, the states' column, and the details' column right of it.
        constexpr float ListLeft = 40.f;
        constexpr float ListTop = 108.f;
        constexpr float RowPitch = 27.f;
        constexpr float DetailPitch = 20.f;
        constexpr float Column = 300.f;
        constexpr float StateColumn = Column - 80.f;
        constexpr float LegendColumn = Column + 25.f;
        // How far the details reach short of the canvas's edge.
        constexpr float EdgeMargin = 20.f;
        // Where the selector ends on a row, short of the details, and its width on a field.
        constexpr float RowSelector = Column - 18.f;
        constexpr float FieldSelector = 160.f;
        // The ruler panel's sheet, the options pages' backdrop, over the whole canvas.
        constexpr scene::Colour Backdrop = { 0.f, 0.f, 0.f, 0.85f };
        // How long it fades in and out, at the menus' speed 1.
        constexpr float FadeSeconds = 0.3f;
        // An import's preview lines a page of the dialog shows.
        constexpr std::size_t PreviewLines = 7;

        // The commands' keys and the controller's buttons, by the console's controller's
        // order: toggle on T or Y, import on I or X, restart on R or Black.
        struct Command
        {
            std::string_view Key;
            std::int32_t Button;
        };

        constexpr std::array<Command, 3> Commands = { { { "T", 3 }, { "I", 2 }, { "R", 4 } } };
        constexpr std::int32_t ConfirmButton = 0;
        constexpr std::int32_t BackButton = 1;
        constexpr std::int32_t PadButton = 8;
        // The glyph beside a legend, left of its text, in the text's units.
        constexpr float GlyphSize = 16.f;
        constexpr scene::Point GlyphAt = { -10.f, 0.f };

        // Where a text is, its size by the rows', and its colour by the rows' green.
        struct Placement
        {
            scene::Point At;
            float Scale = 1.f;
            std::array<float, 3> Tint = { 1.f, 1.f, 1.f };
        };

        // The rows' green, tinted, as legacy tinted its copies of the row.
        scene::Colour tinted(const std::array<float, 3>& tint) noexcept
        {
            const scene::Colour base = parts::MenuRowView{}.Idle;
            return { std::min(1.f, base[0] * tint[0]), std::min(1.f, base[1] * tint[1]), std::min(1.f, base[2] * tint[2]), 1.f };
        }

        void lightText(widgets::Widget& widget, float target)
        {
            if (auto* const view = widget.component<parts::MenuRowView>())
            {
                view->Target = target;
                view->Speed = static_cast<float>(interface::MenuTiming::speed());
                if (!interface::MenuTiming::animations())
                {
                    view->Level = target;
                }
            }
        }

        parts::MenuRowView* view(widgets::Widget* widget) noexcept
        {
            return widget ? widget->component<parts::MenuRowView>() : nullptr;
        }
    }

    ModsScene::ModsScene(const i18n::Captions& captions, foundry::mods::ModManager& manager, foundry::mods::ModImports& imports, runner::Presentation* presentation, const options::OptionControls* controls, std::function<void()> changed) :
        m_Captions(captions),
        m_Manager(manager),
        m_Imports(imports),
        m_Presentation(presentation),
        m_Controls(controls),
        m_Changed(std::move(changed))
    {
        // Over the film behind the menus, in place of the menu's page, as legacy hid the
        // page's clips but its backdrop.
        setOpaque(true);
    }

    void ModsScene::build(widgets::Widget& root)
    {
        m_Backdrop = &root.addChild("backdrop");
        m_Backdrop->addComponent<widgets::Fill>(Backdrop);
        m_Stage = &root.addChild("stage").place({ 0.5f, 0.5f }, Stage);
        m_Selector = &m_Stage->add(parts::Selector());
        if (auto* const shape = m_Selector->component<parts::SelectorShape>())
        {
            shape->Measures.FitToEdge = false;
        }
        const auto made = [this](float grow)
        {
            widgets::Widget& widget = m_Stage->add(parts::MenuRow());
            view(&widget)->Grow = grow;
            return &widget;
        };
        for (std::size_t index = 0; index < MaxRows; ++index)
        {
            m_Names[index] = made(parts::MenuRowView{}.Grow);
            m_States[index] = made(0.f);
        }
        for (std::size_t index = 0; index < FieldCount; ++index)
        {
            const bool pressed = index == Toggle || index == Cancel || index == Accept;
            m_Fields[index] = made(pressed ? parts::MenuRowView{}.Grow : 0.f);
        }
        for (const Field field : { Toggle, Confirm, Back, Select, Import, Restart })
        {
            widgets::Widget& glyph = m_Fields[field]->addChild(std::string(parts::Prompt::GlyphName)).at(GlyphAt);
            glyph.addComponent<parts::PromptGlyph>().Size = GlyphSize;
        }
        // The list as the page opens.
        m_Catalog.refresh(m_Manager);
        refresh();
        render();
        place();
        moveFocus(Focus::Row);
        if (interface::MenuTiming::animations())
        {
            root.Opacity = 0.f;
            root.animate(widgets::Property::Opacity, 1.f, FadeSeconds / static_cast<float>(interface::MenuTiming::speed()), widgets::Easing::Linear);
            if (widgets::Animation* const appear = m_Selector->animation(parts::Selector::Appear))
            {
                appear->play();
            }
        }
        // Back is the page's own.
        OnBack = []
        {
        };
    }

    void ModsScene::refresh()
    {
        m_Catalog.refresh(m_Manager);
        m_Revision = m_Manager.revision();
        m_Pending = m_Manager.restartPending();
        m_Refresh = false;
        const std::size_t count = m_Catalog.entries().size();
        m_Count = std::clamp<std::size_t>(count, 1, MaxRows);
        m_Top = std::min(m_Top, count > MaxRows ? count - MaxRows : 0);
        select(count != 0 ? std::min(m_Index, count - 1) : 0);
    }

    void ModsScene::select(std::size_t index)
    {
        m_Index = index;
        m_Lines = m_Catalog.details(index);
        m_Scroll = 0;
    }

    widgets::Widget* ModsScene::focused() const noexcept
    {
        switch (m_Focus)
        {
        case Focus::Toggle:
            return m_Fields[Toggle];
        case Focus::Cancel:
            return m_Fields[Cancel];
        case Focus::Accept:
            return m_Fields[Accept];
        case Focus::Row:
            break;
        }
        return m_Index >= m_Top && m_Index - m_Top < m_Count ? m_Names[m_Index - m_Top] : nullptr;
    }

    void ModsScene::moveFocus(Focus focus)
    {
        const bool moved = m_Lit != nullptr;
        m_Focus = focus;
        widgets::Widget* const lit = focused();
        if (lit == m_Lit)
        {
            return;
        }
        if (m_Lit)
        {
            lightText(*m_Lit, 0.f);
        }
        m_Lit = lit;
        if (m_Lit)
        {
            lightText(*m_Lit, 1.f);
        }
        widgets::Animation* const scan = moved && interface::MenuTiming::animations() ? m_Selector->animation(parts::Selector::Scan) : nullptr;
        if (scan)
        {
            scan->play();
        }
    }

    void ModsScene::step(const scene::FrameTime&, scene::SceneInput& input)
    {
        Press press = Press::None;
        if (!m_Leaving)
        {
            constexpr std::array<std::pair<MenuAction, Press>, 6> Presses = { {
                { MenuAction::Up, Press::Up },
                { MenuAction::Down, Press::Down },
                { MenuAction::Left, Press::Left },
                { MenuAction::Right, Press::Right },
                { MenuAction::Confirm, Press::Confirm },
                { MenuAction::Back, Press::Back },
            } };
            for (const auto& [action, pressed] : Presses)
            {
                if (input.pressed(action))
                {
                    press = pressed;
                    break;
                }
            }
        }
        // The menus' own handling of the press stays out: the page takes it all.
        input.consumeAll();
        std::array<bool, 3> pressed{};
        for (std::size_t index = 0; index < Commands.size(); ++index)
        {
            const bool held = m_Controls && m_Controls->held(Commands[index].Key, Commands[index].Button);
            pressed[index] = held && !m_Held[index] && !m_Leaving;
            m_Held[index] = held;
        }
        if (std::optional<std::string> message = m_Imports.poll())
        {
            m_Message = std::move(*message);
            m_Refresh = true;
        }
        if (m_Refresh || m_Manager.revision() != m_Revision)
        {
            refresh();
            moveFocus(m_Focus);
        }
        if (m_Dialog == Dialog::None && pressed[1])
        {
            m_Imports.choose();
            press = Press::None;
        }
        if (m_Dialog == Dialog::None && !m_Leaving)
        {
            m_Preview = m_Imports.preview();
            if (!m_Preview.empty() || (m_Pending && pressed[2]))
            {
                m_Dialog = m_Preview.empty() ? Dialog::Restart : Dialog::Import;
                m_PreviewPage = 0;
                moveFocus(Focus::Cancel);
                m_Changed();
                press = Press::None;
            }
        }
        if (m_Dialog != Dialog::None)
        {
            confirm(press);
        }
        else if (!navigate(press, pressed[0]) && press == Press::Back)
        {
            leave();
        }
        render();
        place();
    }

    bool ModsScene::navigate(Press press, bool quick)
    {
        const std::vector<ModListing>& entries = m_Catalog.entries();
        if (entries.empty())
        {
            return false;
        }
        const ModListing& entry = entries[m_Index];
        const bool confirmed = press == Press::Confirm;
        if (quick || (confirmed && m_Actions))
        {
            if (entry.canToggle() && m_Manager.setEnabled(entry.UUID, !entry.Enabled))
            {
                refresh();
                m_Changed();
            }
            return true;
        }
        if (confirmed)
        {
            m_Actions = true;
            if (entry.canToggle())
            {
                moveFocus(Focus::Toggle);
            }
            m_Changed();
            return true;
        }
        if (press == Press::Back && m_Actions)
        {
            m_Actions = false;
            m_Scroll = 0;
            moveFocus(Focus::Row);
            m_Changed();
            return true;
        }
        const bool down = press == Press::Down;
        if (!down && press != Press::Up)
        {
            return false;
        }
        if (m_Actions)
        {
            // Scrolls the details.
            const std::size_t most = m_Lines.size() > DetailCount ? m_Lines.size() - DetailCount : 0;
            const std::size_t next = down ? std::min(most, m_Scroll + 1) : (m_Scroll != 0 ? m_Scroll - 1 : 0);
            if (next != m_Scroll)
            {
                m_Scroll = next;
                m_Changed();
            }
            return true;
        }
        if (entries.size() == 1)
        {
            return true;
        }
        // Down the list, scrolled past either end of the rows shown, round from the last to
        // the first.
        const std::size_t next = down ? (m_Index + 1) % entries.size() : (m_Index != 0 ? m_Index - 1 : entries.size() - 1);
        m_Top = std::clamp(m_Top, next >= m_Count ? next + 1 - m_Count : 0, next);
        select(next);
        moveFocus(Focus::Row);
        m_Changed();
        return true;
    }

    void ModsScene::confirm(Press press)
    {
        const bool confirmed = press == Press::Confirm;
        const bool accept = confirmed && m_Focus == Focus::Accept;
        if (accept || press == Press::Back || (confirmed && m_Focus == Focus::Cancel))
        {
            if (m_Dialog == Dialog::Import)
            {
                m_Message = m_Imports.finish(accept);
                refresh();
            }
            else if (accept && !restart())
            {
                m_Message = "Could not restart the game";
            }
            m_Dialog = Dialog::None;
            m_Preview.clear();
            const bool toggles = m_Actions && m_Index < m_Catalog.entries().size() && m_Catalog.entries()[m_Index].canToggle();
            moveFocus(toggles ? Focus::Toggle : Focus::Row);
            m_Changed();
        }
        else if (press == Press::Down || press == Press::Up)
        {
            const Focus target = press == Press::Down ? Focus::Accept : Focus::Cancel;
            if (target != m_Focus)
            {
                moveFocus(target);
                m_Changed();
            }
        }
        else if (m_Dialog == Dialog::Import && (press == Press::Left || press == Press::Right))
        {
            std::size_t page = m_PreviewPage;
            if (press == Press::Left && page != 0)
            {
                --page;
            }
            if (press == Press::Right && (page + 1) * PreviewLines < m_Preview.size())
            {
                ++page;
            }
            if (page != m_PreviewPage)
            {
                m_PreviewPage = page;
                m_Changed();
            }
        }
    }

    bool ModsScene::restart()
    {
        if (!m_Presentation)
        {
            return false;
        }
        m_Presentation->requestRestart();
        return true;
    }

    void ModsScene::leave()
    {
        m_Leaving = true;
        m_Changed();
        if (!interface::MenuTiming::animations())
        {
            close();
            return;
        }
        root().animate(widgets::Property::Opacity, 0.f, FadeSeconds / static_cast<float>(interface::MenuTiming::speed()), widgets::Easing::Linear).OnDone = [this](widgets::Widget&)
        {
            close();
        };
    }

    void ModsScene::text(Field field, std::string_view value, bool localized)
    {
        if (parts::MenuRowView* const shown = view(m_Fields[field]))
        {
            shown->Label = localized ? m_Captions.render(value, true) : std::string(value);
        }
    }

    void ModsScene::legend(Field field, std::string_view label, std::string_view key, std::int32_t button)
    {
        text(field, label, true);
        widgets::Widget* const glyph = m_Fields[field]->find(parts::Prompt::GlyphName);
        if (auto* const image = glyph ? glyph->component<parts::PromptGlyph>() : nullptr)
        {
            image->Image = label.empty() || !m_Controls ? 0 : m_Controls->glyph(button, key);
        }
    }

    void ModsScene::render()
    {
        const std::vector<ModListing>& entries = m_Catalog.entries();
        for (std::size_t slot = 0; slot < MaxRows; ++slot)
        {
            const std::size_t index = m_Top + slot;
            const bool shown = slot < m_Count && index < entries.size();
            const ModListing* const entry = shown ? &entries[index] : nullptr;
            view(m_Names[slot])->Label = entry ? entry->Name : std::string();
            view(m_States[slot])->Label = entry ? m_Captions.render(entry->Runtime ? "RUNTIME" : entry->canToggle() ? (entry->Enabled ? "ON" : "OFF")
                                                                                                                    : "",
                                                                    true)
                                                : std::string();
        }
        const bool dialog = m_Dialog != Dialog::None;
        text(Title, "MODS", true);
        text(Warning, m_Pending ? "Some mod changes require a restart" : "", true);
        text(Message, m_Message);
        legend(Restart, m_Pending && !dialog ? "RESTART GAME" : "", "K:R", Commands[2].Button);
        legend(Import, dialog ? "" : "IMPORT", "K:I", Commands[1].Button);
        legend(Back, "BACK", "K:BACKSPACE", BackButton);
        legend(Confirm, "CONFIRM", "K:ENTER", ConfirmButton);
        legend(Select, dialog ? "" : m_Actions && m_Lines.size() > DetailCount ? "SCROLL"
                                                                               : "SELECT",
               "K:UP+DOWN", PadButton);
        text(Cancel, dialog ? "CANCEL" : "", true);
        text(Accept, dialog ? (m_Dialog == Dialog::Import ? "APPLY" : "RESTART") : "", true);
        for (std::size_t index = 0; index < DetailCount; ++index)
        {
            const auto field = static_cast<Field>(Detail + index);
            if (!dialog)
            {
                text(field, m_Scroll + index < m_Lines.size() ? m_Lines[m_Scroll + index] : std::string_view());
            }
            else if (index == 0)
            {
                text(field, m_Dialog == Dialog::Restart ? "Restart the game now?" : "Apply package changes?", true);
            }
            else if (index <= PreviewLines && m_PreviewPage * PreviewLines + index - 1 < m_Preview.size())
            {
                text(field, m_Preview[m_PreviewPage * PreviewLines + index - 1]);
            }
            else if (index == PreviewLines + 1 && m_Preview.size() > PreviewLines)
            {
                text(field, std::format("LEFT / RIGHT   {} / {}", m_PreviewPage + 1, (m_Preview.size() + PreviewLines - 1) / PreviewLines));
            }
            else
            {
                text(field, "");
            }
        }
        if (dialog || entries.empty())
        {
            legend(Toggle, "", "", 0);
        }
        else if (!entries[m_Index].canToggle())
        {
            legend(Toggle, "", "", 0);
            text(Toggle, "CANNOT BE DISABLED", true);
        }
        else
        {
            const Command& toggle = Commands[0];
            legend(Toggle, entries[m_Index].Enabled ? "DISABLE" : "ENABLE", m_Actions ? "K:ENTER" : "K:T", m_Actions ? ConfirmButton : toggle.Button);
        }
    }

    void ModsScene::place()
    {
        widgets::Widget& top = root();
        m_Backdrop->Size = top.Size;
        // The stage widened to the canvas's edges, as legacy inset its sides.
        const float inset = std::max(0.f, (top.Size.X - Stage.X) * 0.5f);
        const float left = ListLeft - inset;
        const float right = Stage.X + inset - EdgeMargin;
        const auto put = [](widgets::Widget* widget, const Placement& placement, float reach)
        {
            widget->Position = placement.At;
            if (parts::MenuRowView* const shown = view(widget))
            {
                shown->Scale = placement.Scale;
                shown->Idle = tinted(placement.Tint);
                shown->Right = reach - placement.At.X;
            }
        };
        const bool dialog = m_Dialog != Dialog::None;
        for (std::size_t index = 0; index < MaxRows; ++index)
        {
            const float y = ListTop + RowPitch * static_cast<float>(index);
            const bool shown = index < m_Count;
            m_Names[index]->Visible = shown;
            m_States[index]->Visible = shown;
            put(m_Names[index], { { left, y } }, StateColumn - 10.f);
            put(m_States[index], { { StateColumn, y }, 0.78f, { 0.79f, 0.93f, 0.88f } }, Column - 10.f);
        }
        put(m_Fields[Title], { { left, 31.f }, 1.45f, { 0.78f, 0.9f, 0.83f } }, right);
        for (std::size_t index = 0; index < DetailCount; ++index)
        {
            const bool heading = m_Scroll == 0 && index == 0;
            const std::array<float, 3> tint = heading ? std::array{ 0.88f, 0.96f, 0.86f } : !dialog && m_Scroll + index == 2 ? std::array{ 0.76f, 0.87f, 0.94f }
                                                                                                                             : std::array{ 1.f, 1.f, 1.f };
            put(m_Fields[Detail + index], { { Column, ListTop + DetailPitch * static_cast<float>(index) }, heading ? 1.f : 0.82f, tint }, right);
        }
        put(m_Fields[Toggle], { { LegendColumn, 336.f } }, right);
        put(m_Fields[Confirm], { { LegendColumn, 393.f }, 0.9f }, right);
        put(m_Fields[Back], { { LegendColumn, 421.f }, 0.9f }, right);
        put(m_Fields[Select], { { LegendColumn, 365.f }, 0.9f }, right);
        put(m_Fields[Import], { { left + 25.f, 393.f }, 0.9f }, Column - 10.f);
        put(m_Fields[Warning], { { left, 454.f }, 0.75f, { 2.3f, 1.55f, 0.3f } }, right);
        put(m_Fields[Message], { { left, 420.f }, 0.75f }, right);
        put(m_Fields[Restart], { { LegendColumn, 454.f }, 0.9f }, right);
        put(m_Fields[Cancel], { { Column, 305.f } }, right);
        put(m_Fields[Accept], { { Column, 332.f } }, right);
        // The selector on the focus.
        widgets::Widget* const on = focused();
        m_Selector->Visible = on != nullptr;
        if (on)
        {
            m_Selector->Position = on->Position;
            if (auto* const shape = m_Selector->component<parts::SelectorShape>())
            {
                shape->Measures.Width = (m_Focus == Focus::Row ? RowSelector - left : FieldSelector) + 2.f * shape->Measures.Inset;
            }
        }
    }
}
