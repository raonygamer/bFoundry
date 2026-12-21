#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/Geometry.hpp>

namespace foundry::ui::scene
{
    class Painter;
}

namespace foundry::ui::mods
{
    /// Background and focus corners shared by all mod cards.
    struct FOUNDRY_API ModCard
    {
        bool Selected = false; ///< Current controller or pointer focus.
        float Flash = 0.f;     ///< Remaining selection flash, zero to one.

        /// Paints the card into its assigned grid cell.
        ///
        /// @param painter Native scene recorder.
        /// @param size Laid-out cell.
        void Draw(scene::Painter& painter, scene::Point size) const;
    };
}
