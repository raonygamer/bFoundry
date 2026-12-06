#pragma once

#include <blackout/Export.hpp>

#include <blackout/ui/animation/MenuFrame.hpp>
#include <blackout/ui/animation/RowReveal.hpp>
#include <blackout/ui/animation/SelectorLayout.hpp>

#include <blackout/GPointer.hpp>

#include <span>
#include <vector>

namespace blackout::ui::animation
{
    // The menus' layout, once Apt has advanced them each front end update: the selector
    // fitted to the display, and the page's opening played over the rows it shows, the
    // runtime's among them. On the title's thread.
    class BLACKOUT_API MenuAnimation
    {
    public:
        // animated as the menus' animations are set. The selector is fitted to the display
        // where fitSelector, as it is but while a full-screen scene shows.
        void layout(const MenuFrame& frame, bool animated, bool fitSelector = true);

        // Plays the page's opening over rows, in holder, top to bottom, as style has it, in
        // place of layout's rows, as a full-screen scene has it.
        void reveal(const MenuFrame& frame, GPointer<apt::CIH> holder, std::span<const GPointer<apt::CIH>> rows, bool animated, const RowRevealStyle& style);

        const SelectorLayout& selector() const noexcept
        {
            return m_Selector;
        }

    private:
        // The page's rows: the clips its buttons highlight in holder, from the focused one
        // round the ring, top to bottom.
        void collectRows(GPointer<apt::CIH> holder);

        SelectorLayout m_Selector;
        RowReveal m_Reveal;
        std::vector<GPointer<apt::Value>> m_Buttons;
        std::vector<GPointer<apt::CIH>> m_Rows;
    };
}
