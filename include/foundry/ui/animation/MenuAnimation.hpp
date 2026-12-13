#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/animation/MenuFrame.hpp>
#include <foundry/ui/animation/RowReveal.hpp>
#include <foundry/ui/animation/SelectorLayout.hpp>

#include <foundry/GPointer.hpp>

#include <span>
#include <vector>

namespace foundry::ui::animation
{
    // The menus' layout, once Apt has advanced them each front end update: the selector
    // fitted to the display, and the page's opening played over the rows it shows, the
    // runtime's among them. On the title's thread.
    class FOUNDRY_API MenuAnimation
    {
    public:
        // animated as the menus' animations are set. The selector is fitted to the display
        // where fitSelector, as it is but while a full-screen scene shows.
        void Layout(const MenuFrame& frame, bool animated, bool fitSelector = true);

        // Plays the page's opening over pageRows, in holder, top to bottom, as style has it, in
        // place of layout's rows, as a full-screen scene has it.
        void Reveal(const MenuFrame& frame, GPointer<apt::CIH> holder, std::span<const GPointer<apt::CIH>> pageRows, bool animated, const RowRevealStyle& style);

        const SelectorLayout& GetSelector() const noexcept
        {
            return selector;
        }

    private:
        // The page's rows: the clips its buttons highlight in holder, from the focused one
        // round the ring, top to bottom.
        void CollectRows(GPointer<apt::CIH> holder);

        SelectorLayout selector;
        RowReveal reveal;
        std::vector<GPointer<apt::Value>> buttons;
        std::vector<GPointer<apt::CIH>> rows;
    };
}
