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
        scene::TextFont Font;                                            ///< Face borrowed from the hosting scene.
        std::shared_ptr<const foundry::debug::PerformanceSample> Sample; ///< Last complete reading.
        std::size_t First = 0;                                           ///< First thread in the viewport.

        /// @param wheel Vertical wheel notches, positive towards the start of the list.
        /// @param size Available logical extent.
        void Update(float wheel, scene::Point size);
        /// @param painter Recorder in panel-local coordinates.
        /// @param size Space granted by the layout.
        void Draw(scene::Painter& painter, scene::Point size) const;
    };
}
