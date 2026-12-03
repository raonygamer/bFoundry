#include "RootOptions.hpp"
#include "../animation/MenuAnimation.hpp"
#include "FullscreenScenes.hpp"
#include "OptionScenes.hpp"
#include "SharedCategories.hpp"
#include <algorithm>
#include <blackout/MenuNavigation.hpp>
#include <blackout/RetailMenuRequest.hpp>
#include <blackout/RetailOptionRows.hpp>
#include <blackout/ServiceDirectory.hpp>
#include <blackout/ServiceRef.hpp>

namespace ui
{
    using namespace blackout::movie;
    RootOptions RootOptions::s_Instance;

    bool RootOptions::publish(const blackout::ModAPI& api)
    {
        s_Instance.m_API = &api;
        static constexpr blackout::MenuPage s_Title{ [](const blackout::MenuScript& s)
        {
            return s_Instance.tick(s, OptionLayout::Title);
        }, nullptr };
        static constexpr blackout::MenuPage s_Pause{ [](const blackout::MenuScript& s)
        {
            return s_Instance.tick(s, OptionLayout::Pause);
        }, nullptr };
        return api.publishService("menu.page.2.optionsmenuxbox", &s_Title) && api.publishService("menu.page.2.pausemenuoptionxbox", &s_Pause);
    }

    void RootOptions::commit(const blackout::MenuFrame& frame)
    {
        if (s_Instance.current(frame))
            s_Instance.place(frame);
    }

    bool RootOptions::bind(const blackout::MenuScript& script, Clip holder, Clip anchor, const OptionLayout& layout)
    {
        const auto first = script.member(script.Root, layout.FirstButton);
        auto prev = script.member(first, "buttonUp");
        if (!first || !prev)
            return false;
        auto links = OptionsEntries::available(*m_API, layout.Page);
        std::vector<Clip> buttons;
        for (std::size_t i = 0; i < links.size(); ++i)
        {
            const auto name = "BO_Option" + std::to_string(i);
            Clip clip(script.member(holder.address(), name.c_str()));
            if (!clip)
                clip = Clip(script.duplicateClip(holder.address(), layout.SourceClip, name.c_str(), std::to_string(256 + i).c_str()));
            if (!blackout::movie::character(clip))
                return false;
            clip->Data->Flags &= ~PlayingFlag;
            const auto field = script.bindText(clip.address(), nullptr, ("$" + name).c_str());
            if (!field)
                return false;
            script.writeText(field, links[i].Title.c_str(), true);
            buttons.push_back(clip);
        }

        struct MovedRow
        {
            Clip Button, Label, Value;
        };

        std::vector<MovedRow> moved;
        std::vector<Clip> labels;
        for (const auto& link : links)
        {
            blackout::ServiceRef<blackout::RetailOptionRows> group(*m_API, blackout::RetailOptionRows::serviceName(layout.Page, link.Screen.c_str()).c_str());
            if (!group)
                continue;
            for (std::size_t i = 0; i < group->Count; ++i)
            {
                const auto& spec = group->Rows[i];
                const auto label = script.member(holder.address(), spec.Label);
                MovedRow row{ Clip(layout.buttonFor(script, spec.Button, label)), Clip(label), Clip(spec.Value ? script.member(holder.address(), spec.Value) : 0) };
                if (!row.Button || !row.Label || (spec.Value && !row.Value) || script.member(row.Button.address(), "movieClip") != row.Label.address())
                    return false;
                moved.push_back(row);
                labels.push_back(row.Label);
            }
        }
        const auto leading = static_cast<std::size_t>(std::ranges::count_if(links, [](const OptionsLink& link)
        {
            return link.Order < 0;
        }));
        OptionsViewport viewport;
        if (!viewport.bind(script, holder, layout.Holder != nullptr, buttons, leading, labels))
            return false;
        script.runActions();
        for (std::size_t i = 0; i < links.size(); ++i)
            if (!script.makeButton(buttons[i].address(), first) || !script.setString(buttons[i].address(), "actionSelectPage", layout.Page))
                return false;
        for (const auto& row : moved)
        {
            script.link(script.member(row.Button.address(), "buttonUp"), script.member(row.Button.address(), "buttonDown"));
            showClip(row.Label, false);
            if (row.Value)
                showClip(row.Value, false);
        }
        prev = script.member(first, "buttonUp");
        auto append = [&](std::span<const Clip> group)
        {
            for (auto clip : group)
            {
                script.link(prev, clip.address());
                prev = clip.address();
            }
        };
        const std::span ring(buttons);
        append(ring.subspan(leading));
        append(ring.first(leading));
        script.link(prev, first);
        m_Layout = &layout;
        m_Holder = holder;
        m_Anchor = anchor;
        m_Links = std::move(links);
        m_Buttons = std::move(buttons);
        m_Viewport = std::move(viewport);
        if (auto it = std::ranges::find(m_Links, m_Return, &OptionsLink::Screen); it != m_Links.end())
        {
            const auto target = m_Buttons[it - m_Links.begin()];
            m_Viewport.place(target);
            script.setFocus(target.address());
        }
        else if (!m_RetailReturn.empty())
        {
            const auto label = script.member(holder.address(), m_RetailReturn.c_str());
            auto target = first;
            for (std::size_t i = 0; label && target && i < layout.Stock.size() + m_Buttons.size(); ++i)
            {
                if (script.member(target, "movieClip") == label)
                {
                    m_Viewport.place(Clip(label));
                    script.setFocus(target);
                    break;
                }
                target = script.member(target, "buttonDown");
                if (target == first)
                    break;
            }
        }
        else if (leading && script.member(script.member(script.Root, "MyMenu"), "mFocusButton") == first)
        {
            m_Viewport.place(m_Buttons.front());
            script.setFocus(m_Buttons.front().address());
        }
        m_Return.clear();
        m_RetailReturn.clear();
        return true;
    }

