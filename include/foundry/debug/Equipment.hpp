#pragma once

#include <foundry/HookGroup.hpp>
#include <foundry/black/PickupManager.hpp>
#include <map>

namespace black
{
    struct Character;
}

namespace foundry::debug
{
    /// Loads nonresident equipment on demand from the mounted game.
    class FOUNDRY_API Equipment
    {
    public:
        /// @param hooks Title-owned streaming hooks.
        void Install(HookGroup& hooks);
        /// Queues a zero-delay change through the player's first-person model loader.
        /// @param player Living local character in a ready mission.
        /// @param name Weapon definition key.
        /// @param rounds Rounds to give a newly acquired weapon.
        /// @return Whether the weapon is already equipped or a change was accepted.
        bool Equip(black::Character& player, std::uint64_t name, std::uint16_t rounds);
        /// @param manager Live level resources.
        /// @param variant Pickup catalog index.
        /// @return Whether the model and inventory definition are valid.
        bool Supply(black::PickupManager& manager, unsigned variant);
        /// @param variant Equipment pickup record.
        /// @return Definition index or -1 for a non-playable item.
        static int Definition(unsigned variant);
        /// @param model Resource key of a weapon's model, in hand or as a pickup.
        /// @return Borrowed model, retained until the title shuts down, or null if no level has it.
        GPointer<void> Load(std::uint64_t model);

    private:
        std::map<std::uint64_t, GPointer<void>> models; ///< Relocated objects, shared across level changes.
        bool available = false;                         ///< Both streaming sites match this release.
    };
}
