#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

/// @file
/// What BLACK's characters carry, and what a checkpoint keeps of it (USA default.xbe).

namespace black
{
    using foundry::Padding;

    struct Character;
    struct WeaponInstance;

    /// A character's weapons, the one in hand among them, and their ammunition.
    ///
    /// @note Embedded in a character at +0x278, which the weapons' making points each instance at (0x1C9FB1). The
    ///       player's setup gives it two slots (0x1E67F3). The pickup's check, the take, the release, the pickup's
    ///       prompt and the statistics go through the slots up to SlotCount; the switch, the first-person preload and
    ///       CanTake know the first two alone.
    struct Inventory
    {
        /// What State is.
        enum class Activity : std::uint32_t
        {
            None = 0,      ///< Nothing; the first-person model of the weapon to switch to loads ahead (0x1F0814).
            Taking = 1,    ///< Waits for the model of the weapon being picked up, then calls Take (0x1F0798).
            Switching = 2, ///< Waits for the model of the other slot's weapon, then draws it (0x1F06C4).
        };

        /// Rounds carried outside the weapons, by kind of ammunition.
        std::array<std::uint16_t, 10> Ammo;
        /// Whether the character owns each weapon's suppressor, by WeaponInstance::ID.
        GPointer<std::uint8_t> Suppressors;
        std::uint8_t SuppressorCount; ///< Entries in Suppressors: the weapons the game knows (0x1C9C08).
        Padding<3> Unknown19;         ///< Unmapped bytes before Owner.
        GPointer<Character> Owner;    ///< Who carries it.
        /// The weapons carried, SlotCount of them, null where a slot is empty; use GetSlots.
        GPointer<GPointer<WeaponInstance>> Slots;
        /// Equipped instance, reused on a swap.
        ///
        /// @note The weapon in hand, from the weapons' pool (0x1DA5E5), which the game's own swap (0x1E88B9)
        ///       reinitializes in place.
        GPointer<WeaponInstance> Weapon;
        /// The weapon being drawn, which becomes Weapon (0x1D3A97).
        GPointer<WeaponInstance> Next;
        /// Current view magnification.
        ///
        /// @note The view's magnification, which the zoom's update at 0x1BB2BA steps toward the weapon's.
        float Zoom;
        /// The name of the weapon being picked up, as WeaponDefinition::Name.
        std::uint64_t Pickup;
        Activity State;             ///< What the inventory is busy with.
        float Delay;                ///< Seconds before the change that State waits for may happen.
        std::uint16_t PickupRounds; ///< Rounds in the weapon being picked up.
        std::int8_t SlotCount;      ///< Entries in Slots.
        /// The slot of the weapon in hand, or -1 before one is drawn.
        ///
        /// @note 0 or 1: the first-person animator holds an animation set for each of two slots (0x17ED4A, at +0x398,
        ///       0x6C apart) and an animator (0x1DEF4B, at +0x470, 0x240 apart), with other fields right after.
        std::int8_t Slot;
        std::int8_t PickupID; ///< The number of the weapon being picked up.
        std::uint8_t Busy;    ///< Set from the start of a change until the new weapon is drawn.
        Padding<2> Unknown46; ///< Unmapped bytes to the end of Inventory.

        /// @return Every slot, empty ones included; none before the slots are made.
        /// @note Valid while the character's level is loaded.
        std::span<GPointer<WeaponInstance>> GetSlots() const noexcept
        {
            return Slots && SlotCount > 0 ? std::span<GPointer<WeaponInstance>>(Slots.Get(), static_cast<std::size_t>(SlotCount)) : std::span<GPointer<WeaponInstance>>();
        }

