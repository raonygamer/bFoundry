#include <blackout/ui/mods/ModBrowser.hpp>

#include <blackout/i18n/Internationalization.hpp>
#include <blackout/mods/ModImports.hpp>
#include <blackout/mods/ModManager.hpp>
#include <blackout/ui/ClipGeometry.hpp>
#include <blackout/ui/MenuScript.hpp>

#include <brunner/Presentation.hpp>

#include <algorithm>
#include <format>

namespace blackout::ui::mods
{
    namespace
    {
        using fixes::layout::MenuInput;
        using enum BrowserView::Field;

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
    }

    ModBrowser::ModBrowser(i18n::Internationalization& texts, blackout::mods::ModManager& manager, blackout::mods::ModImports& imports, brunner::Presentation* presentation) :
        m_Manager(manager),
        m_Imports(imports),
        m_Presentation(presentation),
        m_View(texts.gameText(), texts.captions())
    {
    }

    void ModBrowser::refresh()
    {
        m_Catalog.refresh(m_Manager);
        m_Revision = m_Manager.revision();
        m_Pending = m_Manager.restartPending();
        m_Refresh = false;
        const std::size_t count = m_Catalog.entries().size();
        m_Top = std::min(m_Top, count > BrowserView::MaxRows ? count - BrowserView::MaxRows : 0);
        focus(count != 0 ? std::min(m_Index, count - 1) : 0);
    }

    void ModBrowser::focus(std::size_t index)
    {
        m_Index = index;
        m_Lines = m_Catalog.details(index);
        m_Scroll = 0;
    }

    bool ModBrowser::build(const options::SceneMovie& movie, MenuScript& script)
    {
        m_Top = m_Index = m_Scroll = m_PreviewPage = m_ActionSlot = 0;
        m_Actions = m_ConfirmRelease = false;
        m_Preview.clear();
        m_Message.clear();
        // A key held as the page opens does not count until let go.
        m_Held.fill(true);
        m_Dialog = Dialog::None;
        if (m_Controls)
        {
            for (const GPointer<apt::CIH> field : m_Glyphs)
            {
                m_Controls->hideGlyph(field);
            }
        }
        m_Glyphs.clear();
        refresh();
        if (!m_View.build(movie, script, m_Catalog.entries().size()))
        {
            return false;
        }
        render();
        return true;
    }

    bool ModBrowser::input(MenuScript& script, MenuInput input)
    {
        const GPointer<apt::Value> focused = MenuScript::focus();
        std::size_t slot = m_View.slot(focused);
        std::array<bool, 3> pressed{};
        for (std::size_t index = 0; index < Commands.size(); ++index)
        {
            const bool held = m_Controls && m_Controls->held(Commands[index].Key, Commands[index].Button);
            pressed[index] = held && !m_Held[index];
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
            m_View.resize(script, m_Catalog.entries().size());
        }
        if (!m_Actions && m_Dialog == Dialog::None && slot < m_View.count() && m_Index != m_Top + slot)
        {
            focus(m_Top + slot);
        }
        bool consumed = false;
        if (m_Dialog == Dialog::None && pressed[1])
        {
            m_Imports.choose();
            consumed = true;
        }
        if (m_Dialog == Dialog::None)
        {
            m_Preview = m_Imports.preview();
            if (!m_Preview.empty() || (m_Pending && pressed[2]))
            {
                m_Dialog = m_Preview.empty() ? Dialog::Restart : Dialog::Import;
                m_PreviewPage = 0;
                script.setFocus(m_View.field(Cancel).as<apt::Value>());
                script.playChange();
                consumed = true;
            }
        }
        if (!consumed)
        {
            if (m_Dialog != Dialog::None)
            {
                consumed = confirm(script, input, focused);
            }
            else if (m_ConfirmRelease && input == MenuInput::Confirm)
            {
                consumed = true;
            }
            else
            {
                m_ConfirmRelease = false;
                if (m_Actions)
                {
                    slot = m_ActionSlot;
                }
                if (slot < m_View.count())
                {
                    consumed = navigate(script, input, slot, pressed[0]);
                }
            }
        }
        render();
        return consumed;
    }

