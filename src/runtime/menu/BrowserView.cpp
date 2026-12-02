#include "BrowserView.hpp"
#include <algorithm>
#include <cstdio>

namespace runtime
{
    using namespace blackout::movie;

    bool BrowserView::retained(Clip clip) const
    {
        const auto has = [clip](const TextClip& item)
        {
            return item.Handle == clip;
        };
        return std::ranges::any_of(m_Names, has) || std::ranges::any_of(m_Values, has) || std::ranges::any_of(m_Fields, has);
    }

    bool BrowserView::build(const blackout::FullscreenMovie& scene, const blackout::MenuScript& s, std::size_t count)
    {
        *this = {};
        m_Title = scene.Holder != nullptr;
        m_Main = Clip(s.member(s.Root, "Main"));
        m_Holder = m_Title ? Clip(s.member(m_Main.address(), scene.Holder)) : m_Main;
        m_Anchor = Clip(s.member(m_Holder.address(), scene.Anchor));
        m_Selector = Clip(s.member(m_Main.address(), "ButtonSelector"));
        const auto menu = s.member(s.Root, "MyMenu"), like = s.member(s.Root, scene.FirstButton);
        const auto select = s.method(like, "Select");
        if (!m_Holder || !m_Anchor || !menu || !select || !m_Selector)
            return false;
        m_Count = std::clamp(count, std::size_t{ 1 }, MaxRows);
        auto copy = [&](TextClip& out, const char* prefix, std::size_t index, int depth)
        {
            const auto name = std::string(prefix) + std::to_string(index);
            out.Handle = Clip(s.member(m_Holder.address(), name.c_str()));
            if (!out.Handle)
                out.Handle = Clip(s.duplicateClip(m_Holder.address(), scene.SourceClip, name.c_str(), std::to_string(depth).c_str()));
            if (!blackout::movie::character(out.Handle))
                return false;
            out.Handle->Data->Flags &= ~PlayingFlag;
            out.Text = s.bindText(out.Handle.address(), nullptr, ("$" + name).c_str());
            return bool(out.Text);
        };
        for (std::size_t i = 0; i < MaxRows; ++i)
        {
            if (!copy(m_Names[i], "BO_ModName", i, 256 + i) || !copy(m_Values[i], "BO_ModState", i, 272 + i))
                return false;
            m_Handles[i] = m_Names[i].Handle.address();
        }
        for (std::size_t i = 0; i < FieldCount; ++i)
        {
            auto& item = m_Fields[i];
            if (i == Confirm || i == Back)
            {
                item.Handle = Clip(s.member(m_Main.address(), i == Confirm ? "ConfirmPrompt" : "BackPrompt"));
                if (item.Handle)
                    item.Text = s.bindText(s.member(item.Handle.address(), "Text"), nullptr, ("$BO_ModLegend" + std::to_string(i)).c_str());
            }
            if (!item.Text && !copy(item, "BO_ModField", i, 288 + i))
                return false;
        }
        s.runActions();
        auto button = [&](std::uint32_t clip)
        {
            return s.makeButton(clip, like) && s.setMember(clip, "actionSelectFunction", select);
        };
        for (std::size_t i = 0; i < MaxRows; ++i)
        {
            if (!button(m_Handles[i]))
                return false;
            if (i)
                s.link(m_Handles[i - 1], m_Handles[i]);
        }
        for (auto i : { Toggle, Cancel, Accept })
            if (!button(field(i)))
                return false;
        if (!s.setMember(menu, "mfuncFunctionBack", 0) || !s.setString(menu, "mstrPageBack", scene.Page))
            return false;
        const auto panel = childAtDepth(m_Main, scene.BackdropDepth);
        if (blackout::movie::character(panel) && !named(panel))
            m_Backdrop = childAtDepth(panel, 1);
        if (m_Backdrop)
            for (auto part = firstChild(panel); part; part = part->Next) showClip(part, part == m_Backdrop);
        const auto clear = [&](Clip holder)
        {
            for (auto part = firstChild(holder); part; part = part->Next)
                if (part != m_Selector && part != m_Holder && !(m_Backdrop && part == panel) && !retained(part))
                    showClip(part, false);
        };
        if (m_Title)
            clear(m_Main);
        clear(m_Holder);
        resize(s, count);
        s.setFocus(m_Handles[0]);
        return true;
    }

    void BrowserView::resize(const blackout::MenuScript& s, std::size_t count)
    {
        m_Count = std::clamp(count, std::size_t{ 1 }, MaxRows);
        for (std::size_t i = 0; i < MaxRows; ++i)
        {
            showClip(m_Names[i].Handle, i < m_Count);
            showClip(m_Values[i].Handle, i < m_Count);
        }
        s.setMember(m_Handles[m_Count - 1], "buttonDown", 0);
        for (std::size_t i = 1; i < m_Count; ++i) s.link(m_Handles[i - 1], m_Handles[i]);
    }

    void BrowserView::row(const blackout::MenuScript& s, std::size_t i, const char* name, const char* status)
    {
        s.writeText(m_Names[i].Text, name);
        s.writeText(m_Values[i].Text, status, true);
    }

    void BrowserView::text(const blackout::MenuScript& s, Field i, const char* value, bool localized)
    {
        s.writeText(m_Fields[i].Text, value, localized);
    }

    void BrowserView::legend(const blackout::MenuScript& s, const blackout::MenuGlyphs& glyphs, Field i, const char* label, const char* icon)
    {
        text(s, i, label, true);
        if (*label && !s.member(field(i), "Button"))
            glyphs.place(s.CPU, field(i), icon);
    }

    int BrowserView::legend(std::uint32_t clip) const
    {
        if (clip == field(Confirm))
            return 0;
        if (clip == field(Back))
            return 1;
        if (clip == field(Select))
            return 8;
        return -1;
    }

    std::size_t BrowserView::slot(std::uint32_t focus) const
    {
        return std::find(m_Handles.begin(), m_Handles.begin() + m_Count, focus) - m_Handles.begin();
    }
}
