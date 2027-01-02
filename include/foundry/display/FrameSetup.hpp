#pragma once

#include <foundry/hooks/OwnedHookGroup.hpp>
#include <foundry/host/render/PassObserver.hpp>

#include <memory>

namespace black
{
    struct CameraState;
    struct RenderCamera;
    struct Display;
}

namespace foundry::host
{
    struct Context;
}

namespace foundry::display
{
    /// Derive the active view from RenderWare's synchronized frame and raster.
    /// @param state Destination used by projection, visibility and the scene.
    /// @param camera Source camera after the RenderWare hierarchy update.
    /// @return True for a drawable camera. On failure the previous view is unchanged.
    FOUNDRY_API bool BuildCamera(black::CameraState& state, const black::RenderCamera& camera) noexcept;

    /// Read the title's display response without constructing a lookup table.
    /// @param display Active picture settings.
    /// @return Display-referred RGB factors and exponent for the output shader.
    FOUNDRY_API host::render::DisplayCurve SceneCurve(const black::Display& display) noexcept;

    /// Replace frame setup at its title entry point on native sessions.
    /// @param session Owner of the graphics services.
    /// @return Lifetime of the registration, empty on the stock path.
    FOUNDRY_API std::unique_ptr<hooks::OwnedHookGroup> InstallFrameSetup(host::Context& session);
}
