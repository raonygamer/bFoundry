#pragma once

#include <foundry/fixes/detail/ActorFactory.hpp>

#include <vector>

namespace foundry::fixes
{
    /// Extends character identity without moving any target still referenced by BLACK.
    class FOUNDRY_API ActorTargets
    {
    public:
        /// @return True if all allocation, lookup and mask users are present.
        static bool Available();

        /// @param hooks Owns the redirects until shutdown.
        /// @param pages Stable owner of all additional bodies and their target slots.
        static void Install(HookGroup& hooks, std::vector<ActorFactory>& pages);

        /// @param manager The same table used at reset.
        /// @param page Additional target storage with the correct native stride.
        /// @param body Character being registered.
        /// @return The native index, or -1 when the page has no vacancy.
        static std::int32_t Claim(black::AIManager& manager, ActorPage& page, GPointer<black::Character> body) noexcept;

        /// @param manager Defines the origin of every target ID.
        /// @param page Newly allocated or about to re-enter the free chain.
        static void Reset(black::AIManager& manager, ActorPage& page) noexcept;
    };
}
