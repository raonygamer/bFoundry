#pragma once

#include <foundry/Padding.hpp>

#include <array>
#include <cstdint>

/// @file
/// Serialized unit records. Offsets here are file-relative or record-relative in the file, and addresses once the unit
/// is resident (0x1D3290).

namespace black
{
    /// @note 0x1D3290 relocates the unit. 0x1D6220 iterates sectors, 0x1C73CF iterates prop placements,
    /// and 0x1EB65D registers the emitter set.
    struct UnitFile
    {
        std::uint32_t Version;                   ///< Unit format.
        std::uint32_t Spatial;                   ///< Spatial index.
        std::uint32_t Collision;                 ///< Compressed world tree.
        std::uint32_t Auxiliary;                 ///< Secondary collision set.
        foundry::Padding<0x1C - 0x10> Unknown10; ///< Optional indices.
        std::uint32_t Sectors;                   ///< Sector batches.
        std::uint32_t Models;                    ///< The props' ModelDictionary.
        std::uint32_t Textures;                  ///< Texture dictionary relocated at 0x1D339E.
        std::uint32_t Animations;                ///< ANIMDICTIONA records for animated geometry.
        std::uint32_t Props;                     ///< Prop placement table.
        foundry::Padding<0x38 - 0x30> Unknown30; ///< Auxiliary resources.
        std::uint32_t Details;                   ///< First detail group.
        std::uint32_t Decorations;               ///< Second detail group.
        foundry::Padding<0x90 - 0x40> Unknown40; ///< Resources and transform.
        std::uint16_t SectorCount;               ///< Number of 48-byte sector descriptors.
        std::uint16_t PropCount;                 ///< Number of placements.
        std::uint8_t EmitterCount;               ///< Active effect groups.
    };

    /// @note 0x1C73E0 loads the model key at +0x40 and advances 80 bytes.
    struct PropPlacement
    {
        std::array<std::array<float, 4>, 4> Matrix; ///< Local axes followed by translation.
        std::array<std::uint32_t, 4> Keys;          ///< Model and instance keys from the unit dictionary.
    };

    /// @note 0xBE940 relocates both tables relative to the tree and each compressed leaf relative to itself.
    struct UnitCollision
    {
        std::array<float, 4> Maximum; ///< Upper extent.
        std::array<float, 4> Minimum; ///< Lower extent.
        std::uint32_t Branches;       ///< First branch, zero for a single leaf.
        std::uint32_t Leaves;         ///< Offset of first leaf.
        std::uint16_t LeafCount;      ///< Leaves to relocate.
        std::uint16_t BranchCount;    ///< Internal nodes.
        std::uint32_t Compressed;     ///< Nonzero for cell-relative vertices.
    };

    /// @note The compressed loop at 0xBE970 advances by 16 bytes per leaf.
    struct CollisionLeaf
    {
        std::uint32_t Faces;             ///< Relative to this leaf.
        std::uint32_t Vertices;          ///< Relative to this leaf.
        std::uint16_t DataBytes;         ///< Combined face and vertex bytes.
        std::array<std::int8_t, 3> Cell; ///< Origin in 500 metre cells.
        std::uint8_t Stride;             ///< Bytes per face.
        std::uint8_t Count;              ///< Number of faces.
        std::uint8_t VertexCount;        ///< Number of points.
    };

    /// Indexed face in a compressed leaf.
    struct CollisionFace
    {
        std::array<std::uint8_t, 4> Corners; ///< Fourth index is 255 for a triangle.
        std::uint32_t Surface;               ///< Material and hit flags.
    };

    /// @note Unit stage loader at 0x1DAF23 relocates both offsets against the file base.
    struct StageFile
    {
        std::uint32_t Version; ///< Stage format.
        std::uint32_t Script;  ///< Script header.
        std::uint32_t Models;  ///< Model bundle.
    };

    /// Low and high words of a script object's identity, in file order.
    using ScriptKey = std::array<std::uint32_t, 2>;

    /// Capacity of each list the game creates from a unit's records.
    ///
    /// @note USA 0xB6530 resolves the table. The allocations at 0x1D7898, 0x1D7924 and 0x1D7940
    ///       read the 16-bit counts of timers, enemy templates and orders, respectively.
    struct StageScript
    {
        static constexpr std::size_t TimerList = 4; ///< Kind 16 capacity in Counts.
        static constexpr std::size_t OrderList = 5; ///< Kinds 55 through 64 in OtherCounts.

