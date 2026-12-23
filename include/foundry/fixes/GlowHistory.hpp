#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Starts a fresh glow image when the weapon moves across the scene effects pass.
    ///
    /// @param hooks Owner of the hook and its previous draw order until teardown.
    FOUNDRY_API void ResetGlowOnViewmodelChange(HookGroup& hooks);
}
