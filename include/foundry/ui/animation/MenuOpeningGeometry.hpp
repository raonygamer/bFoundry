#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>
#include <foundry/ui/animation/MenuFrame.hpp>
#include <foundry/ui/animation/MenuSweepAxis.hpp>

#include <foundry/GPointer.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace foundry::ui::animation
{
    class SelectorLayout;

    /// Fits two moving corner markers and each opening flash to the visible rows while retaining the page's
    /// authored timing.
    class FOUNDRY_API MenuOpeningGeometry
    {
    public:
        /// Maps the two marker paths onto the bounds of the displayed rows.
        ///
        /// @note BLACK's page timeline places the markers as anonymous sprites two depths apart with one narrow
        ///       stroke each in perpendicular directions. Missing or unmeasurable markers are left alone.
        /// @param frame Current movie and measurement services.
        /// @param selector Fitted tick positions for the normal menu layout.
        /// @param holder Live sprite containing the rows and markers.
        /// @param rows Nonempty span of live row clips.
        /// @param width Width as a multiple of the selector box.
        /// @param stageSpace Use the rows' stage scale and show the markers explicitly for a full-screen page.
        void Update(const MenuFrame& frame, const SelectorLayout& selector, GPointer<apt::CIH> holder, std::span<const GPointer<apt::CIH>> rows, float width = 1.f, bool stageSpace = false);
        /// Scales and moves a flash over the row, leaving it alone if either extent is unavailable.
        ///
        /// @param frame Current movie and measurement services.
        /// @param clip Live flash sprite to align.
        /// @param rowClip Live row providing the position.
        void AlignFlash(const MenuFrame& frame, GPointer<apt::CIH> clip, GPointer<apt::CIH> rowClip) const;

    private:
        /// Pivot of a marker in the holder.
        struct Point
        {
            float X, ///< Horizontal placement.
                Y;   ///< Vertical placement.
        };

        /// One marker's authored path by frame.
        struct FOUNDRY_API Track
        {
            std::int32_t Depth = -1;                  ///< Display depth of the marker, negative until identified.
            GPointer<const apt::Character> Character; ///< Identifies the expected sprite at that depth.
            apt::Bounds Extent = {};                  ///< Extremes of the marker's authored path.
            std::vector<Point> Positions;             ///< Pivot per frame, carrying forward the last placement.
            MenuSweepAxis Horizontal,                 ///< Path mapped across the list.
                Vertical;                             ///< Path mapped down the list.

            /// Snaps nearly straight runs to a common edge to remove drift across held frames.
            ///
            /// @param strokeWeight Thickness of the marker stroke in holder units.
            void FitEdges(float strokeWeight);
        };

        /// Applies the current mapping to one row.
        ///
        /// @param rowClip Live row providing the position.
        /// @return Box covered by the selector in holder coordinates.
        apt::Bounds RowBounds(GPointer<apt::CIH> rowClip) const;

        std::uint32_t lastSearchFrame = UINT32_MAX; ///< Last holder frame checked for marker sprites.
        /// The holder's axes, from the selector's space.
        std::array<float, 4> axes = { 1.f, 0.f, 0.f, 1.f };
        /// Authored extent of the open selector box.
        apt::Bounds row = {};
        apt::Bounds target = {}; ///< Box adjusted for row width and the holder's coordinate system.
        /// Paths of the two moving corner strokes.
        std::array<Track, 2> tracks = {};
    };
}
