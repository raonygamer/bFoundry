#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/ui/animation/MenuFrame.hpp>

#include <blackout/GPointer.hpp>

#include <array>
#include <optional>
#include <vector>

namespace blackout::ui::animation
{
    // The menus' row selector, ButtonSelector: a box between two ticks, with an arm from
    // each tick out to a side. Authored for 4:3, the arm on the open side stops short of the
    // widened display's edge; it is stretched to the edge, the box and the ticks moved
    // with it, and the arm on the side that meets the menu's rail kept where it joins.
    class BLACKOUT_API SelectorLayout
    {
    public:
        // Fits the selector of frame's Main, if it shows.
        void place(const MenuFrame& frame);

        // The selector's ticks once fitted, in its own space, or unchanged.
        void measure(GPointer<apt::CIH> selector, float& left, float& right) const noexcept;
        // Where selector's right tick stands open on a row, fitted or as authored, in the
        // rows' units; 0 where it is not the selector laid out.
        float rightEdge(GPointer<apt::CIH> selector) const noexcept;

    private:
        using Pose = std::array<apt::Matrix, 6>;

        void bind(GPointer<apt::CIH> selector, GPointer<apt::CIH> anchor);
        void fit(const MenuFrame& frame);

        GPointer<apt::CIH> m_Selector;
        GPointer<const apt::Character> m_Character;
        // Each frame's pose of the selector's parts, as authored.
        std::vector<Pose> m_Poses;
        std::array<apt::Bounds, 2> m_ArmBounds = {};
        // Where the pause menu's row sits once it has slid in.
        std::optional<float> m_RowOrigin;
        float m_Left = 0.f, m_Right = 0.f;
        bool m_Fitted = false;
    };
}
