#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

namespace foundry::ui::scene
{
    class Painter;

    /// Fills its node's slot with a colour.
    struct FOUNDRY_API Fill
    {
        /// Solid RGBA before inherited colour and opacity.
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };

        /// Covers the full slot with the configured colour.
        ///
        /// @param painter Recorder in the node's local coordinates.
        /// @param size Width and height of the arranged slot.
        void Draw(Painter& painter, Point size) const;
    };
}
