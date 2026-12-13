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

    // How a page's rows reveal, where they differ from the stock pages'.
    struct RowRevealStyle
    {
        // The holder's depth of the authored flash copied over the rows; where negative, it
        // is looked for among the holder's clips.
        std::int32_t FlashDepth = -1;
        // The flashes' width, as a share of the selector's row.
        float Width = 1.f;
        // Whether the rows are placed in the stage's units, and the corner markers shown
        // around them, as a full-screen page has them, rather than the selector fitted.
        bool StageSpace = false;
    };

    // A menu page's opening flash: authored once per stock row, it is shown instead over
    // the rows the page shows, staggered down the list, each a copy of the page's own
    // flash playing its whole fade; the corner markers sweep around the same rows.
    class FOUNDRY_API RowReveal
    {
    public:
        // rows are the page's shown rows, in container, top to bottom. Without animations, no
        // flash shows.
        void Update(const MenuFrame& frame, const SelectorLayout& selector, GPointer<apt::CIH> container, std::span<const GPointer<apt::CIH>> rows, bool animated, const RowRevealStyle& style = {});

    private:
        void HideFlashes(const MenuFrame& frame, GPointer<apt::CIH> container, std::span<const GPointer<apt::CIH>> rows, bool searching);

        // Whether part looks like one of the authored row flashes: over one of rows if
        // onRow, else anywhere from the first down.
        static bool LooksLikeRowFlash(const MenuFrame& frame, GPointer<apt::CIH> part, std::span<const GPointer<apt::CIH>> rows, bool onRow);

        GPointer<apt::CIH> holder;
        GPointer<const apt::Character> character;
        std::uint32_t firstFrame = 0, lastFrame = 0;
        MenuOpeningGeometry geometry;
        std::vector<GPointer<apt::CIH>> copies;
    };
}
