#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>

#include <blackout/GPointer.hpp>

namespace blackout::ui
{
    class ClipGeometry;

    // Places the runtime's clips on the menus' stage once their animated parents have
    // moved, in the stage's units, as Blackout Legacy's native stage did: each takes the
    // colour of anchor, its alpha too while the page leaves, and the selector follows the
    // focused one. On the title's thread, from the menus' layout.
    class BLACKOUT_API StageLayout
    {
    public:
        StageLayout(GPointer<apt::CIH> anchor, bool leaving, GPointer<apt::CIH> focused, GPointer<apt::CIH> selector) noexcept :
            m_Anchor(anchor),
            m_Leaving(leaving),
            m_Focused(focused),
            m_Selector(selector)
        {
        }

        void place(GPointer<apt::CIH> clip, float x, float y, float scale = 1.f) const;

        // Scales clip, whose stage bounds at scale 1 are bounds, to cover width by height
        // about centre.
        void cover(GPointer<apt::CIH> clip, const apt::Bounds& bounds, float width, float height, float centreX, float centreY) const;

        // Moves clip to x and y on the stage at scale, whatever its parents' transform.
        static void placeOnStage(GPointer<apt::CIH> clip, float x, float y, float scale) noexcept;
        // Copies source's colour transform to clip, its alpha only where copyAlpha.
        static void copyColour(GPointer<apt::CIH> clip, GPointer<const apt::CIH> source, bool copyAlpha) noexcept;
        // Multiplies clip's colour by red, green and blue.
        static void tint(GPointer<apt::CIH> clip, float red, float green, float blue) noexcept;
        // Fits the selector's rectangle, its part at depth 1, from left across width in its
        // own space, the other parts hidden.
        static void fitSelection(ClipGeometry& geometry, GPointer<apt::CIH> selector, float left, float width);

    private:
        GPointer<apt::CIH> m_Anchor;
        bool m_Leaving;
        GPointer<apt::CIH> m_Focused;
        GPointer<apt::CIH> m_Selector;
    };
}
