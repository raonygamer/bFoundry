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
    /// Fits the ButtonSelector box, ticks and arms to a wider display.
    ///
    /// @note BLACK's 4:3 selector has one arm ending at a rail and another at the stage edge. Fitting stretches
    ///       the open arm and shifts the box and ticks while preserving the rail junction.
    class FOUNDRY_API SelectorLayout
    {
    public:
        /// Fits Main's ButtonSelector to the display when its timeline and arm bounds are usable.
        ///
        /// @param frame Current movie after Apt has advanced.
        void Place(const MenuFrame& frame);

        /// Writes fitted tick positions only for the selector most recently laid out.
        ///
        /// @param selectorClip Clip to match.
        /// @param leftTick Left coordinate in selector space, unchanged on a miss.
        /// @param rightTick Right coordinate in selector space, unchanged on a miss.
        void Measure(GPointer<apt::CIH> selectorClip, float& leftTick, float& rightTick) const noexcept;
        /// Locates the right tick in the open pose.
        ///
        /// @param selectorClip Clip to match.
        /// @return Fitted or authored coordinate in row units, zero for a different or unavailable selector.
        float RightEdge(GPointer<apt::CIH> selectorClip) const noexcept;

    private:
        /// Matrices of the six selector parts on one frame.
        using Pose = std::array<apt::Matrix, 6>;

        /// Caches authored transforms and the resting row origin for a new selector.
        ///
        /// @note BLACK's pause menu slides Main's children individually. The first action frame after placing
        ///       ToggleCrouch supplies its resting position.
        /// @param selectorClip Selector sprite or null to clear the binding.
        /// @param anchor Optional sibling row used as the pause menu reference.
        void Bind(GPointer<apt::CIH> selectorClip, GPointer<apt::CIH> anchor);
        /// Extends the open arm to the display edge while keeping the opposite junction on the rail.
        ///
        /// @param frame Current page used to measure the arms.
        void Fit(const MenuFrame& frame);

        GPointer<apt::CIH> selector;              ///< Clip to which the cached poses belong.
        GPointer<const apt::Character> character; ///< Timeline identity used to detect replacement at the same address.
        /// Each frame's pose of the selector's parts, as authored.
        std::vector<Pose> poses;
        /// Local ink extents of the left and right arms.
        std::array<apt::Bounds, 2> armBounds = {};
        /// Where the pause menu's row sits once it has slid in.
        std::optional<float> rowOrigin;
        float left = 0.f,    ///< Left tick after fitting.
            right = 0.f;     ///< Right tick after fitting.
        bool fitted = false; ///< Whether fitted coordinates are valid for this pass.
    };
}
