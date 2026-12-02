#include "ControlSetup.hpp"
#include "OptionScenes.hpp"
#include <algorithm>
#include <blackout/OptionGroup.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/SetupOptions.hpp>

namespace ui
{
    using namespace blackout::movie;
    const blackout::ModAPI* ControlSetup::s_API{};
    ControlSetup ControlSetup::s_Instance;

    bool ControlSetup::publish(const blackout::ModAPI& api)
    {
        s_API = &api;
        static constexpr blackout::MenuPage s_Page{ tick, nullptr };
        return api.publishService("menu.page.2.controllersetup", &s_Page);
    }

    bool ControlSetup::bind(const blackout::MenuScript& script, Clip holder, unsigned focus)
    {
        m_Anchor = Clip(script.member(holder.address(), "ManuallyConfigure_Text"));
        Clip first(script.member(holder.address(), "ToggleCrouch_Text")), second(script.member(holder.address(), "InvertLook_Text"));
        if (!m_Anchor || !first || !second)
            return false;
        m_Pitch = second->Transform.Y - first->Transform.Y;
        auto last = focus;
        for (unsigned i = 0; i < 4 && last && script.member(last, "movieClip") != m_Anchor.address(); ++i)
            last = script.member(last, "buttonDown");
        if (!last || script.member(last, "movieClip") != m_Anchor.address() || m_Pitch <= 0)
            return false;
        const auto top = script.member(last, "buttonDown");
        if (!top)
            return false;
        for (std::size_t i = 0; i < m_Rows.size(); ++i)
        {
            auto& row = m_Rows[i];
            row.Handle = Clip(script.member(holder.address(), row.Name));
            if (!row.Handle)
                row.Handle = Clip(script.duplicateClip(holder.address(), "_level4.Main.TextAnim.ManuallyConfigure_Text", row.Name, std::to_string(256 + i).c_str()));
            if (!blackout::movie::character(row.Handle))
                return false;
            row.Handle->Data->Flags &= ~PlayingFlag;
            row.Caption = script.bindText(row.Handle.address(), nullptr, (std::string("$") + row.Name).c_str());
            if (!row.Caption)
                return false;
        }
        script.runActions();
        for (auto& row : m_Rows)
            if (!script.makeButton(row.Handle.address(), last) || !script.setString(row.Handle.address(), "actionSelectPage", OptionLayout::Title.Page) || !script.setMember(script.Root, row.Name, row.Handle.address()))
                return false;
        for (auto& row : m_Rows)
        {
            script.link(last, row.Handle.address());
            last = row.Handle.address();
        }
        script.link(last, top);
        m_Holder = holder;
        return true;
    }

    void ControlSetup::layout(const blackout::MenuFrame& frame)
    {
        auto& page = s_Instance;
        if (!page.m_Holder || frame.member(frame.Main, "TextAnim") != page.m_Holder.address() || frame.member(page.m_Holder.address(), page.m_Rows.front().Name) != page.m_Rows.front().Handle.address())
            return;
        for (std::size_t i = 0; i < page.m_Rows.size(); ++i)
        {
            const auto& row = page.m_Rows[i];
            row.Handle->Transform.X = page.m_Anchor->Transform.X;
            row.Handle->Transform.Y = page.m_Anchor->Transform.Y + (i + 1) * page.m_Pitch;
            std::copy_n(page.m_Anchor->Colours, std::size(page.m_Anchor->Colours), row.Handle->Colours);
        }
    }

    bool ControlSetup::tick(const blackout::MenuScript& script)
    {
        auto& page = s_Instance;
        if (script.Leaving || script.RequestedPage)
            return false;
        blackout::ServiceRef<blackout::OptionScreen> screen(*s_API, blackout::ControlSetupOptions);
        if (!screen || screen->Count != page.m_Rows.size())
            return false;
        const auto holder = Clip(script.member(script.member(script.Root, "Main"), "TextAnim"));
        const auto focus = script.member(script.member(script.Root, "MyMenu"), "mFocusButton");
        if (!holder || !focus)
            return false;
        if (page.m_Holder != holder || script.member(holder.address(), page.m_Rows.front().Name) != page.m_Rows.front().Handle.address())
            if (!page.bind(script, holder, focus))
                return false;
        for (std::size_t i = 0; i < page.m_Rows.size(); ++i)
        {
            const auto& row = page.m_Rows[i];
            script.writeText(row.Caption, screen->Row(i).Label, true);
            if (script.ConfirmPressed && focus == row.Handle.address())
            {
                static const auto s_LinksID = blackout::OptionLinks::serviceName(blackout::ControlSetupOptions);
                blackout::ServiceRef<blackout::OptionLinks> links(*s_API, s_LinksID.c_str());
                return !links || !OptionScenes::openSetup(links->target(i), "ControllerSetup", row.Name);
            }
        }
        return false;
    }
}
