#pragma once

#include <foundry/debug/CollisionScene.hpp>
#include <foundry/ui/scene/Geometry.hpp>

namespace foundry::ui::debug
{
    /// Picking ray using the same world-to-viewport transform as WorldView.
    struct FOUNDRY_API WorldRay
    {
        black::Vector3 Origin;    ///< Camera centre.
        black::Vector3 Direction; ///< Unit length world direction.

        /// @param point Normalized position in the viewport.
        /// @return A pick ray when the current pass has a valid projection.
        static std::optional<WorldRay> From(scene::Point point);

        /// @param box World pose, including orientation.
        /// @return Distance to the nearest face, or infinity on a miss.
        float Hit(const foundry::debug::BoxState& box) const;

        /// @param distance Metres along the ray.
        /// @return World position.
        black::Vector3 At(float distance) const;
    };
}
