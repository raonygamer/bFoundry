#pragma once

#include <foundry/black/Camera.hpp>
#include <foundry/black/ScriptObject.hpp>

namespace black
{
    /// @note 0x1E12F2 indexes these entries in units of 24 bytes.
    struct PickupEquipment
    {
        std::uint64_t Item;   ///< Inventory definition hash.
        std::uint64_t Model;  ///< World model hash.
        std::uint8_t Weapon;  ///< Weapon ID compared by the drop at 0x1E0EE6.
        Padding<7> Unknown11; ///< Remaining catalog metadata.
    };

    /// @note The switch at 0x1E12B2 sums preceding model counts in file order.
    struct PickupCatalog
    {
        std::array<std::uint8_t, 5> Counts;  ///< Equipment, ammunition, health, objectives, attachments.
        Padding<3> Unknown5;                 ///< Alignment.
        GPointer<PickupEquipment> Equipment; ///< Equipment definitions in variant order.
    };

    static_assert(offsetof(PickupEquipment, Weapon) == 0x10 && sizeof(PickupEquipment) == 24 && offsetof(PickupCatalog, Equipment) == 8);

    /// @note 0x1E4580 advances one instance and fires its script links before detaching them.
    struct Pickup
    {
        ScriptObject Object;                             ///< Script identity and collection actions.
        Padding<0x13B - sizeof(ScriptObject)> Unknown18; ///< Model and collection state.
        std::uint8_t Active;                             ///< Occupied slot.
        Padding<0x154 - 0x13C> Unknown13C;               ///< Item properties.
        std::uint8_t Removing;                           ///< Pending removal at the next update.
        Padding<0x160 - 0x155> Unknown155;               ///< Remaining instance state.

        /// Advances the pickup by the supplied frame time.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<Pickup>>, float)>::Resolved Update;
    };

    static_assert(offsetof(Pickup, Active) == 0x13B && offsetof(Pickup, Removing) == 0x154 && sizeof(Pickup) == 0x160);

    /// Loaded pickup models for the active level.
    /// @note 0x1E132E looks up the model and 0x1E1354 inserts the instance into the world.
    struct PickupManager
    {
        std::array<Pickup, 64> Items;          ///< Mission instances.
        GPointer<GPointer<void>> Models;       ///< Model table in file order.
        std::array<std::uint8_t, 64> Occupied; ///< Runtime resource tables.
        GPointer<PickupCatalog> Catalog;       ///< Current model counts.
        /// Cell containing the active manager.
        FOUNDRY_API static GPointer<GPointer<PickupManager>>::Resolved Current;
        /// Queues removal of the pickup in ESI from the manager in ECX (0x1BED90).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<PickupManager>>, InRegister<bjit::guest::Register::ESI, GPointer<Pickup>>, std::uint32_t)>::Resolved Remove;
        /// Creates a world pickup from a resident variant and an aligned transform.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<PickupManager>>, std::uint32_t, std::uint32_t, GPointer<CameraMatrix>)>::Resolved Spawn;
    };

    static_assert(offsetof(PickupManager, Models) == 0x5800 && offsetof(PickupManager, Catalog) == 0x5844);
}
