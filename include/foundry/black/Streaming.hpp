#pragma once

#include <foundry/Padding.hpp>
#include <foundry/black/UnitProp.hpp>

/// @file
/// BLACK's mission descriptor and the two alternating unit buffers.

namespace black
{
    /// @note The transition at 0x1B73B0 reads UnitCount and the slot calculation uses the low bit of Flags.
    struct MissionDefinition
    {
        foundry::Padding<0x10> Unknown0; ///< Mission resources.
        std::uint8_t Level;              ///< Disc level number.
        std::uint8_t UnitCount;          ///< Last one-based unit number.
        std::uint8_t Flags;              ///< Bit zero selects which slot holds the first odd unit.
    };

    struct ScriptRecord;

    /// @note USA 0xB6530 relocates the table relative to this header. The unit entry
    ///       transform contains the aligned placement vector at +0x30.
    struct StageStart
    {
        std::uint32_t Count;                  ///< Script records in this unit.
        GPointer<const ScriptRecord> Records; ///< Relocated table, valid while the unit is resident.
        foundry::Padding<0x30 - 8> Unknown8;  ///< Links and rotation basis.
        std::array<float, 4> Placement;       ///< Feet and heading.
    };

    struct CharacterModels;

    /// A unit's StUnitNN.bin.
    struct StageData
    {
        foundry::Padding<4> Unknown0;     ///< Stage header.
        GPointer<StageStart> Spawn;       ///< The script's header, with the player's first pose.
        GPointer<CharacterModels> Models; ///< Bodies of the unit's characters that the level's own file lacks (0x1EB452).
    };

    struct UnitGeometry;
    struct AreaTrigger;

    /// @note The release path at 0x1EB6B0 requires state 0x1C for resident data.
    struct UnitSlot
    {
        static constexpr int Ready = 0x1C;        ///< Stage data can be inspected.
        std::int32_t State;                       ///< Streaming state.
        std::int32_t Requested;                   ///< Target unit or -1 to release.
        std::int32_t Resident;                    ///< Loaded unit or -1.
        GPointer<UnitGeometry> Geometry;          ///< Relocated static geometry at the base of the unit buffer.
        GPointer<StageData> Stage;                ///< Stage-specific data.
        foundry::Padding<4> Unknown14;            ///< Sector array.
        GPointer<CompactProp> Compact;            ///< Compact pool.
        GPointer<CompoundProp> Compound;          ///< Compound pool.
        foundry::Padding<0x30 - 0x20> Unknown20;  ///< Resource handles.
        std::int32_t CompactCount;                ///< Compact prop count.
        std::int32_t CompoundCount;               ///< Streaming metadata.
        std::uint8_t Active;                      ///< Gameplay still references this unit.
        foundry::Padding<0x48 - 0x39> Unknown39;  ///< Activation state.
        GPointer<GPointer<AreaTrigger>> Triggers; ///< Same table as the corresponding script list.
        foundry::Padding<0x880 - 0x4C> Unknown4C; ///< Remaining slot resources.

        /// Releases the inactive slot through the title's allocator.
        FOUNDRY_API static GFunction<bool(GPointer<UnitSlot>)>::Resolved Release;

        /// Puts a resident unit's props and sectors in the world and starts its script.
        ///
        /// @note (slot): ret 4, nothing unless the slot is Ready (0x1EB445). Each prop is reset to its placement first
        ///       (0x1EB4D8). The script's objects are made last (0x1EB5D8).
        FOUNDRY_API static GFunction<void(GPointer<UnitSlot>)>::Resolved Activate;
        /// Takes an active unit's props and sectors out of the world and ends its script.
        ///
        /// @note (slot): ret 4, nothing unless Active. Before the unit is released (0x1EB6D7), restarted (0x1EB801) and
        ///       the level left, for both slots (0x1EBB5D).
        FOUNDRY_API static GFunction<void(GPointer<UnitSlot>)>::Resolved Deactivate;

        /// @return Whether a new request can safely replace the current one.
        bool IsSettled() const noexcept
        {
            return (State == Ready && Requested == Resident) || ((State == 1 || State == 0x37) && Requested == -1 && Resident == -1);
        }
    };

    static_assert(offsetof(UnitSlot, Geometry) == 0xC && offsetof(UnitSlot, Triggers) == 0x48);
    static_assert(offsetof(UnitSlot, Compact) == 0x18 && offsetof(UnitSlot, CompoundCount) == 0x34);
    static_assert(sizeof(UnitSlot) == 0x880 && offsetof(UnitSlot, Active) == 0x38 && offsetof(UnitSlot, Stage) == 0x10);
    static_assert(offsetof(MissionDefinition, UnitCount) == 0x11 && offsetof(StageStart, Placement) == 0x30 && offsetof(StageData, Models) == 0x8);
    static_assert(offsetof(StageStart, Records) == 4 && sizeof(StageStart) == 0x40);
}
