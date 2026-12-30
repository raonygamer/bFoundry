#pragma once

#include <foundry/GPages.hpp>
#include <foundry/black/PickupManager.hpp>

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

namespace foundry::fixes
{
    /// Pages lent to one mission. BLACK can hold an item's address in a spatial tree,
    /// a trigger, a solver or the player's nearest item until the mission is torn down.
    class FOUNDRY_API PickupPages
    {
    public:
        using Manager = black::PickupManager;                                             ///< An additional page has the identical stride and occupancy table.
        static constexpr std::size_t Width = std::tuple_size_v<decltype(Manager::Items)>; ///< Slots scanned by one pass.

        /// The private storage normally allocated in the boot arena by 0x1CACE0.
        ///
        /// @note The query at 0x7B8C0 with (1, 0) yields 0x104 bytes aligned to 16.
        ///       The second constructor takes 0x60 bytes at 0x1CAD42. Both build internal pointers.
        struct alignas(16) Resources
        {
            alignas(16) std::array<std::byte, 0x110> Body; ///< Single-body assembly at Pickup +0x128.
            alignas(16) std::array<std::byte, 0x60> Shape; ///< Collision primitive at Pickup +0xB8.
        };

        /// A stable guest allocation including every per-item resource.
        struct alignas(16) Page
        {
            Manager Slots;                          ///< Native page and occupancy.
            std::array<Resources, Width> Instances; ///< Private storage in the same order as Slots.
        };

        /// @param manager Root of the newly initialized mission.
        /// @note Called only at a native reset after the previous world has retired.
        void Reset(Manager& manager) noexcept
        {
            pages.Clear();
            owner = &manager;
            first = 0;
        }

        /// @param manager Manager observed by a caller.
        /// @return Whether this manager owns these additional slots.
        bool Owns(const Manager& manager) const noexcept
        {
            return owner == &manager;
        }

        /// @return Number of extra pages, excluding the original one.
        std::size_t Count() const noexcept
        {
            return pages.GetSize();
        }

        /// @param index Zero-based additional page.
        /// @return Manager in committed guest storage.
        Manager& Get(std::size_t index) const noexcept
        {
            return *GPointer<Manager>(pages[index]);
        }

        /// @param manager One native page.
        /// @param pickup Candidate slot.
        /// @return Index inside this page if the address is exactly the start of a record.
        static std::optional<std::size_t> Locate(const Manager& manager, const black::Pickup& pickup) noexcept
        {
            const auto offset = reinterpret_cast<std::uintptr_t>(&pickup) - reinterpret_cast<std::uintptr_t>(manager.Items.data());
            if (offset >= sizeof(manager.Items) || offset % sizeof(black::Pickup))
                return {};
            return offset / sizeof(black::Pickup);
        }

        /// @param manager A native page.
        /// @return The same slot the loop at 0x1CE390 would take, excluding pending removals.
        static std::optional<std::size_t> Free(const Manager& manager) noexcept
        {
            for (std::size_t i = 0; i < Width; ++i)
                if (!manager.Occupied[i] && !manager.Items[i].Removing)
                    return i;
            return {};
        }

        /// @param item Address being removed or inspected.
        /// @return Global slot within an additional page, even when removal is pending.
        std::optional<std::size_t> Locate(const black::Pickup& item) const noexcept
        {
            if (const auto page = pages.Find(GPointer<const black::Pickup>::Of(&item).GetAddress()))
                if (const auto local = Locate(Get(*page), item))
                    return (*page + 1) * Width + *local;
            return {};
        }

        /// @param slot Global slot number, including the original page.
        /// @note An item may still be linked for a frame after occupancy is cleared.
        void Revisit(std::size_t slot) noexcept
        {
            if (slot >= Width)
                first = std::min(first, slot / Width - 1);
        }

        /// @param start Guest address of a page whose loop just finished.
        /// @return Next page, or null when the native loop should finish.
        GPointer<Manager> Next(bjit::guest::Address start) const noexcept
        {
            if (!owner || !Count())
                return nullptr;
            if (start == GPointer<Manager>::Of(owner).GetAddress())
                return GPointer<Manager>(pages[0]);
            if (const auto page = pages.Find(start); page && pages[*page] == start && *page + 1 < Count())
                return GPointer<Manager>(pages[*page + 1]);
            return nullptr;
        }

        /// @param machine Guest storage owner.
        /// @param construct Builds all native resources before publishing the page.
        /// @tparam Constructor Callable taking the fully backed page.
        /// @return Free extra slot or no value. A failed reservation leaves existing addresses valid.
        template <typename Constructor>
        std::optional<std::size_t> Prepare(bjit::guest::Machine& machine, Constructor construct)
        {
            if (!owner || !owner->Items.front().Object.Methods)
                return {};
            for (auto i = first; i < Count(); ++i)
            {
                const auto& page = Get(i);
                if (const auto local = Free(page))
                    return (i + 1) * Width + *local;
                if (i == first && !std::ranges::contains(page.Occupied, 0))
                    ++first;
            }

            GAllocation storage;
            if (!storage.Reserve(machine, sizeof(Page)))
                return {};
            const GPointer<Page> page(storage.GetAddress());
            std::construct_at(page.Get());
            page->Slots.Catalog = owner->Catalog;
            page->Slots.Models = owner->Models;
            for (auto& item : page->Slots.Items)
                item.Object.Methods = owner->Items.front().Object.Methods;
            if (!construct(*page))
                return {};
            if (!pages.Append(std::move(storage)))
                return {};
            return Count() * Width;
        }

    private:
        Manager* owner = nullptr; ///< Original manager, alive through the mission.
        GPages pages;             ///< Storage moves by ownership only.
        std::size_t first = 0;    ///< Pages before this one are known full.
    };
}
