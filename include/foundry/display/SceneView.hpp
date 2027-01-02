#pragma once

#include <foundry/graphics/Scene.hpp>

namespace black
{
    struct Display;
}

namespace foundry::display
{
    /// @param distance Maximum fog distance in clip coordinates.
    /// @param color Scene-space fog colour.
    /// @param density Amount of fog at the maximum distance.
    /// @return Linear blend parameters or disabled fog for invalid inputs.
    FOUNDRY_API graphics::LinearFog SceneFog(float distance, const std::array<float, 3>& color, float density) noexcept;

    /// Snapshot the active BLACK projection before recording any draws for this camera.
    /// @note USA 0x16F690 reads CameraState::WorldToClip for the current view. In Veblensk the mirrored
    ///       camera's homogeneous screen fractions are (W + X) / 2 and (W - Y) / 2, divided by W.
    /// @param display Title display while the relevant view is active.
    /// @param id Stable nonzero camera identity, independent of the current render target.
    /// @param size Raster extent for the view.
    /// @param cut Whether this frame starts a new camera shot.
    /// @return The same projection in the renderer's column-major, positive-Y-down clip convention.
    FOUNDRY_API graphics::View SceneView(const black::Display& display, std::uint64_t id, host::render::Extent size, bool cut = false) noexcept;
}
