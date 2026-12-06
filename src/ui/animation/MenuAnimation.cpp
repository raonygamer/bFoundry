#include <blackout/ui/animation/MenuAnimation.hpp>

#include <blackout/ui/MenuScript.hpp>

#include <algorithm>
#include <array>
#include <string_view>

namespace blackout::ui::animation
{
    namespace
    {
        // Bounds the walk round a page's buttons.
        constexpr std::size_t MostButtons = 64;
        constexpr std::array<std::string_view, 4> Neighbours = { "buttonDown", "buttonUp", "buttonLeft", "buttonRight" };
    }

    void MenuAnimation::collectRows(GPointer<apt::CIH> holder)
    {
        m_Buttons.clear();
        m_Rows.clear();
        if (const GPointer<apt::Value> focus = MenuScript::focus())
        {
            m_Buttons.push_back(focus);
        }
        for (std::size_t index = 0; index < m_Buttons.size() && index < MostButtons; ++index)
        {
            const GPointer<apt::Value> button = m_Buttons[index];
            const GPointer<apt::CIH> row = MenuScript::clip(button, "movieClip");
            if (row && row->character() && row->Parent == holder && row->visible() && std::ranges::find(m_Rows, row) == m_Rows.end())
            {
                m_Rows.push_back(row);
            }
            for (const std::string_view key : Neighbours)
            {
                const GPointer<apt::Value> next = MenuScript::member(button, key);
                if (next && std::ranges::find(m_Buttons, next) == m_Buttons.end())
                {
                    m_Buttons.push_back(next);
                }
            }
        }
        std::ranges::stable_sort(m_Rows, {}, [](GPointer<apt::CIH> row)
        {
            return row->Matrix.Y;
        });
    }

    void MenuAnimation::layout(const MenuFrame& frame, bool animated, bool fitSelector)
    {
        if (fitSelector)
        {
            m_Selector.place(frame);
        }
        GPointer<apt::CIH> holder = frame.Main->child("TextAnim");
        if (!holder)
        {
            holder = frame.Main;
        }
        collectRows(holder);
        m_Reveal.update(frame, m_Selector, holder, m_Rows, animated);
    }

    void MenuAnimation::reveal(const MenuFrame& frame, GPointer<apt::CIH> holder, std::span<const GPointer<apt::CIH>> rows, bool animated, const RowRevealStyle& style)
    {
        m_Reveal.update(frame, m_Selector, holder, rows, animated, style);
    }
}
