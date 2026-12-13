#pragma once

#include <foundry/debug/Performance.hpp>
#include <foundry/ui/scene/Geometry.hpp>

namespace foundry::ui::scene
{
    class Painter;
}

namespace foundry::ui::debug
{
    /// Process history and ranked thread list shared by F7 and the independent inspector.
    struct FOUNDRY_API PerformanceView
    {
        /// Content used by a detached tool or the wider paused inspector.
        enum class Display
        {
            Both,    ///< Split charts and threads.
            Threads, ///< Thread table.
            Charts   ///< Process and heap plots.
        };

        scene::TextFont Font;                                            ///< Face borrowed from the hosting scene.
        std::shared_ptr<const foundry::debug::PerformanceSample> Sample; ///< Last complete reading.
        std::size_t First = 0;                                           ///< First thread in the viewport.

        Display Mode = Display::Both;          ///< Selected view.
        std::string Query = {};                ///< Applied filter.
        std::vector<std::size_t> Matches = {}; ///< Filtered indices for the latest reading.
        std::size_t Pinned = 0;                ///< Visible frame path roles.

        /// @param wheel Vertical wheel notches, positive towards the start of the list.
        /// @param size Available logical extent.
        /// @param filter Host thread name or decimal ID substring.
        void Update(float wheel, scene::Point size, std::string_view filter = {});
        /// @param painter Recorder in panel-local coordinates.
        /// @param size Space granted by the layout.
        void Draw(scene::Painter& painter, scene::Point size) const;
    };
}
