#include <blackout/ui/options/RootOptions.hpp>

#include <blackout/i18n/Captions.hpp>
#include <blackout/ui/MenuScript.hpp>
#include <blackout/ui/TextBindings.hpp>
#include <blackout/ui/options/OptionCatalog.hpp>

#include <blackout/Logger.hpp>

#include <algorithm>
#include <format>
#include <span>

namespace blackout::ui::options
{
    namespace
    {
        using fixes::layout::MenuInput;

        // The depths the entries are duplicated at: above the movie's own.
        constexpr std::int32_t FirstDepth = 256;
        // Bounds the walk around the ring of buttons.
        constexpr std::size_t MostButtons = 64;

        // The clip a button highlights.
        GPointer<apt::CIH> label(GPointer<apt::Value> button)
        {
            return MenuScript::clip(button, "movieClip");
        }
    }

    bool RootOptions::bind(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionCatalog& catalog, const OptionLayout& layout, GPointer<apt::CIH> holder, GPointer<apt::CIH> anchor)
    {
        const GPointer<apt::Value> first = MenuScript::member(MenuScript::root(), layout.FirstButton);
        if (!first)
        {
            return false;
        }
        std::vector<GPointer<apt::CIH>> buttons;
        std::vector<OptionPage*> pages;
        std::vector<std::size_t> taken;
        const auto menu = &layout == &OptionLayout::Pause ? OptionMenus::Pause : OptionMenus::Title;
        for (OptionPage* const page : catalog.entries())
        {
            if ((static_cast<std::uint32_t>(page->Menus) & static_cast<std::uint32_t>(menu)) == 0)
            {
                continue;
            }
            if (page->StockFrom == &layout)
            {
                taken.insert(taken.end(), page->StockRows.begin(), page->StockRows.end());
            }
            const std::size_t button = buttons.size();
            const std::string name = std::format("BO_Option{}", button);
            const GPointer<apt::CIH> clip = script.copyClip(holder, layout.SourceClip, name, FirstDepth + static_cast<std::int32_t>(button));
            const TextBindings::Binding text = clip ? texts.bind(script.script(), clip, "", "$" + name) : TextBindings::Binding{};
            if (!text)
            {
                return false;
            }
            TextBindings::write(text, captions.render(page->Title, true));
            buttons.push_back(clip);
            pages.push_back(page);
        }
        if (buttons.empty())
        {
            return false;
        }
        // The entries ordered before the game's own lead the page, ahead of its rows.
        const auto leading = static_cast<std::size_t>(std::ranges::count_if(pages, [](const OptionPage* page)
        {
            return page->Order < 0;
        }));
        // The rows taken to a page of the runtime's leave this one, and its ring.
        for (const std::size_t index : taken)
        {
            if (index >= layout.StockCount || index == 0)
            {
                return false;
            }
            const GPointer<apt::CIH> stockLabel = MenuScript::clip(holder.as<apt::Value>(), layout.Stock[index][0]);
            GPointer<apt::Value> button = first;
            for (std::size_t count = 0; button && label(button) != stockLabel && count < MostButtons; ++count)
            {
                button = MenuScript::member(button, "buttonDown");
            }
            if (!stockLabel || !button || label(button) != stockLabel)
            {
                return false;
            }
            script.link(MenuScript::member(button, "buttonUp"), MenuScript::member(button, "buttonDown"));
            for (const std::string_view name : layout.Stock[index])
            {
                if (const GPointer<apt::CIH> clip = name.empty() ? nullptr : MenuScript::clip(holder.as<apt::Value>(), name))
                {
                    clip->setVisible(false);
                }
            }
        }
        GPointer<apt::Value> previous = MenuScript::member(first, "buttonUp");
        if (!previous || !m_Viewport.bind(holder, layout, buttons, leading, taken))
        {
            return false;
        }
        // The copies' frame actions, before they are made buttons.
        script.runActions();
        for (const GPointer<apt::CIH> button : buttons)
        {
            if (!script.makeButton(button, first) || !script.script().setMember(button.as<apt::Value>(), "actionSelectPage", layout.Page))
            {
                return false;
            }
        }
        // Into the ring after the last stock button, the leading entries last, before the
        // first stock button.
        const auto append = [&script, &previous](std::span<const GPointer<apt::CIH>> group)
        {
            for (const GPointer<apt::CIH> button : group)
            {
                script.link(previous, button.as<apt::Value>());
                previous = button.as<apt::Value>();
            }
        };
        const std::span<const GPointer<apt::CIH>> ring = buttons;
        append(ring.subspan(leading));
        append(ring.first(leading));
        script.link(previous, first);
        m_Layout = &layout;
        m_Holder = holder;
        m_Anchor = anchor;
        m_Buttons = std::move(buttons);
        m_Pages = std::move(pages);
        GPointer<apt::Value> target;
        if (m_Return && *m_Return < m_Buttons.size())
        {
            target = m_Buttons[*m_Return].as<apt::Value>();
        }
        else if (!m_StockReturn.empty())
        {
            const GPointer<apt::CIH> wanted = MenuScript::clip(holder.as<apt::Value>(), m_StockReturn);
            GPointer<apt::Value> button = first;
            for (std::size_t count = 0; wanted && button && count < MostButtons; ++count)
            {
                if (label(button) == wanted)
                {
                    target = button;
                    break;
                }
                button = MenuScript::member(button, "buttonDown");
                if (button == first)
                {
                    break;
                }
            }
        }
        else if (leading != 0 && MenuScript::focus() == first)
        {
            // The page opens on its first row, which is now a leading entry.
            target = m_Buttons.front().as<apt::Value>();
        }
        if (target)
        {
            m_Viewport.place(label(target));
            script.setFocus(target);
        }
        m_Return.reset();
        m_StockReturn = {};
        return true;
    }

