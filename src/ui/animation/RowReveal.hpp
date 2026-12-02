#pragma once
#include "MenuOpeningGeometry.hpp"
#include <span>
#include <vector>

namespace ui
{
    // Reuses the page's opening flash character. Targets are visible rows in display order.
    class RowReveal
    {
    public:
        void update(const blackout::MenuFrame& frameAPI, ClipHandle holder, bool textAnim, std::span<const ClipHandle> rows, int sourceDepth, float widthScale, bool showSweep = false, bool revealRows = false, std::span<const float> authoredRows = {});

    private:
        ClipHandle m_Holder;
        blackout::GPointer<SpriteCharacter> m_Character;
        uint32_t m_FirstFrame = 0, m_LastFrame = 0;
        uint32_t m_OpeningFrame = UINT32_MAX;
        bool m_CheckedOpening = false, m_RowsRevealed = false;
        MenuOpeningGeometry m_Geometry;
        std::vector<ClipHandle> m_Copies;
    };
}