        std::uint32_t Count;                       ///< Number of objects.
        std::uint32_t Records;                     ///< Table relative to this header.
        foundry::Padding<0x1C - 8> Unknown8;       ///< Optional script links.
        foundry::Padding<0x30 - 0x1C> Unknown1C;   ///< Stage flags.
        std::array<float, 4> Placement;            ///< Feet and heading in degrees.
        foundry::Padding<0x60 - 0x40> Unknown40;   ///< Player defaults.
        std::array<std::uint16_t, 9> Counts;       ///< Object list capacities before spawns.
        std::uint16_t Spawns;                      ///< Character templates.
        std::array<std::uint16_t, 12> OtherCounts; ///< Remaining lists.
        foundry::Padding<0xA0 - 0x8C> Unknown8C;   ///< Stage parameters.
    };

    /// @note 0xB6310 adds the record address to its signed payload displacement.
    struct ScriptRecord
    {
        std::uint32_t Kind;   ///< Dispatch index at 0x1D7ACB.
        std::int32_t Payload; ///< Signed distance to the record's data.
        ScriptKey Key;        ///< Object key.
    };

    /// An area trigger in a stage file. Its target keys reside in a separate list after relocation.
    ///
    /// @note USA 0xB6406 fixes the link address. At 0x1C9204 the centre is raised by the
    ///       Y half-extent from +0x34. The placement's Y coordinate is the base of the volume.
    struct AreaRecord
    {
        static constexpr std::uint32_t Kind = 11; ///< Stage dispatch index.

        std::uint32_t Links;              ///< Target keys, relative on disc and absolute in memory.
        std::uint32_t LinkCount;          ///< Number of target keys.
        foundry::Padding<8> Unknown8;     ///< Alignment.
        std::array<float, 4> Placement;   ///< Base and heading of the volume.
        std::uint8_t Armed;               ///< Initially responds to entry.
        std::uint8_t Mode;                ///< Trigger condition.
        std::uint8_t Action;              ///< Action on entry.
        foundry::Padding<0xD> Unknown23;  ///< Remaining flags and alignment.
        std::array<float, 4> HalfExtents; ///< Distance from centre to each face.
        std::array<float, 4> Lower;       ///< Lower bounds in local space.
    };

    static_assert(sizeof(AreaRecord) == 0x50 && offsetof(AreaRecord, Armed) == 0x20);
    static_assert(offsetof(AreaRecord, HalfExtents) == 0x30 && offsetof(AreaRecord, Lower) == 0x40);

    /// Payload of a timed script relay (kind 16). Link addresses are relative to the payload on disc.
    ///
    /// @note The stage relocation resolves Links first. The first link follows this record at +0x10.
    struct TimerRecord
    {
        static constexpr std::uint32_t Kind = 16; ///< Stage dispatch index.

        std::uint32_t Links;          ///< Array of target keys.
        std::uint32_t LinkCount;      ///< Number of target keys.
        float Delay;                  ///< Seconds before firing.
        foundry::Padding<4> UnknownC; ///< Remaining relay state.
    };

    static_assert(sizeof(TimerRecord) == 0x10 && offsetof(TimerRecord, Delay) == 8);

    /// What a spawn makes and how often.
    ///
    /// @note Unlinked regular and soldier templates have a 96-byte payload in stage 1. CharacterSpawn::Initialize
    ///       (0x189160) reads when and how many, CharacterSpawn::Enlist (0x1B2640) who. The character keeps the
    ///       record's address (0x1AF988), so it outlives the character. The fields from +0x10 are loaded aligned to 16
    ///       bytes (0x1AF8C9).
    struct SpawnRecord
    {
        static constexpr std::uint32_t FirstEnemy = 3; ///< First enemy template, the regular soldier.
        static constexpr std::uint32_t LastEnemy = 9;  ///< Last enemy template, the elite.
        static constexpr float Never = 99999.f;        ///< Delay of the disc's spawns that wait for a trigger.

