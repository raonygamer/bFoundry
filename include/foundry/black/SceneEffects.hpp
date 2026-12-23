#pragma once

#include <foundry/Padding.hpp>

#include <cstddef>
#include <cstdint>

namespace black
{
    /// Scene effects passed to the drawing routine at USA 0x178C80.
    struct SceneEffects
    {
        foundry::Padding<0x830D4> Unknown0; ///< Particle pools and screen effect parameters.
        std::uint32_t ScreenEffect;         ///< Mode of the screen effect at 0x830A0.

        /// @return Whether the weapon and arms are drawn after the world has been blurred.
        /// @note USA 0x1EE955 skips the early draw of Display::Viewmodel for mode 1 alone.
        ///       The matching test at 0x1EEB06 then submits the same list at 0x1EEB2B.
        bool IsViewmodelDeferred() const noexcept
        {
            return ScreenEffect == 1;
        }
    };

    static_assert(offsetof(SceneEffects, ScreenEffect) == 0x830D4);
}
