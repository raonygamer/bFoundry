#pragma once

#include <foundry/Export.hpp>
#include <foundry/black/Collision.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/MissionObjects.hpp>
#include <foundry/black/PickupManager.hpp>

#include <algorithm>
#include <limits>
#include <span>

namespace foundry::fixes
{
    /// Additional rigid bodies required at the next empty solver. The two streaming
    /// banks, both ragdolls, and all inline colliders retain their original allowance.
    struct FOUNDRY_API PhysicsBudget
    {
        static constexpr std::uint32_t Bodies = std::tuple_size_v<black::PhysicsSystem::OwnerTable>;               ///< Title's initial solver.
        static constexpr std::uint32_t Characters = std::tuple_size_v<decltype(black::PhysicsSystem::Characters)>; ///< Inline character records.
        static constexpr std::uint32_t Props = std::tuple_size_v<decltype(black::PhysicsSystem::Props)>;           ///< Inline single-body records.
        static constexpr std::uint32_t Banks = std::tuple_size_v<decltype(black::World::Slots)>;                   ///< Original streaming slots.
        static constexpr std::uint32_t Pickups = std::tuple_size_v<decltype(black::PickupManager::Items)>;         ///< Physical items per stock pickup table.
        static constexpr std::uint32_t UnitBodies = 4 + 1;                                                         ///< Four meshes and one group per retired bank at 0xDC3A0.
        /// The octree writes 16-bit links at 0xA06C4 and uses 0xFFFF as its sentinel.
        static constexpr std::uint32_t Maximum = std::numeric_limits<std::uint16_t>::max();

        std::uint32_t ExtraCharacters = 0; ///< Additional single-fixture character records.
        std::uint32_t ExtraProps = 0;      ///< Additional single-fixture props and drops.
        std::uint32_t Retained = 0;        ///< Additional mesh and group registrations, counted in units.

        /// A ragdoll can keep the solver pinned across restarts and mission changes.
        /// Reserve for the longest shipped mission while the solver is still empty.
        ///
        /// @param count Units in the incoming mission, including larger custom missions.
        /// @return Capacity for the campaign or the incoming mission, whichever is larger.
        static constexpr PhysicsBudget Campaign(std::uint8_t count) noexcept
        {
            constexpr std::uint8_t LongestMission = 7;
            return Mission(std::max(count, LongestMission));
        }

        /// @param count Total unit count in the mission definition.
        /// @return Room for the authored character and pickup pools of each unit,
        ///         plus the original prop allowance again for every unit kept behind.
        static constexpr PhysicsBudget Mission(std::uint8_t count) noexcept
        {
            const std::uint32_t units = std::max(1u, static_cast<unsigned>(count));
            const auto retained = std::max(units, Banks) - Banks;
            return { black::CharacterPool::Limit * units + 1 - Characters, Pickups * units + retained * Props, retained };
        }

        /// @return Total bodies with wide arithmetic for requests from mods.
        constexpr std::uint64_t Total() const noexcept
        {
            return std::uint64_t(Bodies) + ExtraCharacters + ExtraProps + std::uint64_t(Retained) * UnitBodies;
        }

        /// @param requested Minimums for all pools.
        /// @return Whether the combined requirements fit the index format. Keeps the old values on failure.
        constexpr bool Include(PhysicsBudget requested) noexcept
        {
            requested.ExtraCharacters = std::max(ExtraCharacters, requested.ExtraCharacters);
            requested.ExtraProps = std::max(ExtraProps, requested.ExtraProps);
            requested.Retained = std::max(Retained, requested.Retained);
            if (requested.Total() > Maximum)
            {
                return false;
            }
            *this = requested;
            return true;
        }

        /// @param characters Requested total simultaneous characters.
        /// @param props Requested total simultaneous single-body props.
        /// @return Whether both minimums fit the budget.
        constexpr bool Request(std::uint32_t characters, std::uint32_t props) noexcept
        {
            return Include({ std::max(Characters, characters) - Characters, std::max(Props, props) - Props, 0 });
        }

