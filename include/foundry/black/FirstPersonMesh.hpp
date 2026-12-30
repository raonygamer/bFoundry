#pragma once

#include <foundry/black/FirstPersonFile.hpp>

/// Serialized first-person model and animation data, before BLACK relocates the dictionaries.
namespace black
{
    /// Geometry prefix of a first-person .db file.
    /// @note The USA bundles store TEXTURE before the character data, then MODELS before BNKS.
    ///       The model key at +0x10 distinguishes the gun from separate accessories in MODELS.
    struct FirstPersonResources
    {
        foundry::Padding<0x10> Unknown0; ///< Package names.
        std::uint64_t Model;             ///< Dictionary key of the skinned model.
        foundry::Padding<4> Unknown18;   ///< Section count in FirstPersonFile.
        std::uint32_t Textures;          ///< TEXTURE dictionary.
        std::uint32_t Models;            ///< MODELS dictionary.
        std::uint32_t Characters;        ///< First section after the texture data.
    };

    /// Skinned first-person geometry with model-relative offsets.
    /// @note The USA AK and Glock bundles both have two batches, with opposite arm and weapon order.
    struct FirstPersonMesh
    {
        foundry::Padding<0x1C> Unknown0;  ///< Culling sphere and flags.
        std::uint32_t Meshes;             ///< PickupMesh vertex buffers and strips, still relative.
        std::uint32_t Parts;              ///< One FirstPersonPart for each mesh.
        std::uint32_t Count;              ///< Number of material batches.
        foundry::Padding<0x10> Unknown28; ///< Distance thresholds.
        std::uint32_t Materials;          ///< Start of variable-size material records.
        std::uint32_t MaterialBytes;      ///< Length of the material region.
        foundry::Padding<0xC> Unknown40;  ///< Render parameters.
        std::uint32_t TextureNames;       ///< Array of offsets to texture names.
        std::uint32_t TextureCount;       ///< Number of texture names.
        foundry::Padding<8> Unknown54;    ///< Bind matrices and skin metadata.
        std::uint32_t BoneCount;          ///< Number of skinning transforms.
        std::uint32_t BoneNames;          ///< Array of offsets to bone names in vertex palette order.
    };

    /// Material assigned to a first-person draw.
    /// @note Both batches use byte offsets into the model's material region, not texture indices.
    struct FirstPersonPart
    {
        std::int16_t Material;        ///< Relative position of the material, whose diffuse slot is one-based.
        foundry::Padding<4> Unknown2; ///< Parameter offset and draw flags.
    };

    /// First-person skin stream shared by the gun and arms.
    /// @note Every retail gun uses stride 36. The Remington gives some vertices full weight in slot one.
    struct FirstPersonVertex
    {
        std::array<float, 3> Position;       ///< Position in the model's bind space.
        std::array<std::uint8_t, 4> Weights; ///< Four normalized influences.
        std::array<std::uint16_t, 4> Rows;   ///< Three transform rows per bone, indexed in the mesh.
        std::uint32_t Normal;                ///< Signed NV2A 11:11:10 normal.
        std::array<float, 2> UV;             ///< Authored coordinates, including the wrapped V axis.
    };

    /// Full hierarchy table at SkeletonFile::Hierarchy.
    /// @note USA first-person RCBS files follow the parent array with a 64-byte inverse bind per joint
    ///       and the same number of 20-byte name lookups. Skin order differs from animation order.
    struct FirstPersonHierarchy
    {
        SkeletonTable Joints;      ///< SkeletonJoint records in parent-first order.
        std::uint32_t InverseBind; ///< Rig-relative offset of the inverse bind matrices.
        std::uint32_t Names;       ///< Rig-relative offset of sorted SkeletonName records.
    };

    /// Name of a joint within a first-person rig.
    struct SkeletonName
    {
        std::uint32_t Hash;             ///< Lowercase ASCII name hashed with multiplier 65599.
        foundry::Padding<0xC> Unknown4; ///< Reserved name fields.
        std::uint32_t Joint;            ///< Index into the animation palette.
    };

    static_assert(sizeof(FirstPersonResources) == 0x28 && offsetof(FirstPersonResources, Models) == 0x20);
    static_assert(sizeof(FirstPersonMesh) == 0x64 && offsetof(FirstPersonMesh, Meshes) == 0x1C && offsetof(FirstPersonMesh, Materials) == 0x38);
    static_assert(offsetof(FirstPersonMesh, TextureNames) == 0x4C && offsetof(FirstPersonMesh, BoneNames) == 0x60);
    static_assert(sizeof(FirstPersonPart) == 6);
    static_assert(sizeof(FirstPersonVertex) == 36 && offsetof(FirstPersonVertex, Rows) == 16 && offsetof(FirstPersonVertex, Normal) == 24);
    static_assert(sizeof(FirstPersonHierarchy) == 16 && offsetof(FirstPersonHierarchy, Names) == 12);
    static_assert(sizeof(SkeletonName) == 20 && offsetof(SkeletonName, Joint) == 16);
}
