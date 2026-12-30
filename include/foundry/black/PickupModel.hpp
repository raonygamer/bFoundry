#pragma once

#include <foundry/black/Black.hpp>
#include <foundry/black/ResourceKey.hpp>

#include <foundry/Padding.hpp>

#include <foundry/host/d3d/D3DLayout.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

/// @file
/// Static weapon and supply meshes in BLACK's relocated geometry dictionaries (USA default.xbe).
namespace black
{
    using foundry::Padding;

    /// Position, packed signed normal and a single set of UV coordinates.
    /// @note BG1_SHG_LOD in StLevel.bin uses this stride at both detail levels.
    struct PickupVertex
    {
        std::array<float, 3> Position; ///< Local model coordinates.
        std::uint32_t Normal;          ///< NV2A 11:11:10 normal.
        std::array<float, 2> UV;       ///< Diffuse texture coordinates.
    };

    static_assert(sizeof(PickupVertex) == 24 && offsetof(PickupVertex, Normal) == 12 && offsetof(PickupVertex, UV) == 16);

    /// Index stream in a resident pickup model.
    /// @note The near BG1_SHG_LOD range at model +0x160 has 602 indices for a triangle strip.
    struct PickupStrip
    {
        std::array<float, 4> Maximum;          ///< Upper draw bounds.
        std::array<float, 4> Minimum;          ///< Lower draw bounds.
        std::uint32_t Primitive;               ///< Xbox primitive type, six for a strip.
        std::uint32_t Count;                   ///< Number of 16-bit indices.
        GPointer<const std::uint16_t> Indices; ///< Resolved after the bundle loads.
        Padding<4> Unknown2C;                  ///< Remaining draw flags.
    };

    static_assert(sizeof(PickupStrip) == 0x30 && offsetof(PickupStrip, Minimum) == 0x10);
    static_assert(offsetof(PickupStrip, Primitive) == 0x20 && offsetof(PickupStrip, Count) == 0x24 && offsetof(PickupStrip, Indices) == 0x28);

    /// A D3D vertex buffer followed by the draw ranges for one detail level.
    /// @note Entries at +0xF0 and +0x10C of the held weapon and BP1_MED models.
    ///       USA 0x268DF0 takes a device reference to the new stream. At
    ///       0x268E0D the XDK timestamps the previous stream before releasing it.
    struct PickupMesh
    {
        std::uint32_t Common;              ///< D3D resource flags and reference counts.
        std::uint32_t Data;                ///< Physical address of the first vertex.
        std::uint32_t Lock;                ///< Device time of the most recent use.
        GPointer<const PickupStrip> Draws; ///< Draw bounds and topology.
        std::uint32_t Count;               ///< Material runs in Draws.
        std::uint32_t Stride;              ///< Vertex bytes.
        Padding<4> Unknown18;              ///< Material lookup.

        /// @return The vertex span before the first strip, empty for an incompatible format.
        std::span<const PickupVertex> Vertices() const noexcept
        {
            if (Stride != sizeof(PickupVertex) || !Data || !Draws || !Count || Count > 16)
                return {};
            const GPointer<const PickupVertex> vertices(Data | 0x80000000u);
            const auto first = Draws->Indices.GetAddress();
            const auto begin = vertices.GetAddress();
            if (!first || first <= begin || first - begin > 16384 * sizeof(PickupVertex))
                return {};
            return { vertices.Get(), (first - begin) / sizeof(PickupVertex) };
        }
    };

    static_assert(offsetof(PickupMesh, Common) == 0 && offsetof(PickupMesh, Data) == 4 && offsetof(PickupMesh, Lock) == 8);
    static_assert(sizeof(PickupMesh) == 0x1C && offsetof(PickupMesh, Draws) == 0xC);
    static_assert(offsetof(PickupMesh, Count) == 0x10 && offsetof(PickupMesh, Stride) == 0x14);

    /// Named diffuse resource in the guns.bin texture dictionary.
    /// @note 0xB2940 relocates the D3D header. The dictionary keys are ordinals,
    ///       while the name after the dimensions and mip bias identifies the texture.
    struct PickupTexture
    {
        foundry::host::d3d::layout::Texture Header; ///< D3D resource at the start of the record.
        std::array<std::uint32_t, 8> Surfaces;      ///< Additional images relative to the main header.
        Padding<0x10> Unknown34;                    ///< Dimensions and sampler metadata.
        std::array<char, 32> Name;                  ///< Texture name, preserving case.

        Padding<2> Unknown64;      ///< Image flags.
        std::uint8_t SurfaceCount; ///< Additional surfaces fixed up at 0xB2970.

        /// Rebases the image and its additional surfaces, using the GPU-visible physical address.
        /// @note 0xB2940 takes ECX from each of the model bundle loaders.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<PickupTexture>>)>::Resolved Relocate;

