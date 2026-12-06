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
        // The stock buttons the page keeps, in its order; the rows taken to a page of the
        // runtime's are hidden and leave the ring, the first among them.
        std::vector<GPointer<apt::Value>> kept;
        std::vector<GPointer<apt::Value>> removed;
        for (std::size_t index = 0; index < layout.StockCount; ++index)
        {
            const GPointer<apt::CIH> stockLabel = MenuScript::clip(holder.as<apt::Value>(), layout.Stock[index][0]);
            GPointer<apt::Value> button = first;
            for (std::size_t count = 0; stockLabel && button && label(button) != stockLabel && count < MostButtons; ++count)
            {
                button = MenuScript::member(button, "buttonDown");
            }
            if (!stockLabel || !button || label(button) != stockLabel)
            {
                return false;
            }
            if (!std::ranges::contains(taken, index))
            {
                kept.push_back(button);
                continue;
            }
            removed.push_back(button);
            for (const std::string_view name : layout.Stock[index])
            {
                if (const GPointer<apt::CIH> clip = name.empty() ? nullptr : MenuScript::clip(holder.as<apt::Value>(), name))
                {
                    clip->setVisible(false);
                }
            }
        }
        if (std::ranges::any_of(taken, [&layout](std::size_t index)
        {
            return index >= layout.StockCount;
        }) ||
            !m_Viewport.bind(holder, layout, buttons, leading, taken))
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
        // The ring: the kept stock buttons, then the entries, the leading ones last, before
        // the first stock button.
        std::vector<GPointer<apt::Value>> ring = kept;
        for (std::size_t index = 0; index < buttons.size(); ++index)
        {
            ring.push_back(buttons[(leading + index) % buttons.size()].as<apt::Value>());
        }
        for (std::size_t index = 0; index < ring.size(); ++index)
        {
            script.link(ring[index], ring[(index + 1) % ring.size()]);
        }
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
            const auto found = std::ranges::find_if(kept, [wanted](GPointer<apt::Value> button)
            {
                return wanted && label(button) == wanted;
            });
            if (found != kept.end())
            {
                target = *found;
            }
        }
        else if (const GPointer<apt::Value> focus = MenuScript::focus(); focus == first || std::ranges::contains(removed, focus))
        {
            // The page opens on its first row: a leading entry, or the first row kept.
            target = leading != 0 || kept.empty() ? m_Buttons.front().as<apt::Value>() : kept.front();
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

    std::pair<GPointer<apt::CIH>, GPointer<apt::CIH>> RootOptions::find(const OptionLayout& layout)
    {
        const GPointer<apt::CIH> root = MenuScript::root();
        const GPointer<apt::CIH> main = root ? MenuScript::clip(root.as<apt::Value>(), "Main") : nullptr;
        const GPointer<apt::CIH> holder = !main || layout.Holder.empty() ? main : MenuScript::clip(main.as<apt::Value>(), layout.Holder);
        return { holder, holder ? MenuScript::clip(holder.as<apt::Value>(), layout.Anchor) : nullptr };
    }

    bool RootOptions::bound(const OptionLayout& layout, GPointer<apt::CIH> holder, GPointer<apt::CIH> anchor) const
    {
        return m_Layout == &layout && holder == m_Holder && anchor == m_Anchor && !m_Buttons.empty() && MenuScript::clip(holder.as<apt::Value>(), "BO_Option0") == m_Buttons.front();
    }

    void RootOptions::follow()
    {
        if (!m_Layout)
        {
            return;
        }
        const auto [holder, anchor] = find(*m_Layout);
        if (anchor && bound(*m_Layout, holder, anchor))
        {
            m_Viewport.place(label(MenuScript::focus()));
        }
    }

    OptionPage* RootOptions::update(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionCatalog& catalog, const OptionLayout& layout, MenuInput input)
    {
        if (catalog.entries().empty())
        {
            return nullptr;
        }
        const auto [holder, anchor] = find(layout);
        if (!anchor)
        {
            return nullptr;
        }
        if (!bound(layout, holder, anchor))
        {
            m_Buttons.clear();
            m_Holder = holder;
            m_Anchor = anchor;
            m_Layout = &layout;
            if (!bind(script, texts, captions, catalog, layout, holder, anchor))
            {
                Logger::warn("ui: options entries not added to {}", layout.Page);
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