    bool RootOptions::current(const blackout::MenuFrame& frame) const
    {
        return m_Layout && (m_Layout->Holder ? frame.member(frame.Main, m_Layout->Holder) : frame.Main) == m_Holder.address() && frame.member(m_Holder.address(), m_Layout->Anchor) == m_Anchor.address() && (m_Links.empty() || frame.member(m_Holder.address(), "BO_Option0") == m_Buttons.front().address());
    }

    void RootOptions::place(const blackout::MenuFrame& frame)
    {
        const auto focus = frame.member(frame.member(frame.Root, "MyMenu"), "mFocusButton");
        m_Viewport.place(Clip(frame.member(focus, "movieClip")));
    }

    bool RootOptions::layout(const blackout::MenuFrame& frame, RowReveal& reveal)
    {
        if (!s_Instance.current(frame))
            return false;
        auto& self = s_Instance;
        self.place(frame);
        const bool title = self.m_Layout->Holder != nullptr;
        reveal.update(frame, self.m_Holder, title, self.m_Viewport.visible(), title ? 9 : -1, 1.f, false, title, self.m_Viewport.authoredRows());
        return true;
    }

    bool RootOptions::tick(const blackout::MenuScript& script, const OptionLayout& layout)
    {
        if (OptionScenes::active() || script.Leaving || script.RequestedPage)
            return false;
        auto main = script.member(script.Root, "Main");
        Clip holder(layout.Holder ? script.member(main, layout.Holder) : main);
        Clip anchor(script.member(holder.address(), layout.Anchor));
        const auto first = script.member(script.Root, layout.FirstButton);
        if (!anchor || !first || !script.member(first, "buttonUp"))
            return false;
        blackout::ServiceRef<blackout::ServiceDirectory> directory(*m_API, blackout::ServiceDirectoryService);
        const auto revision = directory ? directory->revision() : 0;
        if (m_Holder != holder || anchor != m_Anchor || (!m_Links.empty() && script.member(holder.address(), "BO_Option0") != m_Buttons.front().address()))
        {
            if (!bind(script, holder, anchor, layout))
                return false;
            m_Revision = revision;
        }
        else if (m_Revision != revision)
        {
            m_Revision = revision;
            if (m_Links != OptionsEntries::available(*m_API, layout.Page))
                if (auto request = *retail::MenuRequest::Current)
                    return request->open(layout.Page);
        }
        const auto focus = script.member(script.member(script.Root, "MyMenu"), "mFocusButton");
        m_Viewport.place(Clip(script.member(focus, "movieClip")));
        if (script.Input == blackout::menu::Up || script.Input == blackout::menu::Down)
        {
            auto next = script.member(focus, script.Input == blackout::menu::Up ? "buttonUp" : "buttonDown");
            m_Viewport.prepare(Clip(script.member(next, "movieClip")));
            MenuAnimation::invalidateLayout();
        }
        if (script.Input == blackout::menu::Back)
            m_RetailReturn.clear();
        if (script.ConfirmPressed)
        {
            auto selected = std::ranges::find(m_Buttons, Clip(focus));
            if (selected != m_Buttons.end())
            {
                const auto& screen = m_Links[selected - m_Buttons.begin()].Screen;
                if (SharedCategories::empty(screen.c_str()))
                {
                    script.playErrorSound();
                    return true;
                }
                blackout::ServiceRef<blackout::MenuNavigation> nav(*m_API, blackout::MenuNavigationService);
                if (!FullscreenScenes::open(screen.c_str(), layout, script) && (!nav || !nav->follow(screen.c_str(), layout.Page)))
                    return true;
                m_Return = screen;
            }
            else
            {
                const auto label = script.member(focus, "movieClip");
                for (auto name : layout.Stock)
                    if (name && label && script.member(holder.address(), name) == label)
                    {
                        m_RetailReturn = name;
                        break;
                    }
            }
        }
        return false;
    }
}
