#pragma once

#include <foundry/Export.hpp>

namespace foundry::mods
{
    class ModSession;
}

namespace foundry::host::d3d
{
    class Direct3D;
}

namespace foundry::graphics
{
    class Composition;

    /// @param session Activation owning all resources and registrations.
    /// @param scene Composition shared with BLACK.
    /// @param device Serializes recording and resource changes with title submissions.
    FOUNDRY_API void InstallSceneServices(mods::ModSession& session, Composition& scene, host::d3d::Direct3D& device);
}
