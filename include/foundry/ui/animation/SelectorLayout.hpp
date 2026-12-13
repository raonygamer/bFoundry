#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>
#include <foundry/ui/animation/MenuFrame.hpp>

#include <foundry/GPointer.hpp>

#include <array>
#include <optional>
#include <vector>

namespace foundry::ui::animation
{
    // The menus' row selector, ButtonSelector: a box between two ticks, with an arm from
    // each tick out to a side. Authored for 4:3, the arm on the open side stops short of the
    // widened display's edge; it is stretched to the edge, the box and the ticks moved
    // with it, and the arm on the side that meets the menu's rail kept where it joins.
    class FOUNDRY_API SelectorLayout
    {
    public:
        // Fits the selector of frame's Main, if it shows.
        void Place(const MenuFrame& frame);

        // The selector's ticks once fitted, in its own space, or unchanged.
        void Measure(GPointer<apt::CIH> selectorClip, float& leftTick, float& rightTick) const noexcept;
        // Where selectorClip's right tick stands open on a row, fitted or as authored, in the
        // rows' units; 0 where it is not the selector laid out.
        float RightEdge(GPointer<apt::CIH> selectorClip) const noexcept;

    private:
        using Pose = std::array<apt::Matrix, 6>;

        void Bind(GPointer<apt::CIH> selectorClip, GPointer<apt::CIH> anchor);
        void Fit(const MenuFrame& frame);

        GPointer<apt::CIH> selector;
        GPointer<const apt::Character> character;
        // Each frame's pose of the selector's parts, as authored.
        std::vector<Pose> poses;
        std::array<apt::Bounds, 2> armBounds = {};
        // Where the pause menu's row sits once it has slid in.
        std::optional<float> rowOrigin;
        float left = 0.f, right = 0.f;
        bool fitted = false;
    };
}
