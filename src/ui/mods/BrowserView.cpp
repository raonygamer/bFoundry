#include <blackout/ui/mods/BrowserView.hpp>

#include <blackout/apt/AptValue.hpp>
#include <blackout/apt/Script.hpp>
#include <blackout/i18n/Captions.hpp>
#include <blackout/ui/ClipGeometry.hpp>
#include <blackout/ui/MenuScript.hpp>
#include <blackout/ui/StageLayout.hpp>

#include <blackout/Logger.hpp>

#include <algorithm>
#include <bit>
#include <format>
#include <string>
#include <utility>

namespace blackout::ui::mods
{
    namespace
    {
        // The depths the clips are duplicated at: the rows' names, their states, then the
        // fields.
        constexpr std::int32_t NameDepth = 256;
        constexpr std::int32_t StateDepth = 272;
        constexpr std::int32_t FieldDepth = 288;
        // The holder's depth of the page's opening flash, which the rows' copies play.
        constexpr std::int32_t FlashDepth = 9;
    }

    bool BrowserView::retained(GPointer<apt::CIH> clip) const noexcept
    {
        const auto has = [clip](const TextClip& item)
        {
            return item.Clip == clip;
        };
        return std::ranges::any_of(m_Names, has) || std::ranges::any_of(m_Values, has) || std::ranges::any_of(m_Fields, has);
    }

    bool BrowserView::build(const options::SceneMovie& movie, MenuScript& script, std::size_t count)
    {
        m_Names = {};
        m_Values = {};
        m_Fields = {};
        m_Rows = {};
        m_Count = 0;
        m_Backdrop = nullptr;
        m_Bounds = {};
        m_Measured = false;
        m_Title = !movie.Holder.empty();
        // The scene builds again each frame until it can: the first failure is reported.
        const bool report = !std::exchange(m_Reported, true);
        const GPointer<apt::CIH> root = MenuScript::root();
        m_Main = MenuScript::clip(root.as<apt::Value>(), "Main");
        m_Holder = m_Title ? MenuScript::clip(m_Main.as<apt::Value>(), movie.Holder) : m_Main;
        m_Anchor = m_Holder ? MenuScript::clip(m_Holder.as<apt::Value>(), movie.Anchor) : nullptr;
        m_Selector = m_Main ? MenuScript::clip(m_Main.as<apt::Value>(), "ButtonSelector") : nullptr;
        const GPointer<apt::Value> menu = MenuScript::menu();
        const GPointer<apt::Value> like = MenuScript::member(root, movie.FirstButton);
        const GPointer<apt::Value> select = MenuScript::member(like, "Select");
        if (!m_Holder || !m_Anchor || !menu || !select || !m_Selector)
        {
            if (report)
            {
                Logger::warn("mods: browser: page clips missing: holder {} anchor {} menu {} select {} selector {}", bool(m_Holder), bool(m_Anchor), bool(menu), bool(select), bool(m_Selector));
            }
            return false;
        }
        m_Count = std::clamp<std::size_t>(count, 1, MaxRows);
        const auto copy = [&](TextClip& out, std::string_view prefix, std::size_t index, std::int32_t depth)
        {
            const std::string name = std::format("{}{}", prefix, index);
            out.Clip = script.copyClip(m_Holder, movie.SourceClip, name, depth + static_cast<std::int32_t>(index));
            out.Text = out.Clip ? m_Texts.bind(script.script(), out.Clip, "", "$" + name) : TextBindings::Binding{};
            if (!out.Text)
            {
                if (report)
                {
                    Logger::warn("mods: browser: {} {}: {}", movie.SourceClip, name, out.Clip ? "text not bound" : "copy failed");
                }
            }
            return static_cast<bool>(out.Text);
        };
        for (std::size_t index = 0; index < MaxRows; ++index)
        {
            if (!copy(m_Names[index], "BO_ModName", index, NameDepth) || !copy(m_Values[index], "BO_ModState", index, StateDepth))
            {
                return false;
            }
            m_Rows[index] = m_Names[index].Clip;
        }
        for (std::size_t index = 0; index < FieldCount; ++index)
        {
            if (!copy(m_Fields[index], "BO_ModField", index, FieldDepth))
            {
                return false;
            }
        }
        // The copies' frame actions, before they are made buttons.
        script.runActions();
        const auto button = [&](GPointer<apt::CIH> clip)
        {
            return script.makeButton(clip, like) && script.script().setMember(clip.as<apt::Value>(), "actionSelectFunction", select);
        };
        for (std::size_t index = 0; index < MaxRows; ++index)
        {
            if (!button(m_Rows[index]))
            {
                if (report)
                {
                    Logger::warn("mods: browser: row {} not made a button", index);
                }
                return false;
            }
            if (index != 0)
            {
                script.link(m_Rows[index - 1].as<apt::Value>(), m_Rows[index].as<apt::Value>());
            }
        }
        for (const Field index : { Toggle, Cancel, Accept })
        {
            if (!button(field(index)))
            {
                if (report)
                {
                    Logger::warn("mods: browser: field {} not made a button", static_cast<int>(index));
                }
                return false;
            }
        }
        // Back goes to the options page, which loads again without the scene.
        if (!script.script().clearMember(menu, "mfuncFunctionBack") || !script.script().setMember(menu, "mstrPageBack", movie.Page))
        {
            if (report)
            {
                Logger::warn("mods: browser: back not set");
            }
            return false;
        }
        const GPointer<apt::CIH> panel = m_Main->childAtDepth(movie.BackdropDepth);
        if (panel && panel->character() && panel->name().empty())
        {
            m_Backdrop = panel->childAtDepth(1);
        }
        if (m_Backdrop)
        {
            for (GPointer<apt::CIH> part = panel->firstChild(); part; part = part->Next)
            {
                part->setVisible(part == m_Backdrop);
            }
        }
        const auto clear = [&](GPointer<apt::CIH> holder)
        {
            for (GPointer<apt::CIH> part = holder->firstChild(); part; part = part->Next)
            {
                if (part != m_Selector && part != m_Holder && !(m_Backdrop && part == panel) && !retained(part))
                {
                    part->setVisible(false);
                }
            }
        };
        if (m_Title)
        {
            clear(m_Main);
        }
        clear(m_Holder);
        resize(script, count);
        script.setFocus(m_Rows[0].as<apt::Value>());
        m_Reported = false;
        Logger::info("mods: browser built, {} mods, {}", count, m_Title ? "title menu" : "pause menu");
        return true;
    }

