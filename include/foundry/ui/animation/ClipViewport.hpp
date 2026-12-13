#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>

#include <foundry/GPointer.hpp>

#include <unordered_map>

/// Layout and playback of the front end's Apt movies between display frames.
namespace foundry::ui::animation
{
    /// Keeps a scrolling list's rows visible according to their interpolated positions.
    ///
    /// The window is in the parent clip's coordinates. Horizontal alignment is excluded from the motion samples.
    ///
    /// @note Only the most recently bound viewport is active. Bind and query it on the title's thread.
    class FOUNDRY_API ClipViewport
    {
    public:
        /// Inclusive limits for the vertical origin of a visible row.
        struct Range
        {
            float First = 0.f, ///< Upper limit in holder units.
                Last = 0.f;    ///< Lower limit in holder units.

            /// Tests a position with a small tolerance at either edge.
            ///
            /// @param y Vertical origin in the holder.
            /// @return True if the row falls within the window.
            bool Contains(float y) const noexcept;
        };

        /// Placement information for a clip during interpolation.
        struct Part
        {
            bjit::guest::Address Data = 0; ///< Instance address used to reject a reused clip handle.
            Range Window;                  ///< Vertical range in which the clip is drawn.
            /// How far across the layout aligns the clip's content.
            float ContentX = 0.f;
        };

        /// Starts inactive without tracked clips.
        ClipViewport() = default;
        /// Prevents a copy from inheriting active viewport state.
        ClipViewport(const ClipViewport&) = delete;
        /// Keeps registration tied to this viewport.
        ClipViewport& operator=(const ClipViewport&) = delete;
        /// Clears the active binding if this was the last viewport bound.
        ~ClipViewport();

        /// Makes this viewport active and forgets tracked rows when the container changes.
        ///
        /// @param container Parent clip shared by the rows.
        void Bind(GPointer<apt::CIH> container);
        /// Records or updates a row, including rows currently outside the window.
        ///
        /// @param clip Live row clip.
        /// @param range Vertical limits in the holder.
        /// @param contentX Horizontal content alignment to omit from interpolation.
        /// @return True if the current vertical position lies in the window.
        bool Place(GPointer<apt::CIH> clip, Range range, float contentX = 0.f);

        /// Looks up placement in the active viewport.
        ///
        /// @param clip Live clip being drawn.
        /// @return Borrowed part until the viewport is cleared or destroyed, or null if inactive, reparented,
        ///         replaced or untracked.
        static const Part* Find(GPointer<const apt::CIH> clip) noexcept;

    private:
        static ClipViewport* Active; ///< Most recently bound viewport, or null after its destruction.

        GPointer<apt::CIH> holder; ///< Parent defining the tracked coordinate space.
        /// Row placements keyed by guest clip address.
        std::unordered_map<bjit::guest::Address, Part> parts;
    };
}
