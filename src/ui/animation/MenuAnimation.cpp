#include <foundry/ui/animation/MenuAnimation.hpp>

#include <foundry/ui/MenuScript.hpp>

#include <algorithm>
#include <array>
#include <string_view>

namespace foundry::ui::animation
{
    namespace
    {
        /// Bounds the walk round a page's buttons.
        constexpr std::size_t MostButtons = 64;
        /// Four ActionScript links followed from each button.
        constexpr std::array<std::string_view, 4> Neighbours = { "buttonDown", "buttonUp", "buttonLeft", "buttonRight" };
    }

    void MenuAnimation::CollectRows(GPointer<apt::CIH> holder)
    {
        buttons.clear();
        rows.clear();
        if (const GPointer<apt::Value> focus = MenuScript::Focus())
        {
            buttons.push_back(focus);
        }
        for (std::size_t index = 0; index < buttons.size() && index < MostButtons; ++index)
        {
            const GPointer<apt::Value> button = buttons[index];
            const GPointer<apt::CIH> row = MenuScript::Clip(button, "movieClip");
            if (row && row->GetCharacter() && row->Parent == holder && row->IsVisible() && std::ranges::find(rows, row) == rows.end())
            {
                rows.push_back(row);
            }
            for (const std::string_view key : Neighbours)
            {
                const GPointer<apt::Value> next = MenuScript::Member(button, key);
                if (next && std::ranges::find(buttons, next) == buttons.end())
                {
                    buttons.push_back(next);
                }
            }
        }
        std::ranges::stable_sort(rows, {}, [](GPointer<apt::CIH> row)
        {
            return row->Matrix.Y;
        });
    }

    void MenuAnimation::Layout(const MenuFrame& frame, bool animated, bool fitSelector)
    {
        if (fitSelector)
        {
            selector.Place(frame);
        }
        GPointer<apt::CIH> holder = frame.Main->Child("TextAnim");
        if (!holder)
        {
            holder = frame.Main;
        }
        CollectRows(holder);
        reveal.Update(frame, selector, holder, rows, animated);
    }

    void MenuAnimation::Reveal(const MenuFrame& frame, GPointer<apt::CIH> holder, std::span<const GPointer<apt::CIH>> pageRows, bool animated, const RowRevealStyle& style)
    {
        reveal.Update(frame, selector, holder, pageRows, animated, style);
    }
}
