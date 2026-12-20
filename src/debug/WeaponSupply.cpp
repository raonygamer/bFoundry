#include <foundry/debug/WeaponSupply.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/Equipment.hpp>
#include <foundry/black/PickupManager.hpp>
#include <foundry/black/ResourceKey.hpp>
#include <foundry/debug/Equipment.hpp>

#include <mutex>
#include <span>

namespace foundry::debug
{
    using namespace black;

    WeaponSupply::WeaponSupply(Equipment& loader) noexcept :
        equipment(loader)
    {
    }

    void WeaponSupply::Install(HookGroup& hooks)
    {
        if (!Resources::FindModel || !StringTable::Current)
        {
            Logger::Warn("equipment: model search unsupported");
            return;
        }
        // The search touches no XMM register, and its callers may know it.
        hooks.HookFunction(Resources::FindModel, [this](auto& original, GPointer<Resources> resources, std::uint32_t low, std::uint32_t high) -> GPointer<void>
        {
            if (const GPointer<void> found = original(resources, low, high))
            {
                return found;
            }
            const std::shared_lock lock(guard);
            const auto found = models.find((static_cast<std::uint64_t>(high) << 32) | low);
            return found != models.end() ? found->second : nullptr;
        }, bjit::guest::BindingTraits());
        installed = sounds.Install(hooks);
    }

    bool WeaponSupply::Require(std::uint64_t weapon)
    {
        // The string table belongs to the resources' manager.
        const GPointer<Resources> resources = installed ? GPointer<Resources>(*StringTable::Current) : nullptr;
        const auto held = ResourceKey::Encode(ResourceKey::Decode(weapon) + "_LOD");
        if (!resources || !held)
        {
            return false;
        }
        const auto supply = [&](std::uint64_t key)
        {
            if (Resources::FindModel(resources, static_cast<std::uint32_t>(key), static_cast<std::uint32_t>(key >> 32)))
            {
                return true;
            }
            const GPointer<void> model = equipment.Load(key);
            if (!model)
            {
                Logger::Warn("equipment: model {} not found", ResourceKey::Decode(key));
                return false;
            }
            const std::unique_lock lock(guard);
            models.emplace(key, model);
            return true;
        };
        bool complete = supply(*held);
        const GPointer<PickupManager> pickups = PickupManager::Current ? *PickupManager::Current : nullptr;
        if (pickups && pickups->Catalog && pickups->Catalog->Equipment)
        {
            for (const PickupEquipment& pickup : std::span(pickups->Catalog->Equipment.Get(), pickups->Catalog->Counts.front()))
            {
                if (pickup.Item == weapon)
                {
                    complete = supply(pickup.Model) && complete;
                }
            }
        }
        return sounds.Require(weapon) && complete;
    }
}
