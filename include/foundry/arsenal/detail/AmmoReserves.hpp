#pragma once

#include <foundry/Export.hpp>
#include <foundry/GPages.hpp>
#include <foundry/GPointer.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace bjit::guest
{
    class Machine;
}

namespace foundry::arsenal
{
    /// Rounds of the added kinds, one block per inventory or loadout, in memory the title's code can address.
    ///
    /// @note On the title's thread only.
    class FOUNDRY_API AmmoReserves
    {
    public:
        static constexpr std::uint32_t Width = 32; ///< Added kinds each owner has room for.
        /// Rounds by added kind, laid out as Inventory::Ammo is.
        using Block = std::array<std::uint16_t, Width>;

        /// Commits the first page.
        ///
        /// @param machine Machine providing the pages.
        /// @return Whether blocks can be lent.
        bool Prepare(bjit::guest::Machine& machine);

        /// @param owner Guest address of an inventory or a loadout.
        /// @return Its rounds, or null where it was never given any.
        const Block* Find(bjit::guest::Address owner) const noexcept;

        /// @param machine Machine providing the pages.
        /// @param owner Guest address of an inventory or a loadout.
        /// @return Its rounds, all zero at first. Where memory ran out, a zeroed block shared by those without one.
        /// @pre Prepare succeeded.
        Block& Access(bjit::guest::Machine& machine, bjit::guest::Address owner);

        /// @param owner Inventory or loadout about to be reused.
        void Clear(bjit::guest::Address owner) noexcept;

    private:
        static constexpr std::uint32_t PerPage = 64; ///< Blocks in each reservation.

        GPages pages;                                                     ///< The first block of the first page is the shared one.
        std::uint32_t used = 0;                                           ///< Blocks lent from all pages.
        std::unordered_map<bjit::guest::Address, GPointer<Block>> blocks; ///< Lent blocks by owner.
    };
}
