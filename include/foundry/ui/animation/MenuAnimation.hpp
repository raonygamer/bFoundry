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
    /// Fits the selector and plays the opening over visible rows, including those added by the runtime.
    ///
    /// @note Run on the title's thread after Apt advances the menu.
    class FOUNDRY_API MenuAnimation
    {
    public:
        /// Collects visible rows under TextAnim or Main and updates their opening.
        ///
        /// @param frame Current page and layout services.
        /// @param animated Whether to play the opening animation.
        /// @param fitSelector Fit the selector to the display unless a full-screen scene takes over.
        void Layout(const MenuFrame& frame, bool animated, bool fitSelector = true);

        /// Plays the opening over an explicit set of rows in place of those found by Layout.
        ///
        /// @param frame Current page and layout services.
        /// @param holder Clip containing the page rows.
        /// @param pageRows Visible rows in top-to-bottom order.
        /// @param animated Whether to animate the reveal.
        /// @param style Flash and marker placement for the page.
        void Reveal(const MenuFrame& frame, GPointer<apt::CIH> holder, std::span<const GPointer<apt::CIH>> pageRows, bool animated, const RowRevealStyle& style);

        /// Shares the latest fitted measurements with other menu layout passes.
        ///
        /// @return The selector owned by this animation.
        const SelectorLayout& GetSelector() const noexcept
        {
            return selector;
        }

    private:
        /// Walks button links from the focus and sorts distinct visible movieClip children by height.
        ///
        /// @param holder Parent whose rows belong to the current page.
        void CollectRows(GPointer<apt::CIH> holder);

        SelectorLayout selector;                   ///< Cached measurements and poses of ButtonSelector.
        RowReveal reveal;                          ///< Staggered flashes and marker paths for this opening.
        std::vector<GPointer<apt::Value>> buttons; ///< Scratch list of buttons discovered from the focus.
        std::vector<GPointer<apt::CIH>> rows;      ///< Visible row clips in top-to-bottom order.
    };
}
