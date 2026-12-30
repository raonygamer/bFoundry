#pragma once

#include <foundry/Export.hpp>
#include <foundry/black/PickupManager.hpp>

#include <optional>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Stable storage for authored items and loose drops.
    ///
    /// @note Use on the title thread. Indices are local to this manager and mission, and are
    ///       reusable after removal. Check object identity before using a saved binding.
    ///       GetCapacity, Find and Index also work with an unextended manager.
    class FOUNDRY_API PickupPool
    {
    public:
        /// Installs the allocation, lookup and retirement paths together.
        ///
        /// @param hooks Registrations owned for the lifetime of the title.
        static void Install(HookGroup& hooks);

        /// @param manager Mission's pickup manager.
        /// @return Number of addressable slots including any additional pages.
        static std::size_t GetCapacity(const black::PickupManager& manager) noexcept;

        /// @param manager Mission's pickup manager.
        /// @param index Local slot number.
        /// @return Occupied pickup, or null for a vacant, removed or out-of-range slot.
        static const black::Pickup* Find(const black::PickupManager& manager, std::size_t index) noexcept;

        /// @param manager Mission's pickup manager.
        /// @param index Local slot number.
        /// @return Mutable occupied pickup or null.
        static black::Pickup* Find(black::PickupManager& manager, std::size_t index) noexcept;

        /// @param manager Mission's pickup manager.
        /// @param pickup Object to locate without following its script data.
        /// @return Local index if this object occupies a slot in the manager.
        static std::optional<std::size_t> Index(const black::PickupManager& manager, const black::Pickup& pickup) noexcept;

        /// Ensures space for the next synchronous placement. Never recycles a live item.
        ///
        /// @param manager Mission's pickup manager.
        /// @return First usable slot, empty if no additional memory is available.
        /// @note The title claims the slot during Spawn, Drop or DropWeapon. Resolve it with Find
        ///       immediately after the call. Other placements may consume the slot in the meantime.
        static std::optional<std::size_t> Prepare(black::PickupManager& manager);
    };
}
