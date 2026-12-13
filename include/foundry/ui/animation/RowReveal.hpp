#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>
#include <foundry/ui/animation/MenuFrame.hpp>
#include <foundry/ui/animation/MenuOpeningGeometry.hpp>

#include <foundry/GPointer.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace foundry::ui::animation
{
    class SelectorLayout;

    /// How a page's rows reveal, where they differ from the stock pages'.
    struct RowRevealStyle
    {
        /// Depth of the flash to duplicate, negative to identify it among the holder's children.
        std::int32_t FlashDepth = -1;
        /// The flashes' width, as a share of the selector's row.
        float Width = 1.f;
        /// Use stage units and show markers around the rows on full-screen pages.
        bool StageSpace = false;
    };

    /// Staggers copies of the page's own opening flash over the displayed rows and sends the markers around the
    /// same extent.
    ///
    /// Each visible row plays the full authored fade even when the list differs from the stock page.
    class FOUNDRY_API RowReveal
    {
    public:
        /// Staggers copies of the page's own flash over visible rows and fits the corner markers.
        ///
        /// A missing container or empty list does nothing. Disabling animation hides both authored flashes and
        /// existing copies.
        ///
        /// @param frame Current movie and layout services.
        /// @param selector Measurements of the fitted selector.
        /// @param container Clip holding the rows and authored flashes.
        /// @param rows Live visible rows from top to bottom.
        /// @param animated Whether the opening effects should play.
        /// @param style Page-specific source and sizing choices.
        void Update(const MenuFrame& frame, const SelectorLayout& selector, GPointer<apt::CIH> container, std::span<const GPointer<apt::CIH>> rows, bool animated, const RowRevealStyle& style = {});

    private:
        /// Suppresses stock flashes, including those below the displayed list.
        ///
        /// @param frame Current movie and layout services.
        /// @param container Clip holding the rows and authored flashes.
        /// @param rows Live visible rows from top to bottom.
        /// @param searching Also hide similar flashes made from different characters.
        void HideFlashes(const MenuFrame& frame, GPointer<apt::CIH> container, std::span<const GPointer<apt::CIH>> rows, bool searching);

        /// Identifies a candidate by depth, position and proportions.
        ///
        /// @note BLACK's stock flashes are unnamed short, wide bars with a strongly stretched child.
        /// @param frame Current movie and layout services.
        /// @param part Live child of the holder to test.
        /// @param rows Live visible rows from top to bottom.
        /// @param onRow Require proximity to a listed row, otherwise allow positions from the first row down.
        /// @return True for a matching bar with measurable stage bounds.
        static bool LooksLikeRowFlash(const MenuFrame& frame, GPointer<apt::CIH> part, std::span<const GPointer<apt::CIH>> rows, bool onRow);

        GPointer<apt::CIH> holder;                ///< Current row container, whose replacement resets the reveal.
        GPointer<const apt::Character> character; ///< Authored flash used to recognize and time duplicates.
        std::uint32_t firstFrame = 0,             ///< Holder frame when the flash started.
            lastFrame = 0;                        ///< Latest holder frame used to detect a rewind.
        MenuOpeningGeometry geometry;             ///< Maps the opening onto the visible list.
        /// Guest clips reused by row until the list shrinks or the holder resets.
        std::vector<GPointer<apt::CIH>> copies;
    };
}
