#pragma once

#include <foundry/Export.hpp>

#include <foundry/arsenal/AmmoType.hpp>
#include <foundry/arsenal/detail/AmmoCatalog.hpp>
#include <foundry/arsenal/detail/AmmoReserves.hpp>
#include <foundry/black/Inventory.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

namespace foundry::arsenal
{
    /// Owns every kind of ammunition: BLACK's ten and those mods register after them.
    ///
    /// A weapon names its kind in WeaponOptics::AmmoKind. BLACK has room for ten in Inventory::Ammo, all in use, so
    /// the registry keeps the rounds of the added kinds itself and answers wherever the title's code counts, spends,
    /// refills or saves them. The ten stay where BLACK keeps them and are only read and written here by the same calls.
    ///
    /// @code
    /// auto& ammo = foundry::GetRuntime().GetAmmo();
    /// const auto kind = ammo.Register({ .Name = "my_mod:heavy_slug", .Limit = 20, .Box = 5 });
    /// @endcode
    ///
    /// @note On the title's thread only. A number given to a name lasts for the session, across reloads of the mod.
    class FOUNDRY_API AmmoRegistry
    {
    public:
        /// Kinds BLACK shipped with, numbered from zero.
        static constexpr std::uint32_t RetailKinds = static_cast<std::uint32_t>(std::tuple_size_v<decltype(black::Inventory::Ammo)>);
        /// Most kinds there can be, BLACK's included.
        static constexpr std::uint32_t MostKinds = RetailKinds + AmmoReserves::Width;

        /// Takes over the title's reads and writes of reserves.
        ///
        /// @param guestMachine Machine running the title, kept for the registry's lifetime.
        /// @note Where the title's code is not as expected it changes nothing, and Register refuses every type.
        explicit AmmoRegistry(bjit::guest::Machine& guestMachine);
        /// Keeps the hooks bound to one owner.
        AmmoRegistry(const AmmoRegistry&) = delete;
        /// Prevents replacing the storage the title's code is directed to.
        AmmoRegistry& operator=(const AmmoRegistry&) = delete;

        /// @return Whether kinds can be added in this release of the title.
        bool IsAvailable() const noexcept
        {
            return available;
        }

        /// Adds a kind, or updates the one with the same name.
        ///
        /// @param type Its name, limit and box size.
        /// @return Number for WeaponOptics::AmmoKind, or nothing for an invalid name, no limit, one of BLACK's own
        ///         names or no room.
        std::optional<std::uint32_t> Register(AmmoType type);

        /// @param name Qualified name, BLACK's own being "black:pistol", "black:shotgun", "black:smg", "black:rifle",
        ///        "black:rocket", "black:launched_grenade", "black:sniper", "black:hand_grenade", "black:heavy" and
        ///        "black:magnum".
        /// @return Its number, or nothing.
        std::optional<std::uint32_t> Find(std::string_view name) const noexcept;

        /// @param kind Number of a kind.
        /// @return Its qualified name, empty for an unknown number. Valid until the next Register.
        std::string_view GetName(std::uint32_t kind) const noexcept;

        /// @param kind Number of a kind.
        /// @return Most rounds a character carries of it, zero for an unknown number.
        std::uint16_t GetLimit(std::uint32_t kind) const noexcept;

        /// @param kind Number of an added kind.
        /// @return Its definition, or null for BLACK's own and unknown numbers. Valid until the next Register.
        const AmmoType* Get(std::uint32_t kind) const noexcept
        {
            return added.Get(kind);
        }

        /// @param inventory Who carries it.
        /// @param kind Number of a kind.
        /// @return Rounds carried outside the weapons, zero for an unknown number.
        std::uint16_t GetReserve(const black::Inventory& inventory, std::uint32_t kind) const noexcept;
        /// @param loadout What a mission or checkpoint starts with.
        /// @param kind Number of a kind.
        /// @return Rounds given at the next start, zero for an unknown number.
        std::uint32_t GetReserve(const black::Loadout& loadout, std::uint32_t kind) const noexcept;

        /// @param inventory Who carries it.
        /// @param kind Number of a kind, ignored where unknown.
        /// @param rounds New count, reduced to the kind's limit.
        /// @return Rounds carried now.
        std::uint16_t SetReserve(black::Inventory& inventory, std::uint32_t kind, std::uint32_t rounds);
        /// @param loadout What a mission or checkpoint starts with.
        /// @param kind Number of a kind, ignored where unknown.
        /// @param rounds New count, reduced to the kind's limit.
        /// @return Rounds given at the next start now.
        std::uint32_t SetReserve(black::Loadout& loadout, std::uint32_t kind, std::uint32_t rounds);

        /// @param inventory Who picks it up.
        /// @param kind Number of a kind, ignored where unknown.
        /// @param rounds Rounds offered.
        /// @return Rounds that fitted under the limit.
        std::uint16_t Add(black::Inventory& inventory, std::uint32_t kind, std::uint32_t rounds);

        /// Spends rounds only where there are enough.
        ///
        /// @param inventory Who carries it.
        /// @param kind Number of a kind.
        /// @param rounds Rounds wanted.
        /// @return Whether they were taken.
        bool Take(black::Inventory& inventory, std::uint32_t kind, std::uint32_t rounds);

    private:
        /// @param kind Number of a kind.
        /// @return Whether the registry stores its rounds.
        bool Owns(std::uint32_t kind) const noexcept
        {
            return added.Get(kind) != nullptr;
        }

        /// @param owner Inventory or loadout.
        /// @param kind Number of an added kind.
        /// @return Its rounds, zero for an owner that never had any.
        std::uint16_t Load(bjit::guest::Address owner, std::uint32_t kind) const noexcept;
        /// @param owner Inventory or loadout.
        /// @param kind Number of an added kind.
        /// @return Where its rounds are kept.
        std::uint16_t& Edit(bjit::guest::Address owner, std::uint32_t kind);
        /// @param from Inventory or loadout read.
        /// @param to Inventory or loadout replaced.
        void Copy(bjit::guest::Address from, bjit::guest::Address to);

        /// Directs the instructions that index Inventory::Ammo by a weapon's kind.
        void RedirectReserves();
        /// Replaces the title's functions that add, spend and clear rounds.
        void ReplaceTransfers();
        /// Keeps the added kinds through checkpoints and mission starts.
        void KeepCheckpoints();

        bjit::guest::Machine& machine; ///< Provides the pages of reserves.
        AmmoCatalog added;             ///< Kinds after BLACK's own.
        AmmoReserves reserves;         ///< Their rounds, by inventory and loadout. Outlives hooks.
        bool available = false;        ///< Whether the title's code uses reserves.
        hooks::OwnedHookGroup hooks;   ///< Registrations removed before the storage they use.
    };
}
