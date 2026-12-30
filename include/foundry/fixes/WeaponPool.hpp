#pragma once

#include <foundry/Export.hpp>
#include <foundry/black/Weapon.hpp>

#include <optional>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Stable carried weapons and their fire modes, shared by players and AI.
    ///
    /// @note Called on the title thread. Each weapon stays in one slot for its lifetime.
    ///       Release and reinitialize the modes in place for a change of weapon type.
    class FOUNDRY_API WeaponPool
    {
    public:
        /// @param hooks Registrations for the lifetime of the running title.
        static void Install(HookGroup& hooks);

        /// @param database Active weapon database.
        /// @param id Weapon definition index.
        /// @return Whether the next synchronous Create can claim an instance and all its modes.
        /// @note Grows guest storage when needed. Does not consume a slot.
        static bool Prepare(black::WeaponDatabase& database, std::uint32_t id);

        /// @param database Active weapon database.
        /// @return Number of local instance slots, including the inline pool.
        static std::size_t GetCapacity(const black::WeaponDatabase& database) noexcept;

        /// @param database Active weapon database.
        /// @param index Local instance slot.
        /// @return Occupied weapon, or null if vacant or out of bounds.
        static black::WeaponInstance* Find(black::WeaponDatabase& database, std::size_t index) noexcept;

        /// @param database Active weapon database.
        /// @param weapon Candidate instance.
        /// @return Occupied local slot if the instance belongs to this database.
        static std::optional<std::size_t> Index(const black::WeaponDatabase& database, const black::WeaponInstance& weapon) noexcept;

        /// Releases both modes and returns an unequipped weapon to its page.
        ///
        /// @param database Active weapon database.
        /// @param weapon Weapon removed from an inventory by the caller.
        /// @return Whether the title released this live slot.
        /// @note Clear the inventory reference on success. Use WeaponInstance::Release instead
        ///       if the caller will immediately reinitialize the same instance.
        static bool Release(black::WeaponDatabase& database, black::WeaponInstance& weapon);
    };
}
