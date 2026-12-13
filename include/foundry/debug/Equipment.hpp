#pragma once

#include <foundry/HookGroup.hpp>
#include <foundry/black/PickupManager.hpp>
#include <map>

namespace foundry::debug
{
    /// Loads nonresident equipment on demand from the mounted game.
    class FOUNDRY_API Equipment
    {
    public:
        /// @param hooks Title-owned streaming hooks.
        void Install(HookGroup& hooks);
        /// @param manager Live level resources.
        /// @param variant Pickup catalog index.
        /// @return Whether the model and inventory definition are valid.
        bool Supply(black::PickupManager& manager, unsigned variant);
        /// @param variant Equipment pickup record.
        /// @return Definition index or -1 for a non-playable item.
        static int Definition(unsigned variant);

    private:
        /// @param model Resource key requested by the pickup.
        /// @return Borrowed model, retained until the title shuts down.
        GPointer<void> Load(std::uint64_t model);
        std::map<std::uint64_t, GPointer<void>> models; ///< Relocated objects, shared across level changes.
        bool available = false;                         ///< Both streaming sites match this release.
    };
}