    OptionPage* RootOptions::update(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionCatalog& catalog, const OptionLayout& layout, MenuInput input)
    {
        if (catalog.entries().empty())
        {
            return nullptr;
        }
        const GPointer<apt::CIH> main = MenuScript::clip(MenuScript::root().as<apt::Value>(), "Main");
        const GPointer<apt::CIH> holder = layout.Holder.empty() ? main : MenuScript::clip(main.as<apt::Value>(), layout.Holder);
        const GPointer<apt::CIH> anchor = holder ? MenuScript::clip(holder.as<apt::Value>(), layout.Anchor) : nullptr;
        if (!anchor)
        {
            return nullptr;
        }
        // Each time the page loads, its clips are new.
        const bool bound = m_Layout == &layout && holder == m_Holder && anchor == m_Anchor && !m_Buttons.empty() && MenuScript::clip(holder.as<apt::Value>(), "BO_Option0") == m_Buttons.front();
        if (!bound)
        {
            m_Buttons.clear();
            m_Holder = holder;
            m_Anchor = anchor;
            m_Layout = &layout;
            if (!bind(script, texts, captions, catalog, layout, holder, anchor))
            {
                Logger::warn("the runtime's options cannot be added to {}", layout.Page);
                m_Buttons.clear();
                return nullptr;
            }
        }
        const GPointer<apt::Value> focus = MenuScript::focus();
        m_Viewport.place(label(focus));
        switch (input)
        {
        case MenuInput::Up:
        case MenuInput::Down:
            m_Viewport.prepare(label(MenuScript::member(focus, input == MenuInput::Up ? "buttonUp" : "buttonDown")));
            break;
        case MenuInput::Back:
            m_StockReturn = {};
            break;
        case MenuInput::Confirm: {
            const auto pressed = std::ranges::find(m_Buttons, focus.as<apt::CIH>());
            if (pressed != m_Buttons.end())
            {
                m_Return = static_cast<std::size_t>(pressed - m_Buttons.begin());
                return m_Pages[*m_Return];
            }
            const GPointer<apt::CIH> focusLabel = label(focus);
            for (std::size_t index = 0; index < layout.StockCount; ++index)
            {
                if (focusLabel && MenuScript::clip(holder.as<apt::Value>(), layout.Stock[index][0]) == focusLabel)
                {
                    m_StockReturn = layout.Stock[index][0];
                    break;
                }
            }
            break;
        }
        default:
            break;
        }
        return nullptr;
    }
}
