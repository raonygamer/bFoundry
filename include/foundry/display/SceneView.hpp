#pragma once

#include <foundry/graphics/Scene.hpp>

namespace black
{
    struct Display;
}

namespace foundry::display
{
    /// Snapshot the active BLACK projection before recording any draws for this camera.
    /// @note USA 0x16F690 reads Display::WorldToClip for the current view. In Veblensk the mirrored
    ///       camera's homogeneous screen fractions are (W + X) / 2 and (W - Y) / 2, divided by W.
    /// @param display Title display while the relevant view is active.
    /// @param id Stable nonzero camera identity, independent of the current render target.
    /// @param size Raster extent for the view.
    /// @param cut Whether this frame starts a new camera shot.
    /// @return The same projection in the renderer's column-major, positive-Y-down clip convention.
    FOUNDRY_API graphics::View SceneView(const black::Display& display, std::uint64_t id, host::render::Extent size, bool cut = false) noexcept;
}
