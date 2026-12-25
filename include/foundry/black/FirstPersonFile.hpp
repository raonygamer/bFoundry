#pragma once

#include <foundry/Padding.hpp>
#include <foundry/black/ResourceKey.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

/// @file
/// Serialized sections in first-person weapon bundles. All offsets precede relocation.
namespace black
{
    /// Offsets from the start of a first-person .db. The two sound files follow the dictionaries.
    struct FirstPersonFile
    {
        foundry::Padding<0x18> Unknown0;         ///< Package names.
        std::uint32_t Count;                     ///< Number of section offsets.
        foundry::Padding<0x2C - 0x1C> Unknown1C; ///< Models and character dictionaries.
        std::uint32_t Animations;                ///< BNKS section.
        std::uint32_t Shared;                    ///< Shared animation resources.
        std::uint32_t Skeleton;                  ///< RCBS section.

        /// @param key Resource name from the weapon definition.
        /// @return Ticks between the twenty recoil strokes of a repeating S_100 clip, zero for a single action.
        /// @note In the retail bundles the heavy gun peaks at 4, 12, 20... and the other automatic guns at
        ///       2, 8, 14... in 60 Hz time. The sniper clip has the same length as the latter but only one shot.
        static constexpr unsigned ShotStride(std::uint64_t key) noexcept
        {
            switch (key)
            {
            case *ResourceKey::Encode("BG1_HVY"):
                return 8;
            case *ResourceKey::Encode("BG1_AK1"):
            case *ResourceKey::Encode("BG1_ASR"):
            case *ResourceKey::Encode("BG1_BNS"):
            case *ResourceKey::Encode("BG1_M16"):
            case *ResourceKey::Encode("BG1_MP1"):
            case *ResourceKey::Encode("BG1_P90"):
            case *ResourceKey::Encode("BG1_SM3"):
            case *ResourceKey::Encode("BG1_SMG"):
                return 6;
            default:
                return 0;
            }
        }
    };

    static_assert(offsetof(FirstPersonFile, Animations) == 0x2C && offsetof(FirstPersonFile, Skeleton) == 0x34);

    /// An animation dictionary and its entries have offsets relative to this header.
    struct AnimationDictionary
    {
        std::uint32_t Size;                  ///< Bytes from the start of the dictionary.
        std::uint32_t Version;               ///< Layout revision.
        foundry::Padding<0x24 - 8> Unknown8; ///< Dictionary metadata.
        std::uint32_t Count;                 ///< Number of named animation roots.
        std::uint32_t Entries;               ///< Array of relative offsets to AnimationEntry.
    };

    /// Name and root node in a serialized animation graph.
    struct AnimationEntry
    {
        std::uint32_t Name; ///< Null-terminated name.
        std::uint32_t Root; ///< Root AnimationNode.
    };

    /// @note USA 0x98450 selects a handler by the low six bits of Type.
    struct AnimationNode
    {
        std::uint8_t Type;            ///< Opcode and flags.
        std::uint8_t Count;           ///< Number of child nodes.
        foundry::Padding<6> Unknown2; ///< Blend settings.
        std::uint32_t Range;          ///< AnimationRange for a clip node.
        foundry::Padding<4> UnknownC; ///< Selection state.
        std::uint32_t First;          ///< First child offset, or the clip's AnimationTrack.
    };

    /// @note USA 0x9B09D applies Start, 0x9B0D0 reads Stride.
    struct AnimationRange
    {
        float Start;  ///< Initial tick in the track.
        float Last;   ///< Final tick in the track.
        float Stride; ///< Ticks per key.
    };

    /// @note USA 0x93DC6 selects format four, read by 0x964C0 as rotation and translation pairs.
    struct AnimationTrack
    {
        foundry::Padding<0x14> Unknown0;         ///< Clip name and flags.
        std::uint32_t Keys;                      ///< Number of source samples per channel.
        foundry::Padding<4> Unknown18;           ///< Clip metadata.
        std::uint32_t Format;                    ///< Channel encoding family.
        foundry::Padding<0x30 - 0x20> Unknown20; ///< Event metadata before the channels.
    };

    static_assert(offsetof(AnimationDictionary, Count) == 0x24 && offsetof(AnimationNode, First) == 0x10);
    static_assert(offsetof(AnimationTrack, Keys) == 0x14 && sizeof(AnimationTrack) == 0x30);

    /// Rig and attachment tables in an RCBS dictionary.
    struct SkeletonFile
    {
        std::uint32_t Size;                      ///< Length of this section.
        std::uint32_t Version;                   ///< Rig format.
        foundry::Padding<0x1C - 8> Unknown8;     ///< Resource and root metadata.
        std::uint32_t Hierarchy;                 ///< Joint count and parent table offset.
        foundry::Padding<0x38 - 0x20> Unknown20; ///< Rig metadata.
        std::uint32_t Attachments;               ///< Socket count and table offset.
    };

    /// Both the parents and the sockets use this relative table layout.
    struct SkeletonTable
    {
        std::uint32_t Count;  ///< Number of entries.
        std::uint32_t Offset; ///< Start of entries relative to the rig.
    };

    /// Joints are stored in parent-before-child order.
    struct SkeletonJoint
    {
        std::int32_t Parent; ///< The root has index -1.
        std::uint32_t Flags; ///< Transform flags.
    };

    /// Local transform of an attachment relative to its parent joint.
    struct SkeletonSocket
    {
        std::uint32_t Key;                   ///< Attachment name hash.
        foundry::Padding<0x10 - 4> Unknown4; ///< Alignment.
        std::array<float, 4> Rotation;       ///< XYZW quaternion.
        std::array<float, 3> Position;       ///< Offset in metres.
        std::uint32_t Parent;                ///< Parent joint.
    };

    static_assert(offsetof(SkeletonFile, Hierarchy) == 0x1C && offsetof(SkeletonFile, Attachments) == 0x38);
    static_assert(sizeof(SkeletonJoint) == 8 && sizeof(SkeletonSocket) == 0x30 && offsetof(SkeletonSocket, Parent) == 0x2C);
}
