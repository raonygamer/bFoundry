#pragma once

#include <foundry/Padding.hpp>
#include <foundry/black/Black.hpp>

#include <cstddef>
#include <cstdint>

namespace black
{
    /// Scene effects passed to the drawing routine at USA 0x178C80.
    struct SceneEffects
    {
        foundry::Padding<0x830A0> Unknown0;  ///< Particle pools.
        std::array<float, 4> Colour;         ///< Current full-screen colour.
        float Blend;                         ///< Blend amount reset at 0x1327BE.
        foundry::Padding<0x20> Unknown830B4; ///< Interpolation state.
        std::uint32_t ScreenEffect;          ///< Mode of the screen effect at 0x830A0.

        std::uint32_t Previous; ///< Previous effect mode.

        /// Scene effects selected by the level (0x13279C).
        FOUNDRY_API static GPointer<GPointer<SceneEffects>>::Resolved Current;
        /// Colour table's neutral entry restored at 0x1327A7.
        FOUNDRY_API static GPointer<const std::array<float, 4>>::Resolved Neutral;

        /// @return Whether the weapon and arms are drawn after the world has been blurred.
        /// @note USA 0x1EE955 skips the early draw of Display::Viewmodel for mode 1 alone.
        ///       The matching test at 0x1EEB06 then submits the same list at 0x1EEB2B.
        bool IsViewmodelDeferred() const noexcept
        {
            return ScreenEffect == 1;
        }
    };

    static_assert(offsetof(SceneEffects, Colour) == 0x830A0 && offsetof(SceneEffects, ScreenEffect) == 0x830D4 && offsetof(SceneEffects, Previous) == 0x830D8);
}