        /// @param other Minimum number of slots in each pool.
        /// @return Whether the existing tables suffice without growing.
        constexpr bool Covers(PhysicsBudget other) const noexcept
        {
            return ExtraCharacters >= other.ExtraCharacters && ExtraProps >= other.ExtraProps && Retained >= other.Retained;
        }
    };

    /// Stable additional registrations with the same 16-byte alignment and inline
    /// fixture storage as 0xDF530 and 0xDF5E5. Only touched slots enter the update walk.
    ///
    /// @tparam Collider BLACK's prop or character registration.
    template <typename Collider>
    class FOUNDRY_API PhysicsPool
    {
    public:
        /// Registration and the caller-owned storage used by 0xDF120.
        struct alignas(16) Slot
        {
            Collider Record;                 ///< The owner remains null while the slot is free.
            black::PhysicsAssembly Assembly; ///< Constructed by the title.
            black::PhysicsFixture Fixture;   ///< Inline fixture space.
        };

        static_assert(sizeof(Slot) == 0xE0 && offsetof(Slot, Assembly) == 0x50);

        /// @param storage Zeroed slots from the empty solver's storage.
        void Reset(std::span<Slot> storage) noexcept
        {
            slots = storage;
            end = 0;
            first = 0;
        }

        /// @return The number of positions to scan, omitting unused trailing entries.
        std::uint32_t GetEnd() const noexcept
        {
            return end;
        }

        /// @param index Index relative to the first additional registration.
        /// @return The collider for a live registration, or null.
        GPointer<Collider> Get(std::uint32_t index) const noexcept
        {
            if (index >= end || !slots[index].Record.Owner)
            {
                return {};
            }
            return GPointer<Collider>::Of(&slots[index].Record);
        }

        /// @return First reusable index, or the size of the pool if full.
        std::uint32_t Find() const noexcept
        {
            auto index = first;
            while (index < end && slots[index].Record.Owner)
            {
                ++index;
            }
            return index;
        }

        /// @return Whether another registration fits.
        bool Available() const noexcept
        {
            return Find() < slots.size();
        }

        /// Selects a free collider for the immediately following title constructor.
        ///
        /// @return A fresh record and assembly, or null if the pool is full.
        GPointer<Collider> Acquire() noexcept
        {
            const auto index = Find();
            if (index >= slots.size())
            {
                return {};
            }
            auto& slot = slots[index];
            slot = {};
            slot.Record.Assembly = GPointer<black::PhysicsAssembly>::Of(&slot.Assembly);
            first = index;
            end = std::max(end, index + 1);
            return GPointer<Collider>::Of(&slot.Record);
        }

        /// @param record Collider passed to the title's removal routine.
        /// @return Whether this pool owns the exact collider address.
        bool Contains(GPointer<Collider> record) const noexcept
        {
            if (!end)
            {
                return false;
            }
            const auto offset = record.GetAddress() - GPointer<Slot>::Of(slots.data()).GetAddress();
            return offset % sizeof(Slot) == 0 && offset / sizeof(Slot) < end;
        }

        /// Returns an unlinked record to the pool after the solver releases its body.
        ///
        /// @param record Collider previously found by Contains.
        void Release(GPointer<Collider> record) noexcept
        {
            record->Owner = nullptr;
            const auto offset = record.GetAddress() - GPointer<Slot>::Of(slots.data()).GetAddress();
            first = std::min(first, static_cast<std::uint32_t>(offset / sizeof(Slot)));
            while (end && !slots[end - 1].Record.Owner)
            {
                --end;
            }
        }

    private:
        std::span<Slot> slots;   ///< Guest memory owned by the solver's allocation.
        std::uint32_t end = 0;   ///< Upper bound for sparse update loops.
        std::uint32_t first = 0; ///< Lower bound for the next free entry.
    };
}