    void BrowserView::resize(MenuScript& script, std::size_t count)
    {
        m_Count = std::clamp<std::size_t>(count, 1, MaxRows);
        for (std::size_t index = 0; index < MaxRows; ++index)
        {
            m_Names[index].Clip->setVisible(index < m_Count);
            m_Values[index].Clip->setVisible(index < m_Count);
        }
        script.script().clearMember(m_Rows[m_Count - 1].as<apt::Value>(), "buttonDown");
        for (std::size_t index = 1; index < m_Count; ++index)
        {
            script.link(m_Rows[index - 1].as<apt::Value>(), m_Rows[index].as<apt::Value>());
        }
    }

    void BrowserView::row(std::size_t slot, std::string_view name, std::string_view status)
    {
        TextBindings::write(m_Names[slot].Text, name);
        TextBindings::write(m_Values[slot].Text, m_Captions.render(status, true));
    }

    void BrowserView::text(Field field, std::string_view value, bool localized)
    {
        TextBindings::write(m_Fields[field].Text, localized ? m_Captions.render(value, true) : std::string(value));
    }

    std::size_t BrowserView::slot(GPointer<apt::Value> focus) const noexcept
    {
        return static_cast<std::size_t>(std::find(m_Rows.begin(), m_Rows.begin() + static_cast<std::ptrdiff_t>(m_Count), focus.as<apt::CIH>()) - m_Rows.begin());
    }

    void BrowserView::prepareBackdrop(const animation::MenuFrame& frame)
    {
        if (!m_Backdrop || m_Measured)
        {
            return;
        }
        StageLayout::placeOnStage(m_Backdrop, 0.f, 0.f, 1.f);
        const std::optional<apt::Bounds> bounds = frame.Geometry.stageBounds(m_Backdrop, true);
        m_Measured = bounds && bounds->valid();
        if (m_Measured)
        {
            m_Bounds = *bounds;
        }
    }

    void BrowserView::layout(const animation::MenuFrame& frame, options::SceneRows& rows, float inset, bool dialog, std::size_t detailOffset)
    {
        if (frame.Main != m_Main)
        {
            return;
        }
        const GPointer<apt::Value> focused = MenuScript::focus();
        const StageLayout page(m_Anchor, false, focused.as<apt::CIH>(), m_Selector);
        prepareBackdrop(frame);
        page.cover(m_Backdrop, m_Bounds, 640.f + 2.f * inset, 480.f, 320.f, 240.f);
        const float left = 40.f - inset;
        constexpr float Right = 300.f;
        for (std::size_t index = 0; index < m_Count; ++index)
        {
            const float y = 108.f + 27.f * static_cast<float>(index);
            page.place(m_Rows[index], left, y);
            page.place(m_Values[index].Clip, Right - 80.f, y, .78f);
            StageLayout::tint(m_Values[index].Clip, .79f, .93f, .88f);
        }
        page.place(field(Title), left, 31.f, 1.45f);
        StageLayout::tint(field(Title), .78f, .9f, .83f);
        for (std::size_t index = 0; index < DetailCount; ++index)
        {
            const GPointer<apt::CIH> clip = m_Fields[Detail + index].Clip;
            const bool heading = detailOffset == 0 && index == 0;
            page.place(clip, Right, 108.f + 20.f * static_cast<float>(index), heading ? 1.f : .82f);
            if (heading)
            {
                StageLayout::tint(clip, .88f, .96f, .86f);
            }
            else if (!dialog && detailOffset + index == 2)
            {
                StageLayout::tint(clip, .76f, .87f, .94f);
            }
        }
        constexpr float LegendX = Right + 25.f;
        page.place(field(Toggle), LegendX, 336.f);
        page.place(field(Confirm), LegendX, 393.f, .9f);
        page.place(field(Back), LegendX, 421.f, .9f);
        page.place(field(Select), LegendX, 365.f, .9f);
        page.place(field(Import), left + 25.f, 393.f, .9f);
        page.place(field(Warning), left, 454.f, .75f);
        StageLayout::tint(field(Warning), 2.3f, 1.55f, .3f);
        page.place(field(Message), left, 420.f, .75f);
        page.place(field(Restart), LegendX, 454.f, .9f);
        page.place(field(Cancel), Right, 305.f);
        page.place(field(Accept), Right, 332.f);
        const float width = slot(focused) < m_Count ? Right - left - 18.f : 160.f;
        StageLayout::fitSelection(frame.Geometry, m_Selector, -5.f, width + 5.f);
        if (m_Title)
        {
            m_Holder->CXForm.Words[0] = std::bit_cast<std::uint32_t>(1.f);
            for (GPointer<apt::CIH> part = m_Holder->firstChild(); part; part = part->Next)
            {
                if (!retained(part))
                {
                    part->setVisible(false);
                }
            }
            rows = { m_Holder, std::span<const GPointer<apt::CIH>>(m_Rows.data(), m_Count), { FlashDepth, (Right - left - 13.f) / 250.f, true } };
        }
    }
}