    bool ModBrowser::navigate(MenuScript& script, MenuInput input, std::size_t slot, bool quick)
    {
        const std::vector<ModListing>& entries = m_Catalog.entries();
        if (entries.empty())
        {
            return false;
        }
        const ModListing& entry = entries[m_Index];
        const bool confirmed = input == MenuInput::Confirm;
        if (quick || (confirmed && m_Actions))
        {
            if (entry.canToggle() && m_Manager.setEnabled(entry.UUID, !entry.Enabled))
            {
                refresh();
                script.playChange();
            }
            return true;
        }
        if (confirmed)
        {
            m_ActionSlot = slot;
            m_Actions = true;
            if (entry.canToggle())
            {
                script.setFocus(m_View.field(Toggle).as<apt::Value>());
            }
            script.playChange();
            return true;
        }
        if (input == MenuInput::Back && m_Actions)
        {
            m_Actions = false;
            m_Scroll = 0;
            script.setFocus(m_View.button(slot));
            script.playChange();
            return true;
        }
        const bool down = input == MenuInput::Down;
        if (!down && input != MenuInput::Up)
        {
            return false;
        }
        if (m_Actions)
        {
            // Scrolls the details.
            const std::size_t most = m_Lines.size() > BrowserView::DetailCount ? m_Lines.size() - BrowserView::DetailCount : 0;
            const std::size_t next = down ? std::min(most, m_Scroll + 1) : (m_Scroll != 0 ? m_Scroll - 1 : 0);
            if (next != m_Scroll)
            {
                m_Scroll = next;
                script.playChange();
            }
            return true;
        }
        // Within the rows shown, the page's movie moves the focus.
        if ((down && slot + 1 < m_View.count()) || (!down && slot != 0))
        {
            return false;
        }
        if (entries.size() == 1)
        {
            return true;
        }
        // Past either end, the list scrolls, round from the last to the first.
        const std::size_t next = down ? (m_Index + 1) % entries.size() : (m_Index != 0 ? m_Index - 1 : entries.size() - 1);
        m_Top = std::clamp(m_Top, next >= m_View.count() ? next + 1 - m_View.count() : 0, next);
        const GPointer<apt::Value> target = m_View.button(next - m_Top);
        if (target != m_View.button(slot))
        {
            script.setFocus(target);
        }
        focus(next);
        script.playChange();
        return true;
    }

