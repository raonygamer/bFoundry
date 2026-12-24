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

    /// @note USA 0x1EAE6A indexes ammunition definitions, 0x1EAE9E reads the number of rounds.
    struct PickupAmmo
    {
        std::uint32_t Pool;   ///< Reserve index.
        Padding<4> Unknown4;  ///< Unmapped catalog data.
        std::uint64_t Model;  ///< Model name.
        std::uint16_t Rounds; ///< Amount in a full box.
        Padding<6> Unknown12; ///< Remaining record.
    };

    /// @note USA 0x1EAECC through 0x1EAEE1 look up the weapon from this sixteen-byte record.
    struct PickupAttachment
    {
        std::uint64_t Item;  ///< Compatible weapon definition key.
        std::uint64_t Model; ///< Pickup model.
    };

    static_assert(sizeof(PickupAmmo) == 24 && offsetof(PickupAmmo, Pool) == 0 && offsetof(PickupAmmo, Model) == 8 && offsetof(PickupAmmo, Rounds) == 0x10);
    static_assert(sizeof(PickupAttachment) == 16 && offsetof(PickupAttachment, Item) == 0 && offsetof(PickupAttachment, Model) == 8);

    /// @note The switch at 0x1E12B2 sums preceding model counts in file order.
    struct PickupCatalog
    {
        std::array<std::uint8_t, 5> Counts;           ///< Equipment, ammunition, health, objectives, attachments.
        Padding<3> Unknown5;                          ///< Alignment.
        GPointer<PickupEquipment> Equipment;          ///< Equipment definitions in variant order.
        GPointer<const PickupAmmo> Ammunition;        ///< Ammo boxes and grenade bundles.
        Padding<8> Unknown10;                         ///< Health and objective tables.
        GPointer<const PickupAttachment> Attachments; ///< Suppressor definitions.
    };

    static_assert(offsetof(PickupEquipment, Weapon) == 0x10 && sizeof(PickupEquipment) == 24 && offsetof(PickupCatalog, Equipment) == 8);

    static_assert(offsetof(PickupCatalog, Ammunition) == 0x0C && offsetof(PickupCatalog, Attachments) == 0x18);

    /// @note 0x1E4580 advances one instance and fires its script links before detaching them.
    struct Pickup
    {
        ScriptObject Object;                            ///< Script identity and collection actions.
        Padding<0xA0 - sizeof(ScriptObject)> Unknown18; ///< Unmapped object transform.
        std::array<float, 4> Position;                  ///< Contact position read by 0x1EAD0B.
        Padding<0x13B - 0xB0> UnknownB0;                ///< Model and collision state.
        std::uint8_t Active;                            ///< Occupied slot.
        Padding<4> Unknown13C;                          ///< Unmapped instance metadata.
        std::uint32_t Kind;                             ///< Dispatch table category at 0x1EAD53.
        Padding<4> Unknown144;                          ///< Unmapped properties.
        std::uint8_t Variant;                           ///< Catalog index at 0x1EADAC and 0x1C9DE1.
        Padding<7> Unknown149;                          ///< Per-item effects.
        std::uint16_t Rounds;                           ///< Loaded rounds transferred at 0x1C9E7E.
        std::uint8_t Flags;                             ///< Bit 3 selects the non-pool removal path at 0x1BED90.
        Padding<1> Unknown153;                          ///< Unmapped instance flag.
        std::uint8_t Removing;                          ///< Pending removal at the next update.
        Padding<0x160 - 0x155> Unknown155;              ///< Remaining instance state.

        /// Advances the pickup by the supplied frame time.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<Pickup>>, float)>::Resolved Update;
    };

    static_assert(offsetof(Pickup, Position) == 0xA0 && offsetof(Pickup, Kind) == 0x140 && offsetof(Pickup, Variant) == 0x148);
    static_assert(offsetof(Pickup, Rounds) == 0x150 && offsetof(Pickup, Flags) == 0x152);
    static_assert(offsetof(Pickup, Active) == 0x13B && offsetof(Pickup, Removing) == 0x154 && sizeof(Pickup) == 0x160);

    /// Loaded pickup models for the active level.
    /// @note 0x1E132E looks up the model and 0x1E1354 inserts the instance into the world.
    struct PickupManager
    {
        std::array<Pickup, 64> Items;          ///< Mission instances.
        GPointer<GPointer<void>> Models;       ///< Model table in file order.
        std::array<std::uint8_t, 64> Occupied; ///< Runtime resource tables.
        GPointer<PickupCatalog> Catalog;       ///< Current model counts.
        GPointer<Pickup> Nearest;              ///< Weapon selected for interaction at 0x1EAD89.
        /// Player swap and soldier drop, manager in EAX. USA 0x1E2A45 passes a weapon ID, pose, two motion vectors and loaded rounds.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<PickupManager>>, std::uint32_t, GPointer<CameraMatrix>, GPointer<void>, GPointer<void>, std::uint32_t)>::Resolved DropWeapon;
        /// Cell containing the active manager.
        FOUNDRY_API static GPointer<GPointer<PickupManager>>::Resolved Current;
        /// Queues removal of the pickup in ESI from the manager in ECX (0x1BED90).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<PickupManager>>, InRegister<bjit::guest::Register::ESI, GPointer<Pickup>>, std::uint32_t)>::Resolved Remove;
        /// Creates a world pickup from a resident variant and an aligned transform.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<PickupManager>>, std::uint32_t, std::uint32_t, GPointer<CameraMatrix>)>::Resolved Spawn;
    };

    static_assert(offsetof(PickupManager, Occupied) == 0x5804 && offsetof(PickupManager, Nearest) == 0x5848);
    static_assert(offsetof(PickupManager, Models) == 0x5800 && offsetof(PickupManager, Catalog) == 0x5844);
}
