#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    struct ModContext;

    namespace mods
    {
        class ModSession;
    }

    namespace game
    {
        /// @param activation Loader-owned activation before startup.
        /// @param context Title bindings valid through teardown.
        FOUNDRY_API void InstallServices(mods::ModSession& activation, ModContext& context);
    }
}