        std::uint32_t Links;                     ///< Relative route table.
        std::uint32_t LinkCount;                 ///< Number of routes.
        foundry::Padding<8> Unknown8;            ///< Alignment.
        std::array<float, 4> Placement;          ///< Spawn point and heading.
        ScriptKey Order;                         ///< The order its characters start with, or zero for none.
        std::array<std::uint32_t, 2> Weapon;     ///< A heavy's weapon; the other classes take the level's (0x1B2870).
        std::uint32_t Targets;                   ///< What its characters attack first, used with TargetCount.
        std::uint32_t Routes;                    ///< Where its characters may go, used with RouteCount.
        float Interval;                          ///< Seconds from one character to the next.
        float Delay;                             ///< Seconds until the first character.
        std::array<float, 3> Grenades;           ///< Distances in metres a grenade is thrown from (0x1B2702).
        std::int32_t Unknown4C;                  ///< -1 in most records.
        foundry::Padding<0x53 - 0x50> Unknown50; ///< Unmapped bytes before TargetCount.
        std::uint8_t TargetCount;                ///< How many Targets has (0x1B26DC).
        std::uint8_t RouteCount;                 ///< How many Routes has (0x1B26C3).
        std::uint8_t Enabled;                    ///< Whether the spawn starts enabled.
        std::uint8_t Count;                      ///< How many characters it makes, or zero for no end.
        std::uint8_t Class;                      ///< The character's class, the definition's kind less three (0x1B2647).
        std::uint8_t Tag;                        ///< Whether the spawn's Tag is set.
        std::uint8_t Mode;                       ///< The spawn's Mode.
        std::uint8_t Unknown5A;                  ///< Passed to the character's setup (0x1B26B0).
        std::uint8_t Difficulties;               ///< A bit for each difficulty it is in, Hard and Black Ops sharing one.
        std::uint8_t GrenadeCount;               ///< How many grenades a character carries.
        std::uint8_t ThrowsGrenades;             ///< Whether its characters throw them.
        foundry::Padding<0x60 - 0x5E> Unknown5E; ///< Alignment.
    };

    /// Where a character that holds a point stands and how far it may go from it.
    ///
    /// @note The payload of a kind 55 record.
    struct HoldRecord
    {
        static constexpr std::uint32_t Kind = 55;          ///< ScriptRecord::Kind of a hold order.
        static constexpr std::uint8_t NoAnimations = 0xFF; ///< Animations of an order without any (0x197317).

        foundry::Padding<0x10> Unknown0;         ///< No links.
        std::array<float, 4> Placement;          ///< Point and heading in degrees.
        foundry::Padding<0x38 - 0x20> Unknown20; ///< Zero in most records.
        float Radius;                            ///< Metres from the point.
        foundry::Padding<0x44 - 0x3C> Unknown3C; ///< Zero in most records.
        std::uint8_t Animations;                 ///< Index of the animations it plays, or NoAnimations.
        std::uint8_t Unknown45;                  ///< Two in records without animations.
        foundry::Padding<0x50 - 0x46> Unknown46; ///< Zero in most records.
    };

    static_assert(offsetof(UnitFile, SectorCount) == 0x90 && offsetof(UnitFile, EmitterCount) == 0x94);
    static_assert(sizeof(PropPlacement) == 0x50 && sizeof(UnitCollision) == 0x30 && sizeof(CollisionLeaf) == 0x10 && sizeof(CollisionFace) == 8);
    static_assert(sizeof(StageScript) == 0xA0 && offsetof(StageScript, Spawns) == 0x72 && sizeof(ScriptRecord) == 0x10 && sizeof(SpawnRecord) == 0x60);
    static_assert(offsetof(StageScript, Counts) + StageScript::TimerList * 2 == 0x68 && offsetof(StageScript, OtherCounts) + StageScript::OrderList * 2 == 0x7E);
    static_assert(offsetof(SpawnRecord, Interval) == 0x38 && offsetof(SpawnRecord, Enabled) == 0x55 && offsetof(SpawnRecord, Difficulties) == 0x5B && offsetof(SpawnRecord, ThrowsGrenades) == 0x5D);
    static_assert(offsetof(HoldRecord, Radius) == 0x38 && offsetof(HoldRecord, Animations) == 0x44 && sizeof(HoldRecord) == 0x50);
}