        /// Makes the slots anew, all empty, from the game's memory arena.
        ///
        /// @note (inventory in ESI, count in AL): sets SlotCount and allocates Slots. Those it had are not freed:
        ///       the arena (0x2D12E8) is made once, as the game starts (0xE1A53). Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Inventory>>, InRegister<bjit::guest::Register::EAX, std::uint32_t>)>::Resolved SetSlots;
        /// Whether a weapon lying on the ground is one the player may ask for.
        ///
        /// @note (inventory in EAX, weapon's number): false while Busy, or where the first or the second slot holds
        ///       that weapon. The use button's handler calls it before the pickup's check (0x1ECA9A). Ret 4.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EAX, GPointer<Inventory>>, std::uint32_t)>::Resolved CanTake;
        /// @note USA 0x1EAE7F compares carried quantities against this table before accepting a box.
        FOUNDRY_API static GPointer<const std::uint16_t>::Resolved Limits;
        /// Adds ammo to one reserve and clamps to the retail maximum. USA 0x1EAEA3 passes the amount on the stack.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<Inventory>>, InRegister<bjit::guest::Register::EAX, std::uint32_t>, std::uint32_t)>::Resolved AddAmmo;
        /// Takes a magazine's rounds from one reserve where it holds that many.
        ///
        /// @note (inventory in ESI, reserve in EDX, rounds in CL): false and no change otherwise. The reload of a
        ///       weapon that discards its magazine is the one caller (0x1EFF0A). Plain ret.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::ESI, GPointer<Inventory>>, InRegister<bjit::guest::Register::EDX, std::uint32_t>, InRegister<bjit::guest::Register::ECX, std::uint32_t>)>::Resolved TakeAmmo;
        /// Sets every reserve to the title's initial count and clears the suppressors owned.
        ///
        /// @note (inventory in ECX): copies the ten counts at 0x288CF0. Called for a character the AI runs
        ///       (0x1DA5A0) and at the player's respawn (0x1DEE37), before either is given its rounds. Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<Inventory>>)>::Resolved ResetAmmo;
        /// Starts taking the nearest weapon. USA 0x1ECAA7 passes one to replace a full slot, 0x1F068F passes zero to check availability without taking it.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EDI, GPointer<Inventory>>, std::uint32_t)>::Resolved BeginTake;
        /// Takes the weapon PickupID names and draws it.
        ///
        /// @note (inventory in EAX): puts it in the first empty slot; with none empty, drops the weapon in hand and
        ///       puts it in its place (0x1E2954). Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Inventory>>)>::Resolved Take;
    };

    static_assert(offsetof(Inventory, Suppressors) == 0x14 && offsetof(Inventory, Owner) == 0x1C && offsetof(Inventory, Slots) == 0x20);
    static_assert(offsetof(Inventory, Weapon) == 0x24 && offsetof(Inventory, Next) == 0x28 && offsetof(Inventory, Zoom) == 0x2C);
    static_assert(offsetof(Inventory, Pickup) == 0x30 && offsetof(Inventory, State) == 0x38 && offsetof(Inventory, Delay) == 0x3C);
    static_assert(offsetof(Inventory, PickupRounds) == 0x40 && offsetof(Inventory, SlotCount) == 0x42 && offsetof(Inventory, Slot) == 0x43);
    static_assert(offsetof(Inventory, PickupID) == 0x44 && offsetof(Inventory, Busy) == 0x45 && sizeof(Inventory) == 0x48);

    /// What the player starts a mission or a checkpoint with.
    ///
    /// @note In the player's character at +0x3C0. The player's respawn (0x1DEC70) reads it: SetDefault fills it first
    ///       where no checkpoint was reached (0x1DECCD); otherwise it holds what Save put there.
    struct Loadout
    {
        /// The names of the weapon in hand and of the other, as WeaponDefinition::Name; zero for none.
        std::array<std::uint64_t, 2> Weapons;
        float Health;                           ///< Share of full health.
        std::array<std::uint32_t, 10> Ammo;     ///< As Inventory::Ammo.
        std::array<std::uint32_t, 2> Rounds;    ///< Rounds in each of Weapons.
        std::uint32_t HealthPacks;              ///< As Character::HealthPacks.
        std::uint32_t Player;                   ///< Which of the world's players it is: 0, the only one.
        std::array<std::uint8_t, 2> Suppressed; ///< As WeaponInstance::Suppressed, for each of Weapons.
        std::array<std::uint8_t, 2> Owned;      ///< Whether the player owns the suppressor of each of Weapons.
        /// As Inventory::Suppressors, for every weapon, which the respawn also restores (0x1DF26D).
        GPointer<std::uint8_t> Suppressors;

        /// Keeps what the player carries, at a checkpoint.
        ///
        /// @note (loadout in EBX, checkpoint in EAX): reads the weapon in hand and the one in the other of the first
        ///       two slots. Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<Loadout>>, InRegister<bjit::guest::Register::EAX, std::uint32_t>)>::Resolved Save;
        /// Fills it with what the mission gives the player.
        ///
        /// @note (loadout in ESI, the level's start): ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Loadout>>, GPointer<const void>)>::Resolved SetDefault;
    };

    static_assert(offsetof(Loadout, Health) == 0x10 && offsetof(Loadout, Ammo) == 0x14 && offsetof(Loadout, Rounds) == 0x3C);
    static_assert(offsetof(Loadout, HealthPacks) == 0x44 && offsetof(Loadout, Player) == 0x48 && offsetof(Loadout, Suppressed) == 0x4C);
    static_assert(offsetof(Loadout, Owned) == 0x4E && offsetof(Loadout, Suppressors) == 0x50 && sizeof(Loadout) == 0x58);
}
