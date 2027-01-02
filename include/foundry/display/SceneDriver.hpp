#pragma once

#include <foundry/display/SceneSchedule.hpp>

#include <functional>

namespace black
{
    struct Display;
    struct SceneEffects;
}

namespace foundry::hooks
{
    class OwnedHookGroup;
}

namespace foundry::host
{
    struct Context;
}

namespace foundry::display
{
    /// Synchronous input handoff at a verified boundary in the main display driver.
    /// @note The title owns both arguments. Never retain either across a simulation update.
    using SceneReady = std::function<void(SceneSchedule::Input, black::Display&, const black::SceneEffects&)>;

    /// Replace the display driver's pure drawing regions while leaving simulation and camera changes intact.
    /// @param session Running title.
    /// @param hooks Registrations for the active display.
    /// @param ready Renderer accepting the available inputs on the title thread.
    /// @return False with no regions replaced if any required boundary is absent.
    FOUNDRY_API bool InstallSceneDriver(host::Context& session, hooks::OwnedHookGroup& hooks, SceneReady ready);
}
