#pragma once

#include <foundry/fixes/detail/ActorFactory.hpp>

#include <vector>

namespace foundry::fixes
{
    /// Keeps controller masks, formation assignments and target sharing independent across pages.
    class FOUNDRY_API ActorOrders
    {
    public:
        /// @return True if all order and formation sites are present.
        static bool Available();

        /// @param hooks Owns the redirects until shutdown.
        /// @param pages Stable owner of all additional bodies and their target slots.
        static void Install(HookGroup& hooks, const std::vector<ActorFactory>& pages);
    };
}
