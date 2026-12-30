#pragma once

#include <foundry/GPages.hpp>
#include <foundry/black/Weapon.hpp>

#include <array>
#include <optional>

namespace foundry::fixes
{
    /// Stores extra instances and modes in the layout used by the title's signed-byte searches.
    class FOUNDRY_API WeaponPages
    {
    public:
        using Database = black::WeaponDatabase; ///< Native allocator view.
        using Weapon = black::WeaponInstance;   ///< One carried weapon.
        using Mode = black::FireMode;           ///< One primary or secondary mode.

        /// @param root The database whose active arrays have just been cleared.
        void Reset(Database& root) noexcept;

        /// @param root Database requested by the caller.
        /// @return Whether the additional pages belong to this database.
        bool Owns(const Database& root) const noexcept
        {
            return owner == &root;
        }

        /// @return Number of extra weapon pages.
        std::size_t GetSize() const noexcept
        {
            return pages.GetSize();
        }

        /// @param page Zero-based additional page.
        /// @return Stable allocator view for that page.
        Database& Get(std::size_t page) const noexcept;

        /// @param machine Title machine providing the mappings.
        /// @param id Weapon definition, already checked by the caller.
        /// @return An allocator with an instance and all requested modes, or null on exhaustion.
        Database* Prepare(bjit::guest::Machine& machine, std::uint32_t id);

        /// @param machine Title machine providing the mappings.
        /// @param weapon Instance being initialized or assigned a new definition.
        /// @param secondary Whether both modes will be constructed.
        /// @return Allocator for both modes, or null on exhaustion.
        Database* Modes(bjit::guest::Machine& machine, const Weapon& weapon, bool secondary);

        /// @param address Address of an instance or mode inside an additional page.
        /// @return Owning allocator or null for the original page.
        Database* Extra(bjit::guest::Address address) const noexcept;

        /// @param root Database requested by the caller.
        /// @param weapon Candidate instance.
        /// @return Global slot if this exact instance is occupied.
        std::optional<std::size_t> Index(const Database& root, const Weapon& weapon) const noexcept;

        /// @param address The weapon or mode about to be returned to its page.
        void Revisit(bjit::guest::Address address) noexcept;

    private:
        /// Fixed strides and small local indices preserve the native instance and mode loops.
        struct Page
        {
            Database View;                                                ///< Same definition table as the root.
            alignas(16) std::array<Weapon, Database::InstanceCount> Guns; ///< Guest transforms require aligned storage.
            std::array<std::uint8_t, Database::InstanceCount> Used;       ///< Title sets one byte on claim.
            std::array<Mode, Database::ModeCount> Modes;                  ///< Both modes are allocated from one page.
            std::array<std::uint8_t, Database::ModeCount> Active;         ///< Title clears one byte per returned mode.
        };

        /// @param machine Guest memory owner.
        /// @return A fresh zeroed allocator view or null on exhaustion.
        Database* Append(bjit::guest::Machine& machine);

        Database* owner = nullptr; ///< Original manager for the current attempt.
        GPages pages;              ///< Additional pages in allocation order.
        std::size_t first = 0;     ///< Earlier pages have no vacant instance.
    };
}