        /// @param key Name requested by the model.
        /// @return Whether this is a matching texture with resident data.
        bool Matches(std::uint64_t key) const noexcept
        {
            using namespace foundry::host::d3d::layout;
            if (!key || (Header.Common & Surface::TypeMask) != Texture::TypeTexture || !Header.Format || !Header.Data)
                return false;
            const std::string_view name(Name.data(), Name.size());
            return ResourceKey::Encode(name.substr(0, name.find('\0'))) == key;
        }
    };

    static_assert(offsetof(PickupTexture, Name) == 0x44 && offsetof(PickupTexture, SurfaceCount) == 0x66);

    /// Eight-byte single-texture run in a placed pickup's relocated dictionary.
    /// @note USA StLevel.bin, BP1_MED and BG1_SHG_LOD each resolve two entries with matching diffuse maps.
    struct PickupMaterial
    {
        std::uint8_t Type;                                           ///< Shader selected at 0x164228, four for a weapon diffuse run.
        Padding<3> Unknown1;                                         ///< Render flags.
        GPointer<const foundry::host::d3d::layout::Texture> Diffuse; ///< Borrowed NV2A texture.

        /// @param texture Matching resource in the model's own retained dictionary.
        void BindMissing(GPointer<const PickupTexture> texture) noexcept
        {
            if (Type == 4 && !Diffuse)
                Diffuse = texture.As<const foundry::host::d3d::layout::Texture>();
        }
    };

    static_assert(sizeof(PickupMaterial) == 8 && offsetof(PickupMaterial, Diffuse) == 4);

    /// One material entry per draw group. The ordinals at +4 are one-based on disc.
    /// @note At 0x164216 the title reads Offset as a signed short and advances six bytes.
    struct ModelRun
    {
        std::int16_t Offset;  ///< Material offset in bytes, relative to the material block.
        std::uint16_t Data;   ///< Surface parameter offset.
        std::uint16_t Detail; ///< Detail selector.
    };

    /// @note At 0x1641A0 the title relocates up to three pointers in each group.
    struct ModelGroup
    {
        Padding<0xC0> Unknown0;  ///< Group bounds and selection metadata.
        std::uint32_t Collision; ///< Optional unit collision tree, relative to the model.
        std::uint32_t Shape;     ///< Optional shape data.
        std::uint32_t Extras;    ///< Optional secondary data.
        Padding<4> UnknownCC;    ///< Group flags.
    };

    static_assert(sizeof(ModelRun) == 6 && sizeof(ModelGroup) == 0xD0);

    /// Model resolved by the pickup manager or Resources::FindModel.
    /// @note The retail equipment and supply models order their meshes from far to near.
    struct PickupModel
    {
        Padding<0x1C> Unknown0;                            ///< Culling sphere and geometry metadata.
        GPointer<const PickupMesh> Meshes;                 ///< Resolved vertex buffers and draws.
        GPointer<const ModelRun> Runs;                     ///< Material table.
        std::uint32_t Count;                               ///< Number of detail meshes.
        Padding<0x10> Unknown28;                           ///< Distance thresholds.
        GPointer<const PickupMaterial> Materials;          ///< Single-texture runs, one per detail mesh for supplies.
        std::uint32_t MaterialBytes;                       ///< Size in bytes of the resolved material table.
        GPointer<const std::byte> Parameters;              ///< Surface parameters.
        std::uint32_t ParameterBytes;                      ///< Length of the parameter table.
        GPointer<const ModelGroup> GroupData;              ///< Bounds and collision records.
        GPointer<const GPointer<const char>> TextureNames; ///< Model-relative strings relocated at 0x164154.
        std::uint32_t TextureCount;                        ///< Number of texture names.
        Padding<8> Unknown54;                              ///< Selection masks.
        std::uint32_t LinkCount;                           ///< Pointers relocated at 0x16416D.
        GPointer<const GPointer<void>> Links;              ///< Model-relative data.
        Padding<4> Unknown64;                              ///< Optional parameters.
        std::uint8_t Groups;                               ///< Mask groups visited at 0x1C3D37.
        Padding<2> Unknown69;                              ///< Other selection metadata.
        std::uint8_t LastDetail;                           ///< Upper bound on the distance level at 0x1C3D07.
    };

    static_assert(offsetof(PickupModel, Runs) == 0x20 && offsetof(PickupModel, GroupData) == 0x48 && offsetof(PickupModel, LinkCount) == 0x5C);
    static_assert(offsetof(PickupModel, TextureNames) == 0x4C && offsetof(PickupModel, TextureCount) == 0x50);
    static_assert(offsetof(PickupModel, Groups) == 0x68 && offsetof(PickupModel, LastDetail) == 0x6B);
    static_assert(offsetof(PickupModel, Meshes) == 0x1C && offsetof(PickupModel, Count) == 0x24);
    static_assert(offsetof(PickupModel, Materials) == 0x38 && offsetof(PickupModel, MaterialBytes) == 0x3C);
}
