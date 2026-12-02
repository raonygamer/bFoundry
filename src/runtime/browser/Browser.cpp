#include "Browser.hpp"
#include "runtime/mods/menu/ModManagement.hpp"
#include "ui/flash/MenuFont.hpp"
#include "ui/flash/StageGeometry.hpp"
#include <algorithm>
#include <blackout/MenuNavigation.hpp>
#include <blackout/MenuSurface.hpp>
#include <blackout/OptionsEntry.hpp>
#include <blackout/ServiceRef.hpp>

namespace runtime
{
    namespace
    {
        template <class T>
        const T* host(const blackout::ModAPI& api, const char* name)
        {
            blackout::ServiceRef<T> lease(api, name);
            return lease ? &*lease : nullptr;
        }

        constexpr char s_Screen[] = "blackout-runtime.browser.1";
        constexpr std::size_t s_PreviewLines = 7;
    }

    Browser Browser::s_Instance;

    bool Browser::publish(const blackout::ModAPI& api)
    {
        if (!blackout::bindGuestMemory(api))
            return false;
        auto& b = s_Instance;
        b.m_Manager = &mods::ModManagement::service();
        b.m_Import = &mods::ModManagement::imports();
        b.m_Stage = &ui::StageGeometry::service();
        b.m_Font = &ui::MenuFont::service();
        b.m_Glyphs = host<blackout::MenuGlyphs>(api, blackout::MenuGlyphsService);
        b.m_Controller = host<blackout::GamepadHardware>(api, blackout::GamepadHardwareService);
        b.m_Keyboard = host<blackout::KeyboardHardware>(api, blackout::KeyboardHardwareService);
        b.m_Ports = host<blackout::InputPolling>(api, blackout::InputPollingService);
        b.m_Pointer = host<blackout::PointerInput>(api, blackout::PointerInputService);
        b.m_Directory = host<blackout::ServiceDirectory>(api, blackout::ServiceDirectoryService);
        if (!b.m_Manager || !b.m_Import || !b.m_Stage || !b.m_Font || !b.m_Glyphs || !b.m_Controller || !b.m_Keyboard || !b.m_Ports || !b.m_Pointer || !b.m_Directory)
            return false;
        static constexpr blackout::FullscreenPage s_Page{
            [](const auto& l, const auto& s)
        {
            return s_Instance.open(l, s);
        },
            [](const auto& s)
        {
            return s_Instance.tick(s);
        },
            [](const auto& f, auto& rows)
        {
            auto& b = s_Instance;
            b.m_View.layout(f, rows, *b.m_Stage, b.m_Font->horizontalInset(), b.m_Actions, b.m_Dialog != Dialog::None, b.m_Scroll);
        },
            [](std::uint32_t clip)
        {
            return s_Instance.m_View.legend(clip);
        }
        };
        static constexpr blackout::OptionsEntry s_Entry{ "MODS", s_Screen, 1000 };
        return api.publishService(blackout::FullscreenPage::serviceName(s_Screen).c_str(), &s_Page) && api.publishService((std::string(blackout::OptionsEntryPrefix) + "blackout-runtime").c_str(), &s_Entry);
    }

    void Browser::write(void* context, const char* line)
    {
        static_cast<std::string*>(context)->assign(line ? line : "");
    }

    void Browser::refresh()
    {
        m_Catalog.refresh(*m_Manager);
        m_Revision = m_Directory->revision();
        m_Pending = m_Manager->requiresRestart();
        m_Refresh = false;
        const auto count = m_Catalog.entries().size();
        m_Top = std::min(m_Top, count > BrowserView::MaxRows ? count - BrowserView::MaxRows : 0);
        focus(count ? std::min(m_Index, count - 1) : 0);
    }

    void Browser::focus(std::size_t index)
    {
        m_Index = index;
        m_Lines = m_Catalog.details(index);
        m_Scroll = 0;
    }

    bool Browser::open(const blackout::FullscreenMovie& movie, const blackout::MenuScript& s)
    {
        m_Top = m_Index = m_Scroll = m_PreviewPage = m_ActionSlot = 0;
        m_Actions = m_ConfirmRelease = false;
        m_Preview.clear();
        m_Message.clear();
        m_Held.fill(true);
        m_Dialog = Dialog::None;
        refresh();
        if (!m_View.build(movie, s, m_Catalog.entries().size()))
            return false;
        render(s);
        return true;
    }

    const char* Browser::icon(const char* key, int button) const
    {
        return m_Pointer->keyboardActive() ? key : button == 8 ? "xbox-dpad-ud"
                                                               : m_Controller->prompt(button).Icon;
    }