    bool ModBrowser::confirm(MenuScript& script, MenuInput input, GPointer<apt::Value> focused)
    {
        const bool confirmed = input == MenuInput::Confirm;
        const bool accept = confirmed && focused == m_View.field(Accept).as<apt::Value>();
        if (accept || input == MenuInput::Back || (confirmed && focused == m_View.field(Cancel).as<apt::Value>()))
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
            m_ConfirmRelease = true;
            const bool toggles = m_Actions && m_Index < m_Catalog.entries().size() && m_Catalog.entries()[m_Index].canToggle();
            script.setFocus(toggles ? m_View.field(Toggle).as<apt::Value>() : m_View.button(m_Index - m_Top));
            script.playChange();
        }
        else if (input == MenuInput::Down || input == MenuInput::Up)
        {
            const GPointer<apt::Value> target = m_View.field(input == MenuInput::Down ? Accept : Cancel).as<apt::Value>();
            if (target != focused)
            {
                script.setFocus(target);
                script.playChange();
            }
        }
        else if (m_Dialog == Dialog::Import && (input == MenuInput::Left || input == MenuInput::Right))
        {
            std::size_t page = m_PreviewPage;
            if (input == MenuInput::Left && page != 0)
            {
                --page;
            }
            if (input == MenuInput::Right && (page + 1) * PreviewLines < m_Preview.size())
            {
                ++page;
            }
            if (page != m_PreviewPage)
            {
                m_PreviewPage = page;
                script.playChange();
            }
        }
        return true;
    }

    bool ModBrowser::restart()
    {
        if (!m_Presentation)
        {
            return false;
        }
        m_Presentation->requestRestart();
        return true;
    }

    void ModBrowser::legend(BrowserView::Field field, std::string_view label, std::string_view key, std::int32_t button)
    {
        m_View.text(field, label, true);
        if (!m_Controls)
        {
            return;
        }
        const GPointer<apt::CIH> clip = m_View.field(field);
        if (label.empty())
        {
            m_Controls->hideGlyph(clip);
            std::erase(m_Glyphs, clip);
            return;
        }
        m_Controls->showGlyph(clip, button, std::string(key));
        if (std::ranges::find(m_Glyphs, clip) == m_Glyphs.end())
        {
            m_Glyphs.push_back(clip);
        }
    }

    void ModBrowser::render()
    {
        const std::vector<ModListing>& entries = m_Catalog.entries();
        for (std::size_t slot = 0; slot < m_View.count(); ++slot)
        {
            const std::size_t index = m_Top + slot;
            if (index < entries.size())
            {
                const ModListing& entry = entries[index];
                m_View.row(slot, entry.Name, entry.Runtime ? "RUNTIME" : entry.canToggle() ? (entry.Enabled ? "ON" : "OFF")
                                                                                           : "");
            }
            else
            {
                m_View.row(slot, "", "");
            }
        }
        const bool dialog = m_Dialog != Dialog::None;
        m_View.text(Title, "MODS", true);
        m_View.text(Warning, m_Pending ? "Some mod changes require a restart" : "", true);
        m_View.text(Message, m_Message);
        legend(Restart, m_Pending && !dialog ? "RESTART GAME" : "", "K:R", 4);
        legend(Import, dialog ? "" : "IMPORT", "K:I", 2);
        legend(Back, "BACK", "K:BACKSPACE", 1);
        legend(Confirm, "CONFIRM", "K:ENTER", 0);
        legend(Select, dialog ? "" : m_Actions && m_Lines.size() > BrowserView::DetailCount ? "SCROLL"
                                                                                            : "SELECT",
               "K:UP+DOWN", 8);
        m_View.text(Cancel, dialog ? "CANCEL" : "", true);
        m_View.text(Accept, dialog ? (m_Dialog == Dialog::Import ? "APPLY" : "RESTART") : "", true);
        for (std::size_t index = 0; index < BrowserView::DetailCount; ++index)
        {
            const auto field = static_cast<BrowserView::Field>(Detail + index);
            if (!dialog)
            {
                m_View.text(field, m_Scroll + index < m_Lines.size() ? m_Lines[m_Scroll + index] : std::string_view());
            }
            else if (index == 0)
            {
                m_View.text(field, m_Dialog == Dialog::Restart ? "Restart the game now?" : "Apply package changes?", true);
            }
            else if (index <= PreviewLines && m_PreviewPage * PreviewLines + index - 1 < m_Preview.size())
            {
                m_View.text(field, m_Preview[m_PreviewPage * PreviewLines + index - 1]);
            }
            else if (index == 8 && m_Preview.size() > PreviewLines)
            {
                m_View.text(field, std::format("LEFT / RIGHT   {} / {}", m_PreviewPage + 1, (m_Preview.size() + PreviewLines - 1) / PreviewLines));
            }
            else
            {
                m_View.text(field, "");
            }
        }
        if (dialog || entries.empty())
        {
            legend(Toggle, "", "", 0);
        }
        else if (!entries[m_Index].canToggle())
        {
            legend(Toggle, "", "", 0);
            m_View.text(Toggle, "CANNOT BE DISABLED", true);
        }
        else
        {
            legend(Toggle, entries[m_Index].Enabled ? "DISABLE" : "ENABLE", m_Actions ? "K:ENTER" : "K:T", m_Actions ? 0 : 3);
        }
    }

    void ModBrowser::layout(const animation::MenuFrame& frame, options::SceneRows& rows)
    {
        m_View.layout(frame, rows, ClipGeometry::stageInset(), m_Dialog != Dialog::None, m_Scroll);
    }
}
