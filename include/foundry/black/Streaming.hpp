#pragma once

#include <foundry/Padding.hpp>
#include <foundry/black/GrassField.hpp>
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

    /// A pool in the level allocator. BLACK resets Top to Base after the frame wait at 0x1F40D4.
    struct LevelArena
    {
        std::uint8_t Enabled;        ///< Nonzero for a configured pool.
        Padding<8 - 1> Unknown1;     ///< Pool metadata.
        GPointer<std::byte> Base;    ///< Lower bound compared at 0x1F8320.
        GPointer<std::byte> End;     ///< Exclusive upper bound at 0x1F8325.
        GPointer<std::byte> Top;     ///< First available byte, advanced by 0x1F401F.
        std::uint32_t Alignment;     ///< Requested alignment, reset to 128 for a stream.
        GPointer<void> Last;         ///< Last allocation, null on failure.
        Padding<4> Unknown1C;        ///< Pool metadata.
        GPointer<std::byte> Storage; ///< Original backing allocation.
    };

    static_assert(sizeof(LevelArena) == 0x24 && offsetof(LevelArena, Top) == 0x10);
    static_assert(offsetof(LevelArena, Base) == 8 && offsetof(LevelArena, Storage) == 0x20);

    /// Allocator selected for a disc job at 0x1FBA49–0x1FBA5D.
    struct LevelMemory
    {
        Padding<4> Unknown0;               ///< Allocator state.
        std::array<LevelArena, 24> Arenas; ///< Scanned to identify the owner of a resource.
        GPointer<LevelArena> Selected;     ///< Destination of Allocator::Reserve on the loader thread.
        Padding<4> Unknown368;             ///< Selection state.
        std::int32_t Index;                ///< Selected arena's index.

        /// Global allocator passed to 0x1F40A0 at 0x1FBA37.
        FOUNDRY_API static GPointer<LevelMemory>::Resolved Instance;
        /// Waits for submitted frames and resets the arena cursor, ret 8.
        FOUNDRY_API static GFunction<void(GPointer<LevelMemory>, std::uint32_t)>::Resolved Reset;
    };

    static_assert(offsetof(LevelMemory, Selected) == 0x364 && offsetof(LevelMemory, Index) == 0x36C);

    struct UnitSector;

    /// Methods on each scenery entity.
    struct UnitSectorMethods
    {
        Padding<0xC> Unknown0;                                                                 ///< Entity methods.
        GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<UnitSector>>)> Release; ///< Called after removal at 0x1EB248.
    };

    /// Live sector occupying one world-list entry per sector descriptor.
    struct UnitSector
    {
        GPointer<UnitSectorMethods> Methods; ///< Virtual table set at construction.
        Padding<0xF0 - 4> Unknown4;          ///< Spatial links and rendering data.
    };

    /// One static fixture's shape. The four trees are installed at 0x1C7489.
    struct UnitMesh
    {
        Padding<0x40> Unknown0;         ///< Shape transform.
        GPointer<void> Tree;            ///< Collision tree, absent for unused meshes.
        Padding<0x60 - 0x44> Unknown44; ///< Shape methods and flags.
    };

    static_assert(offsetof(UnitSectorMethods, Release) == 0xC);
    static_assert(sizeof(UnitSector) == 0xF0 && sizeof(UnitMesh) == 0x60);
    struct UnitGeometry;
    struct AreaTrigger;
    struct CharacterSpawn;
    struct ScriptObject;

    /// Lists following the first two pairs of a unit's inline script header.
    ///
    /// @note USA 0x1D77A0 allocates one pointer table per class. At 0x1E20D5
    ///       these are handed to MissionObjects independently, in a different order.
    ///       The capacities and prop count are read again at 0x1B4ED4 and 0x1BA847.
    struct UnitLists
    {
        using List = GPointer<GPointer<ScriptObject>>; ///< An array of script object pointers.
        std::array<List, 5> Logic;                     ///< Timers, counters, relays, actions and target volumes.
        GPointer<GPointer<CharacterSpawn>> Spawns;     ///< Templates for the unit's characters.
        List Positions;                                ///< List handed separately to the AI manager at 0x1E23B2.
        std::array<List, 4> Effects;                   ///< Lists registered at 0x1E21C6 through 0x1E226A.
        List Orders;                                   ///< Orders searched at 0x1BA9B0.
        std::array<List, 4> Other;                     ///< Remaining scripted objects.
        std::array<std::uint32_t, 17> Counts;          ///< Counts for the lists above.
        List Props;                                    ///< Scripted scenery, 0x1E226E.
        std::uint32_t PropCapacity;                    ///< Prop entries allocated.
        std::uint32_t PropCount;                       ///< Prop entries used.
        Padding<0x1E0 - 0x90> Unknown90;               ///< Inline placement data to the end of this script.
    };

    static_assert(offsetof(UnitLists, Spawns) == 0x14 && offsetof(UnitLists, Orders) == 0x2C);
    static_assert(offsetof(UnitLists, Counts) == 0x40 && offsetof(UnitLists, Props) == 0x84 && sizeof(UnitLists) == 0x1E0);

    /// Grass renderer owned by one unit, including its private patch list and wind state.
    ///
    /// @note USA 0x1D6315 constructs this at slot + 0x270. At 0x15E140 the patch data and
    ///       pointer table come from the same geometry arena. 0x1764B8 advances the wind
    ///       from world time. 0x160913 bounds the visible list and 0x173B12 empties it.
    struct UnitGrass
    {
        GPointer<void> Data;              ///< Patch data from the unit file.
        GPointer<GPointer<void>> Patches; ///< Pointers to the individual patches.
        Padding<8> Unknown8;              ///< Alignment before shader parameters.
        GrassField Field;                 ///< Visibility and drawing state.
        float WindSpeed;                  ///< Rate used to derive the wind direction.

        /// Submit this unit's ground cover. EAX at USA 0x177000, plain return at 0x1772D4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<UnitGrass>>)>::Resolved Draw;
        /// Update the wind, cull patches and call GrassField::Submit. ESI at 0x1764B0, plain return at 0x176586.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<UnitGrass>>)>::Resolved Collect;
    };

    static_assert(offsetof(UnitGrass, Field) == 0x10);
    static_assert(offsetof(UnitGrass, WindSpeed) == 0x470 && sizeof(UnitGrass) == 0x474);

    /// @note The release path at 0x1EB6B0 requires state 0x1C for resident data.
    struct UnitSlot
    {
        static constexpr int Ready = 0x1C;          ///< Stage data can be inspected.
        std::int32_t State;                         ///< Streaming state.
        std::int32_t Requested;                     ///< Target unit or -1 to release.
        std::int32_t Resident;                      ///< Loaded unit or -1.
        GPointer<UnitGeometry> Geometry;            ///< Relocated static geometry at the base of the unit buffer.
        GPointer<StageData> Stage;                  ///< Stage-specific data.
        GPointer<UnitSector> Sectors;               ///< Spatial entities, stride 0xF0 at 0x1EB256.
        GPointer<CompactProp> Compact;              ///< Compact pool.
        GPointer<CompoundProp> Compound;            ///< Compound pool.
        foundry::Padding<0x28 - 0x20> Unknown20;    ///< Resource handles.
        std::uint32_t GeometryArena;                ///< Allocator index used for geometry.
        std::uint32_t StageArena;                   ///< Allocator index used for stage data.
        std::int32_t CompactCount;                  ///< Compact prop count.
        std::int32_t CompoundCount;                 ///< Streaming metadata.
        std::uint8_t Active;                        ///< Gameplay still references this unit.
        std::uint8_t Bank;                          ///< Physics and script bank selected at 0x1D3692.
        foundry::Padding<0x40 - 0x3A> Unknown3A;    ///< Activation state.
        UnitLists::List Volumes;                    ///< Start of the inline script header, passed at 0x1EB28E.
        std::uint32_t VolumeCount;                  ///< Number of entries in Volumes.
        GPointer<GPointer<AreaTrigger>> Triggers;   ///< Same table as the corresponding script list.
        std::uint32_t TriggerCount;                 ///< Entries reset at 0x1B4EC1.
        UnitLists Lists;                            ///< Remaining script tables and placement state.
        foundry::Padding<0x270 - 0x230> Unknown230; ///< Remaining stage resources.
        UnitGrass Grass;                            ///< Draw state for this unit's grass.
        foundry::Padding<0x700 - 0x6E4> Unknown6E4; ///< Remaining slot resources.
        std::array<UnitMesh, 4> Meshes;             ///< Four shapes, referenced directly by active fixtures.

        /// Builds both prop arrays in the geometry arena on the disc thread at 0x1D62FF.
        FOUNDRY_API static GFunction<void(GPointer<UnitSlot>)>::Resolved ConstructProps;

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

        /// Returns each scripted object to its initial state and unlinks its list from the mission.
        /// @note The inline header in EAX starts at Volumes (0x1EB28B). AL reports success, plain ret.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EAX, GPointer<void>>)>::Resolved ResetScript;

        /// @return Guest address of the embedded header used by ResetScript and order lookups.
        GPointer<void> GetScript() noexcept
        {
            return GPointer<void>::Of(&Volumes);
        }

        /// @return Whether a new request can safely replace the current one.
        bool IsSettled() const noexcept
        {
            return (State == Ready && Requested == Resident) || ((State == 1 || State == 0x37) && Requested == -1 && Resident == -1);
        }
    };

    static_assert(offsetof(UnitSlot, Geometry) == 0xC && offsetof(UnitSlot, Triggers) == 0x48);
    static_assert(offsetof(UnitSlot, Volumes) == 0x40 && offsetof(UnitSlot, Lists) == 0x50 && offsetof(UnitSlot, Unknown230) == 0x230);
    static_assert(offsetof(UnitSlot, Compact) == 0x18 && offsetof(UnitSlot, CompoundCount) == 0x34);
    static_assert(offsetof(UnitSlot, Sectors) == 0x14 && offsetof(UnitSlot, GeometryArena) == 0x28 && offsetof(UnitSlot, StageArena) == 0x2C);
    static_assert(offsetof(UnitSlot, Bank) == 0x39 && offsetof(UnitSlot, Meshes) == 0x700);
    static_assert(offsetof(UnitSlot, Grass) == 0x270 && offsetof(UnitSlot, Grass) + offsetof(UnitGrass, Field) + offsetof(GrassField, Definition) == 0x6B8);
    static_assert(sizeof(UnitSlot) == 0x880 && offsetof(UnitSlot, Active) == 0x38 && offsetof(UnitSlot, Stage) == 0x10);
    static_assert(offsetof(MissionDefinition, UnitCount) == 0x11 && offsetof(StageStart, Placement) == 0x30 && offsetof(StageData, Models) == 0x8);
    static_assert(offsetof(StageStart, Records) == 4 && sizeof(StageStart) == 0x40);
}
