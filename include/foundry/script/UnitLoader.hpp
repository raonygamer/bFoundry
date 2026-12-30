#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

/// Integration with BLACK's unit lifecycle.
namespace foundry::script
{
    /// Installs the preparation, activation and retirement hooks as one capability.
    ///
    /// @param hooks Owner of the registrations and any remaining script data through shutdown.
    FOUNDRY_API void ObserveUnits(HookGroup& hooks);
}
