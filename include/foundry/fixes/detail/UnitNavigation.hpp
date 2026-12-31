#pragma once

#include <foundry/GAllocation.hpp>
#include <foundry/black/Navigation.hpp>

#include <array>
#include <memory>

namespace black
{
    struct AIManager;
    struct LevelArena;
}

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes::detail
{
    /// Keeps a retired unit's movement graph available for individual queued searches.
    class FOUNDRY_API UnitNavigation
    {
    public:
        /// @param hooks Owner of the title-side movement hooks.
        /// @return A service only when every query and solver site is present.
        static std::shared_ptr<UnitNavigation> Install(HookGroup& hooks);

        /// @param machine Address space owning the unit geometry.
        /// @param manager Manager about to yield its selected graph.
        /// @param arena Outgoing geometry, held until world teardown.
        /// @param capacity Maximum number of handovers this mission.
        /// @return True if the selected graph and its links could be kept.
        bool Capture(bjit::guest::Machine& machine, const black::AIManager& manager, const black::LevelArena& arena, std::uint32_t capacity);

        /// Starts a lookup for the first endpoint and reuses it for the second.
        ///
        /// @param manager Manager advancing its queue head.
        /// @return Retained bank covering both endpoints or null for ordinary navigation.
        GPointer<black::NavigationBank> Select(const black::AIManager& manager) noexcept;

        /// Forgets the pending search and all borrowed geometry before release.
        void Stop() noexcept;

    private:
        /// Only the headers, region masks and bounds need space outside the unit.
        struct Saved
        {
            black::NavigationBank Bank;       ///< Original graph and matching spatial index.
            black::NavigationRegions Regions; ///< Search scratch, separate from the current unit.
            black::NavigationLinks Links;     ///< Conditional edges of this graph.
            std::array<float, 3> Minimum;     ///< Bounds of the start and goal search.
            std::array<float, 3> Maximum;     ///< Upper bound, including the native radius.
        };

        /// @param request Candidate movement queue entry.
        /// @return Whether this is still the selected search at the front of the queue.
        bool Matches(GPointer<black::NavigationRequest> request) const noexcept;

        GAllocation storage;                        ///< Stable title addresses for movement lookups.
        std::uint32_t count = 0;                    ///< Committed graph headers.
        GPointer<const black::AIManager> owner;     ///< Manager whose graphs were retained.
        GPointer<black::NavigationRequest> pending; ///< Selected queue entry until the next start search.
        GPointer<Saved> selected;                   ///< Context for that exact movement.
    };
}
