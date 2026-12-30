#pragma once

#include <foundry/GAllocation.hpp>
#include <foundry/black/Collision.hpp>
#include <foundry/black/Game.hpp>

#include <limits>

namespace foundry::fixes::detail
{
    /// Identity follows the loaded file when its owner moves out of a native bank.
    /// Only the title thread captures and releases these identities.
    struct FOUNDRY_API UnitGeneration
    {
        std::array<std::uint64_t, 2> Banks = {}; ///< Zero for an unused bank.
        std::uint64_t Last = 0;                  ///< Never reset at a mission change.

        /// @param bank Index of a regular bank holding ready geometry.
        /// @return The current serial, assigning a new one on first use after release.
        std::uint64_t Get(std::size_t bank) noexcept
        {
            auto& id = Banks[bank];
            if (!id)
            {
                id = ++Last;
            }
            return id;
        }
    };

    /// Descriptors presented to the loader when a bank can no longer reuse the original pages.
    struct FOUNDRY_API UnitStorage
    {
        black::LevelArena Geometry; ///< Geometry, sectors and all unit props.
        black::LevelArena Stage;    ///< Script storage and stage-specific models.

        /// @param arena Level arena selected by the original slot.
        /// @return Validated size, or zero for an inactive, inconsistent or empty range.
        static std::uint32_t Size(const black::LevelArena& arena) noexcept
        {
            if (!arena.Enabled || !arena.Base || arena.Top < arena.Base || arena.End < arena.Top)
            {
                return 0;
            }
            return arena.End.GetAddress() - arena.Base.GetAddress();
        }

        /// @param arena Original descriptor to replicate.
        /// @param base New allocation.
        /// @param size Usable bytes.
        /// @return Empty descriptor with the original flags and alignment.
        static black::LevelArena Place(black::LevelArena arena, GPointer<std::byte> base, std::uint32_t size) noexcept
        {
            arena.Base = arena.Storage = arena.Top = base;
            arena.End = base + size;
            arena.Last = nullptr;
            return arena;
        }

        /// Validates the complete pair before asking for pages. Both streams can contain
        /// resources the GPU accesses through physical offsets.
        ///
        /// @param allocation Owner of the new arena pair.
        /// @param machine Title machine.
        /// @param geometry Current geometry descriptor.
        /// @param stage Current stage descriptor.
        /// @return Whether both aligned ranges are available.
        bool Reserve(GAllocation& allocation, bjit::guest::Machine& machine, const black::LevelArena& geometry, const black::LevelArena& stage)
        {
            const auto first = Size(geometry);
            const auto second = Size(stage);
            const auto split = (std::uint64_t(first) + 127) & ~std::uint64_t(127);
            const auto bytes = split + second;
            if (!first || !second || bytes > std::numeric_limits<std::uint32_t>::max() || !allocation.ReservePhysical(machine, static_cast<std::uint32_t>(bytes)))
            {
                return false;
            }
            const GPointer<std::byte> base(allocation.GetAddress());
            Geometry = Place(geometry, base, first);
            Stage = Place(stage, base + split, second);
            return true;
        }

        /// Only the world-facing portion of a slot survives. Its script and trigger storage
        /// belong exclusively to the original slot, which may be released immediately.
        ///
        /// @param source Unit still resident in the regular pair.
        /// @param destination Zeroed descriptor allocated for the remainder of the mission.
        static void Keep(const black::UnitSlot& source, black::UnitSlot& destination) noexcept
        {
            destination.State = black::UnitSlot::Ready;
            destination.Resident = source.Resident;
            destination.Requested = source.Resident;
            destination.Geometry = source.Geometry;
            destination.Sectors = source.Sectors;
            destination.Compact = source.Compact;
            destination.Compound = source.Compound;
            destination.CompactCount = source.CompactCount;
            destination.CompoundCount = source.CompoundCount;
            destination.Active = 1;
            destination.Bank = source.Bank;
            destination.Grass = source.Grass;
            destination.Grass.VisibleCount = 0;
            destination.Meshes = source.Meshes;
        }

        /// @param world World whose native handover is in progress.
        /// @param slot Slot awaiting deactivation.
        /// @return Whether the other active bank has taken over and this one is being
        ///         recycled by the normal forward transition at 0x1F115B.
        static bool Retiring(const black::World& world, const black::UnitSlot& slot) noexcept
        {
            if (!world.Definition || !world.Level || world.LoadState != black::UnitSlot::Ready || world.UnloadState != 0x1D || slot.State != black::UnitSlot::Ready || !slot.Active || slot.Resident < 1 || slot.Resident != world.Unit - 1 || world.Unit > world.Definition->UnitCount)
            {
                return false;
            }
            const auto current = world.GetSlot();
            const auto& next = world.Slots[current];
            const auto requested = world.Unit < world.Definition->UnitCount ? world.Unit + 1 : -1;
            return &slot == &world.Slots[1 - current] && slot.Bank == 1 - current && slot.Requested == requested && next.Active && next.Resident == world.Unit && next.State == black::UnitSlot::Ready;
        }
    };
}