    bool Browser::tick(const blackout::MenuScript& s)
    {
        const auto focused = s.member(s.member(s.Root, "MyMenu"), "mFocusButton");
        auto slot = m_View.slot(focused);
        const auto pad = m_Ports->read(0).Physical;
        std::array<bool, 3> pressed{};
        const std::array<bool, 3> held{ m_Keyboard->held('T') || pad.Analog[3] > 32, m_Keyboard->held('I') || pad.Analog[2] > 32, m_Keyboard->held('R') || pad.Analog[4] > 32 };
        for (std::size_t i = 0; i < held.size(); ++i) pressed[i] = held[i] && !m_Held[i];
        m_Held = held;
        m_Import->poll(this, [](void* ctx, const char* message)
        {
            auto& b = *static_cast<Browser*>(ctx);
            b.m_Message = message;
            b.m_Refresh = true;
        });
        if (m_Refresh || m_Directory->revision() != m_Revision || m_Pending != m_Manager->requiresRestart())
        {
            refresh();
            m_View.resize(s, m_Catalog.entries().size());
        }
        if (!m_Actions && m_Dialog == Dialog::None && slot < m_View.count() && m_Index != m_Top + slot)
            focus(m_Top + slot);
        bool consumed = false;
        if (m_Dialog == Dialog::None && pressed[1])
        {
            m_Import->choose(&m_Message, write);
            consumed = true;
        }
        if (m_Dialog == Dialog::None)
        {
            m_Import->preview(&m_Preview, [](void* c, const char* line)
            {
                static_cast<std::vector<std::string>*>(c)->emplace_back(line);
            });
            if (!m_Preview.empty() || (m_Pending && pressed[2]))
            {
                m_Dialog = m_Preview.empty() ? Dialog::Restart : Dialog::Import;
                m_PreviewPage = 0;
                s.setFocus(m_View.field(BrowserView::Cancel));
                s.changeSound();
                consumed = true;
            }
        }
        if (!consumed)
        {
            if (m_Dialog != Dialog::None)
                consumed = confirm(s, focused);
            else if (m_ConfirmRelease && s.ConfirmPressed)
                consumed = true;
            else
            {
                m_ConfirmRelease = false;
                if (m_Actions)
                    slot = m_ActionSlot;
                if (slot < m_View.count())
                    consumed = navigate(s, slot, pressed[0]);
            }
        }
        render(s);
        return consumed;
    }

    bool Browser::navigate(const blackout::MenuScript& s, std::size_t slot, bool quick)
    {
        const auto& entries = m_Catalog.entries();
        if (entries.empty())
            return false;
        const auto& entry = entries[m_Index];
        if (quick || (s.ConfirmPressed && m_Actions))
        {
            if (entry.canToggle() && m_Manager->setEnabled(entry.UUID.c_str(), !entry.Enabled))
            {
                refresh();
                s.changeSound();
            }
            return true;
        }
        if (s.ConfirmPressed)
        {
            m_ActionSlot = slot;
            m_Actions = true;
            if (entry.canToggle())
                s.setFocus(m_View.field(BrowserView::Toggle));
            s.changeSound();
            return true;
        }
        if (s.Input == blackout::menu::Back && m_Actions)
        {
            m_Actions = false;
            m_Scroll = 0;
            s.setFocus(m_View.button(slot));
            s.changeSound();
            return true;
        }
        const bool down = s.Input == blackout::menu::Down;
        if (!down && s.Input != blackout::menu::Up)
            return false;
        if (m_Actions)
        {
            const auto max = m_Lines.size() > BrowserView::DetailCount ? m_Lines.size() - BrowserView::DetailCount : 0;
            const auto next = down ? std::min(max, m_Scroll + 1) : (m_Scroll ? m_Scroll - 1 : 0);
            if (next != m_Scroll)
            {
                m_Scroll = next;
                s.changeSound();
            }
            return true;
        }
        if ((down && slot + 1 < m_View.count()) || (!down && slot))
            return false;
        if (entries.size() == 1)
            return true;
        const auto next = down ? (m_Index + 1) % entries.size() : (m_Index ? m_Index - 1 : entries.size() - 1);
        m_Top = std::clamp(m_Top, next >= m_View.count() ? next + 1 - m_View.count() : 0, next);
        const auto target = m_View.button(next - m_Top);
        if (target != m_View.button(slot))
            s.setFocus(target);
        focus(next);
        s.changeSound();
        return true;
    }

