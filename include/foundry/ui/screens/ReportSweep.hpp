#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/Geometry.hpp>

namespace foundry::ui::scene
{
    class Painter;
}

namespace foundry::ui::screens
{
    /// The two strokes that trace the score sheet as its lines are exposed.
    struct FOUNDRY_API ReportSweep
    {
        bool Easy = false; ///< Run the short vertical pass instead of tracing each objective.
        float Frame = 0.f; ///< Fractional ScoreNames frame.

        /// Follows the bounds of the laid-out heading and score rows.
        /// @param painter Recorder in the score sheet's local coordinates.
        /// @param size Measured extent including the heading and totals.
        void Draw(scene::Painter& painter, scene::Point size) const;
    };
}
