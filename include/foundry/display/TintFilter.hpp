#pragma once

#include <foundry/black/SceneEffects.hpp>
#include <foundry/host/render/FrameSurface.hpp>

namespace foundry::display
{
    /// USA 0x16FF20 prepares a saturated environment tint, then draws it and the transient overlay.
    struct FOUNDRY_API TintFilter
    {
        /// Update the first layer even when frame admission skips the picture.
        /// @param tint Screen state owned by the display.
        /// @param color Active environment colour.
        static void Update(black::ScreenTint& tint, const std::array<float, 3>& color) noexcept;

        /// Record the two ordered colour layers in one pass.
        /// @param surface Current scene colour and depth.
        /// @param shader Fragment program for the tint.
        /// @param tint Two current layers from the display.
        /// @return True if no tint is needed or a filter was recorded.
        static bool Record(host::render::FrameSurface& surface, host::render::ShaderHandle shader, const black::ScreenTint& tint);
    };
}
