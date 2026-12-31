#pragma once

#include <foundry/Export.hpp>
#include <foundry/black/AI.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Address-stable soldiers, controllers, rigs and navigation behaviours.
    ///
    /// @note All operations run on the title thread. Records are recycled for the
    ///       duration of the title. Reacquire sparse list spans after every creation.
    class FOUNDRY_API ActorCapacity
    {
    public:
        /// @param hooks Registrations for the lifetime of this title.
        static void Install(HookGroup& hooks);

        /// @param capacity Minimum number of controllers, including the original sixteen.
        /// @return Whether the title can address that many controllers. The current mission
        ///         must also have room in its physics solver before actors can enter play.
        /// @note Call after the mission is ready. If growth stops, completed pages remain available.
        static bool Request(std::uint32_t capacity);

        /// @param manager Initialized AI manager.
        /// @return Number of controller records, including unoccupied ones.
        static std::uint32_t GetCapacity(const black::AIManager& manager) noexcept;

        /// @param manager Initialized AI manager.
        /// @param index Stable controller index.
        /// @return Controller, or null if out of range. Check InUse before following Body.
        static black::AIBrain* Find(black::AIManager& manager, std::uint32_t index) noexcept;
    };
}
