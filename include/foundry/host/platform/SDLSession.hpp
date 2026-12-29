#pragma once

#include <foundry/Export.hpp>

#include <SDL3/SDL_init.h>

namespace foundry::host::platform
{
    /// Releases the platform object's SDL subsystem references and shuts SDL down when the last one goes away.
    ///
    /// @param subsystem Subsystem flags acquired by this object.
    /// @note SDL initialization and cleanup belong to the platform layer.
    FOUNDRY_API void QuitSubsystem(SDL_InitFlags subsystem);
}
