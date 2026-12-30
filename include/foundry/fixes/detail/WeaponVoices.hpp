#pragma once

#include <foundry/GAllocation.hpp>
#include <foundry/black/Sound.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Expands BLACK's weapon voice table without moving live modes or changing mixer limits.
    class FOUNDRY_API WeaponVoices
    {
    public:
        /// @param hooks Owner of the table for this title.
        static void Install(HookGroup& hooks);

        /// @param machine Guest address space.
        /// @param table Freshly initialized table at sound manager + 0x268.
        /// @return False for invalid input or allocation failure. Leaves the original table usable.
        bool Initialize(bjit::guest::Machine& machine, black::WeaponVoices& table);

        /// @param table Active table after the native search found no free entry.
        /// @return A claimed slot, or null on exhaustion or a stale binding.
        GPointer<black::WeaponSound> Append(black::WeaponVoices& table);

    private:
        /// @param count Number of records needed in both arrays.
        /// @return Whether the requested array prefixes have backing memory.
        bool Ensure(std::uint32_t count);

        GAllocation records;             ///< Stable addresses retained in individual fire modes.
        GAllocation order;               ///< Mutable priority list, independent from the physical records.
        black::WeaponSound initial = {}; ///< Unbound state taken from the native constructor.
        std::uint32_t committed = 0;     ///< Number of accessible records in both arrays.
    };
}
