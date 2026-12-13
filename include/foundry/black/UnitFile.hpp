#pragma once

#include <foundry/Padding.hpp>

#include <array>
#include <cstdint>

/// @file
/// Serialized unit records. Offsets here are file-relative or record-relative, never guest addresses.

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
        foundry::Padding<0x2C - 0x20> Unknown20; ///< Dictionaries.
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

    /// @note 0xB6530 resolves the table, then 0x1D77A0 sizes the lists. The spawn list uses +0x72.
    struct StageScript
    {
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
        std::uint32_t Kind;               ///< Dispatch index at 0x1D7ACB.
        std::int32_t Payload;             ///< Signed distance to the record's data.
        std::array<std::uint32_t, 2> Key; ///< Object key.
    };

    /// @note Unlinked regular and soldier templates have a 96-byte payload in stage 1.
    struct SpawnRecord
    {
        std::uint32_t Links;                     ///< Relative route table.
        std::uint32_t LinkCount;                 ///< Number of routes.
        foundry::Padding<8> Unknown8;            ///< Alignment.
        std::array<float, 4> Placement;          ///< Spawn point and heading.
        foundry::Padding<0x60 - 0x20> Unknown20; ///< Model key, behaviour and attributes.
    };

    static_assert(offsetof(UnitFile, SectorCount) == 0x90 && offsetof(UnitFile, EmitterCount) == 0x94);
    static_assert(sizeof(PropPlacement) == 0x50 && sizeof(UnitCollision) == 0x30 && sizeof(CollisionLeaf) == 0x10 && sizeof(CollisionFace) == 8);
    static_assert(sizeof(StageScript) == 0xA0 && offsetof(StageScript, Spawns) == 0x72 && sizeof(ScriptRecord) == 0x10 && sizeof(SpawnRecord) == 0x60);
}
