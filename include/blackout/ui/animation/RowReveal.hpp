#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/ui/animation/MenuFrame.hpp>
#include <blackout/ui/animation/MenuOpeningGeometry.hpp>

#include <blackout/GPointer.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace blackout::ui::animation
{
    class SelectorLayout;

    // A menu page's opening flash: authored once per stock row, it is shown instead over
    // the rows the page shows, staggered down the list, each a copy of the page's own
    // flash playing its whole fade; the corner markers sweep around the same rows.
    class BLACKOUT_API RowReveal
    {
    public:
        // rows are the page's shown rows, in holder, top to bottom. Without animations, no
        // flash shows.
        void update(const MenuFrame& frame, const SelectorLayout& selector, GPointer<apt::CIH> holder, std::span<const GPointer<apt::CIH>> rows, bool animated);

    private:
        void hideFlashes(const MenuFrame& frame, GPointer<apt::CIH> holder, std::span<const GPointer<apt::CIH>> rows, bool searching);

        // Whether part looks like one of the authored row flashes: over one of rows if
        // onRow, else anywhere from the first down.
        static bool looksLikeRowFlash(const MenuFrame& frame, GPointer<apt::CIH> part, std::span<const GPointer<apt::CIH>> rows, bool onRow);

        GPointer<apt::CIH> m_Holder;
        GPointer<const apt::Character> m_Character;
        std::uint32_t m_FirstFrame = 0, m_LastFrame = 0;
        MenuOpeningGeometry m_Geometry;
        std::vector<GPointer<apt::CIH>> m_Copies;
    };
}
