#pragma once

#include <foundry/Export.hpp>
#include <foundry/GAllocation.hpp>
#include <foundry/black/MissionObjects.hpp>

namespace foundry::fixes
{
    /// Sparse title indices that can grow independently of the permanent records.
    /// Allocate replacement tables before invoking any game constructors.
    class FOUNDRY_API ActorTables
    {
    public:
        /// @param machine Guest address space.
        /// @param pool Body lists before expansion.
        /// @param manager Controllers and native behaviour slots.
        /// @param animations Animation workspaces, including transition slots.
        /// @param additional Number of new soldiers to be constructed.
        /// @return False on incompatible arrays, overflow or allocation failure. No title state changes.
        bool Reserve(bjit::guest::Machine& machine, const black::CharacterPool& pool, const black::AIManager& manager, const black::AnimationStorage& animations, std::uint32_t additional);

        /// Commits the tables after all storage has been reserved. Slot numbers and existing
        /// pointers survive growth. New workspace owners are assigned by the native rig constructor.
        ///
        /// @param pool Free and living lists to expand.
        /// @param manager Owns the behaviour table.
        /// @param animations Animation manager to extend.
        /// @param blocks First of two new workspaces per additional rig.
        /// @param old Receives any old directory so an in-progress iteration remains valid.
        void Publish(black::CharacterPool& pool, black::AIManager& manager, black::AnimationStorage& animations, GPointer<std::byte> blocks, GAllocation& old) noexcept;

        /// @return Combined living and fading actor ranking space, or null for the original table.
        GPointer<black::ActorDetail> GetRanks() const noexcept
        {
            return current.Ranks;
        }

    private:
        /// A single allocation holds the arrays with independent element strides.
        struct Directory
        {
            GAllocation Storage;                         ///< Owns every range below.
            GPointer<GPointer<black::Character>> Free;   ///< All bodies, including the death queue allowance.
            GPointer<GPointer<black::Character>> Living; ///< Active actors.
            GPointer<GPointer<void>> Behaviours;         ///< Objects used by the navigation manager.
            GPointer<GPointer<std::byte>> Blocks;        ///< Permanent animation workspaces.
            GPointer<GPointer<std::byte>> Active;        ///< Workspaces in use.
            GPointer<black::ActorDetail> Ranks;          ///< Distance sort scratch.
            GPointer<std::uint8_t> Used;                 ///< Occupied behaviour slots.
            std::uint32_t Capacity = 0;                  ///< Reserved active slots, including unconstructed ones.
        };

        Directory current;       ///< Index presented to the game.
        Directory pending;       ///< Next geometric expansion.
        std::uint32_t count = 0; ///< Records to publish on success.
    };
}