    bool Browser::confirm(const blackout::MenuScript& s, std::uint32_t focused)
    {
        const bool accept = s.ConfirmPressed && focused == m_View.field(BrowserView::Accept);
        if (accept || s.Input == blackout::menu::Back || (s.ConfirmPressed && focused == m_View.field(BrowserView::Cancel)))
        {
            if (m_Dialog == Dialog::Import)
            {
                m_Import->finish(accept, &m_Message, write);
                refresh();
            }
            else if (accept && !m_Manager->restart())
                m_Message = "Could not restart the game";
            m_Dialog = Dialog::None;
            m_Preview.clear();
            m_ConfirmRelease = true;
            const auto clip = m_Actions && m_Index < m_Catalog.entries().size() && m_Catalog.entries()[m_Index].canToggle() ? m_View.field(BrowserView::Toggle) : m_View.button(m_Index - m_Top);
            s.setFocus(clip);
            s.changeSound();
        }
        else if (s.Input == blackout::menu::Down || s.Input == blackout::menu::Up)
        {
            const auto dest = m_View.field(s.Input == blackout::menu::Down ? BrowserView::Accept : BrowserView::Cancel);
            if (dest != focused)
            {
                s.setFocus(dest);
                s.changeSound();
            }
        }
        else if (m_Dialog == Dialog::Import && (s.Input == blackout::menu::Left || s.Input == blackout::menu::Right))
        {
            auto page = m_PreviewPage;
            if (s.Input == blackout::menu::Left && page)
                --page;
            if (s.Input == blackout::menu::Right && (page + 1) * s_PreviewLines < m_Preview.size())
                ++page;
            if (page != m_PreviewPage)
            {
                m_PreviewPage = page;
                s.changeSound();
            }
        }
        return true;
    }

    void Browser::render(const blackout::MenuScript& s)
    {
        using enum BrowserView::Field;
        const auto& entries = m_Catalog.entries();
        for (std::size_t i = 0; i < m_View.count(); ++i)
        {
            const auto index = m_Top + i;
            if (index < entries.size())
                m_View.row(s, i, entries[index].Name.c_str(), entries[index].canToggle() ? (entries[index].Enabled ? "ON" : "OFF") : "");
            else
                m_View.row(s, i, "", "");
        }
        const auto legend = [&](auto field, const char* label, const char* key, int pad)
        {
            m_View.legend(s, *m_Glyphs, field, label, icon(key, pad));
        };
        const bool dialog = m_Dialog != Dialog::None;
        m_View.text(s, Title, "MODS", true);
        m_View.text(s, Warning, m_Pending ? "Some mod changes require a restart" : "", true);
        m_View.text(s, Message, m_Message.c_str());
        legend(Restart, m_Pending && !dialog ? "RESTART GAME" : "", "K:R", 4);
        legend(Import, dialog ? "" : "IMPORT", "K:I", 2);
        legend(Back, "BACK", "K:BACKSPACE", 1);
        legend(Confirm, "CONFIRM", "K:ENTER", 0);
        legend(Select, dialog ? "" : m_Actions && m_Lines.size() > BrowserView::DetailCount ? "SCROLL"
                                                                                            : "SELECT",
               "K:LURD", 8);
        m_View.text(s, Cancel, dialog ? "CANCEL" : "", true);
        m_View.text(s, Accept, dialog ? (m_Dialog == Dialog::Import ? "APPLY" : "RESTART") : "", true);
        for (std::size_t i = 0; i < BrowserView::DetailCount; ++i)
        {
            const auto field = static_cast<BrowserView::Field>(Detail + i);
            if (!dialog)
                m_View.text(s, field, m_Scroll + i < m_Lines.size() ? m_Lines[m_Scroll + i].c_str() : "");
            else if (!i)
                m_View.text(s, field, m_Dialog == Dialog::Restart ? "Restart the game now?" : "Apply package changes?", true);
            else if (i <= s_PreviewLines && m_PreviewPage * s_PreviewLines + i - 1 < m_Preview.size())
                m_View.text(s, field, m_Preview[m_PreviewPage * s_PreviewLines + i - 1].c_str());
            else if (i == 8 && m_Preview.size() > s_PreviewLines)
                m_View.text(s, field, ("LEFT / RIGHT   " + std::to_string(m_PreviewPage + 1) + " / " + std::to_string((m_Preview.size() + s_PreviewLines - 1) / s_PreviewLines)).c_str());
            else
                m_View.text(s, field, "");
        }
        if (dialog || entries.empty())
            m_View.text(s, Toggle, "");
        else if (!entries[m_Index].canToggle())
            m_View.text(s, Toggle, "CANNOT BE DISABLED", true);
        else
            legend(Toggle, entries[m_Index].Enabled ? "DISABLE" : "ENABLE", m_Actions ? "K:ENTER" : "K:T", m_Actions ? 0 : 3);
    }
}
