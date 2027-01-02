#pragma once

#include <foundry/Padding.hpp>
#include <foundry/black/Black.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace black
{
    using foundry::Padding;

    /// Single indexed primitive group in a display mesh.
    /// @note USA 0x17326C loads the index pointer, count and topology before the draw at 0x173279.
    ///       The loop advances by 0x30 at 0x173289.
    struct DrawStrip
    {
        Padding<0x20> Unknown0;                ///< Data preceding the draw arguments.
        std::uint32_t Primitive;               ///< XDK topology, six for a triangle strip.
        std::uint16_t Count;                   ///< Number of 16-bit indices.
        Padding<2> Unknown26;                  ///< Unmapped word.
        GPointer<const std::uint16_t> Indices; ///< Title pointer passed directly to the indexed draw.
        Padding<4> Unknown2C;                  ///< Unmapped tail.
    };

    static_assert(sizeof(DrawStrip) == 0x30 && offsetof(DrawStrip, Primitive) == 0x20 && offsetof(DrawStrip, Count) == 0x24 && offsetof(DrawStrip, Indices) == 0x28);

    /// Display list geometry with an embedded vertex buffer header.
    /// @note USA 0x173225 binds the record itself as stream zero with stride at +0x14.
    ///       0x173234 and 0x173241 read the strip count and array. Veblensk's first-person list
    ///       contains two records 0x1C apart, with vertex data addressed relative to contiguous memory.
    struct DrawMesh
    {
        Padding<4> Unknown0;              ///< Resource header.
        std::uint32_t VertexOffset;       ///< Physical byte offset in the contiguous memory window.
        Padding<4> Unknown8;              ///< Remaining resource header.
        GPointer<const DrawStrip> Strips; ///< Primitive groups in submission order.
        std::int32_t Count;               ///< Nonpositive counts skip the strip loop.
        std::uint32_t Stride;             ///< Byte distance between vertices.
        Padding<1> Unknown18;             ///< Unmapped byte.
        std::uint8_t List;                ///< Destination list selected by the first-person submission at USA 0x1D25D0.
        Padding<2> Unknown1A;             ///< Unmapped tail.
    };

    static_assert(sizeof(DrawMesh) == 0x1C && offsetof(DrawMesh, VertexOffset) == 4 && offsetof(DrawMesh, Strips) == 0xC && offsetof(DrawMesh, Count) == 0x10 && offsetof(DrawMesh, Stride) == 0x14 && offsetof(DrawMesh, List) == 0x19);

    /// Three basis rows and a translation row. The last lane of each row is outside the affine transform.
    /// @note USA 0x16F474 indexes 64-byte transforms and copies just the XYZ components of each row.
    struct DrawTransform
    {
        std::array<std::array<float, 4>, 4> Rows; ///< Right, up, forward and translation.
    };

    static_assert(sizeof(DrawTransform) == 0x40);

    /// Common prefix of the display material records.
    /// @note USA 0x172EB0 selects the dispatch object by the first byte before the call at 0x173223.
    struct DrawMaterial
    {
        std::uint8_t Kind;   ///< Index in the display's material dispatch table.
        std::uint8_t Flags;  ///< Depth, blend, culling and cutout controls at USA 0x172EB6.
        std::int8_t Palette; ///< Palette slot for rigid lit materials at USA 0x1716BB.
        Padding<1> Unknown3; ///< Unmapped byte.
    };

    struct DrawTexture;

    /// One texture on vertex-coloured or normal-bearing geometry.
    /// @note USA 0x171332, 0x171595 and 0x1716B1 select the texture following the header.
    struct SurfaceMaterial
    {
        DrawMaterial Header;              ///< Kind zero, two or four.
        GPointer<const DrawTexture> Base; ///< Diffuse texture.
    };

    static_assert(sizeof(SurfaceMaterial) == 8 && offsetof(SurfaceMaterial, Base) == 4);

    /// Rigid surface declarations at USA 0x289C70 and 0x289CC8.
    struct SurfaceVertex
    {
        std::array<float, 3> Position; ///< Object position.
        std::uint32_t Attribute;       ///< BGRA colour or signed 11/11/10 normal.
        std::array<float, 2> UV;       ///< Diffuse texture coordinates.
    };

    static_assert(sizeof(SurfaceVertex) == 24 && offsetof(SurfaceVertex, Attribute) == 12 && offsetof(SurfaceVertex, UV) == 16);

    /// Low-frequency incident lighting passed to the material routines.
    /// @note USA 0x164260 sign-extends nine bytes. 0x16EDE3 tests the gain flag and reads RGB at +9.
    struct DrawLighting
    {
        std::array<std::int8_t, 9> Coefficients; ///< Real spherical harmonics through degree two, scaled by 128.
        std::array<std::uint8_t, 3> Color;       ///< Light colour.
        std::uint8_t Modulate;                   ///< Apply the camera's RGB gains to rigid surfaces.
    };

    static_assert(sizeof(DrawLighting) == 13 && offsetof(DrawLighting, Color) == 9 && offsetof(DrawLighting, Modulate) == 12);

    /// Lightmapped world material. USA 0x171533 and 0x17153D select the base and light map.
    struct WorldMaterial
    {
        DrawMaterial Header;               ///< Kind one or the prefix of kind eight.
        GPointer<const DrawTexture> Light; ///< Secondary indexed lighting texture.
        GPointer<const DrawTexture> Base;  ///< Repeating surface detail.
    };

    static_assert(sizeof(WorldMaterial) == 12 && offsetof(WorldMaterial, Light) == 4 && offsetof(WorldMaterial, Base) == 8);

    /// Per-strip parameters passed to the second kind-one material method at USA 0x173269.
    struct WorldMapping
    {
        Padding<0x20> Unknown0; ///< Precedes the signed speed read at USA 0x16EA9C.
        std::int8_t Scroll;     ///< Hundredths of a repeat per title frame along both detail axes.
    };

    static_assert(offsetof(WorldMapping, Scroll) == 0x20);

    /// Vertex declaration at USA 0x289D3C used by the world program created at 0x1784CB.
    struct WorldVertex
    {
        std::array<float, 3> Position; ///< Local position.
        std::array<float, 2> UV;       ///< Base colour coordinates.
        std::array<float, 2> LightUV;  ///< Lighting coordinates.
    };

    static_assert(sizeof(WorldVertex) == 28 && offsetof(WorldVertex, UV) == 12 && offsetof(WorldVertex, LightUV) == 20);

    /// Material eight at USA 0x171459, extending the lightmapped pair by a projected highlight.
    struct GlossMaterial
    {
        WorldMaterial World;               ///< Lighting and diffuse image in slots one and zero.
        GPointer<const DrawTexture> Gloss; ///< Clamped highlight map in slot two.
    };

    /// Declaration at USA 0x289DB4. The program reads positions and both texture coordinate sets.
    struct GlossVertex
    {
        std::array<float, 3> Position; ///< Local position.
        std::uint32_t Normal;          ///< Packed normal, unused by the projection.
        std::uint32_t Tint;            ///< Vertex colour, unused by the final combiner.
        std::array<float, 2> UV;       ///< Base image.
        std::array<float, 2> LightUV;  ///< Lighting image.
    };

    static_assert(offsetof(GlossMaterial, Gloss) == 12 && sizeof(GlossMaterial) == 16);
    static_assert(offsetof(GlossVertex, UV) == 20 && offsetof(GlossVertex, LightUV) == 28 && sizeof(GlossVertex) == 36);

    /// Character and first-person skin data for material kinds five and seven.
    /// @note USA 0x171969 uses the same palette routine for characters, with the declaration
    ///       at 0x289D54 shared by the vertex programs loaded at 0x178573 and 0x1785A3.
    /// @note USA 0x1716F0 calls 0x16F420, which reads the three pointers at +8 through +0x10,
    ///       sign extends the count at +0x18 and advances the inverse bind array by 64 bytes.
    ///       Consecutive material records in the Veblensk viewmodel list are 0x1C apart.
    struct SkinMaterial
    {
        DrawMaterial Header;                       ///< Five for characters and seven for the equipped item.
        GPointer<const DrawTexture> Base;          ///< USA 0x17186F binds this texture to the first sampler.
        GPointer<const DrawTransform> Skeleton;    ///< Animated matrices indexed by Remap.
        GPointer<const std::uint32_t> Remap;       ///< Skeleton index for each palette slot.
        GPointer<const DrawTransform> InverseBind; ///< Bind correction in palette order.
        Padding<4> Unknown14;                      ///< Unmapped word.
        std::int8_t Joints;                        ///< Number of matrices in this palette.
        Padding<3> Unknown19;                      ///< Unmapped tail.
    };

    static_assert(sizeof(SkinMaterial) == 0x1C && offsetof(SkinMaterial, Base) == 4 && offsetof(SkinMaterial, Skeleton) == 8 && offsetof(SkinMaterial, Remap) == 0xC && offsetof(SkinMaterial, InverseBind) == 0x10 && offsetof(SkinMaterial, Joints) == 0x18);

    /// Interleaved skinned vertex data used without conversion by the native skin pipeline.
    /// @note USA declaration at 0x289D54, used at 0x1785A3 for the program at 0x2A8FA8.
    ///       Both Veblensk viewmodel streams have stride 36 and palette offsets in multiples of three.
    struct SkinVertex
    {
        std::array<float, 3> Position;         ///< Bind-space position.
        std::array<std::uint8_t, 4> Weights;   ///< Four independently normalized influences.
        std::array<std::int16_t, 4> JointRows; ///< First row of each joint relative to the start of the palette.
        std::uint32_t Normal;                  ///< Signed normalized components packed into 11, 11 and 10 bits.
        std::array<float, 2> UV;               ///< Surface texture coordinates.
    };

    static_assert(sizeof(SkinVertex) == 36 && offsetof(SkinVertex, Weights) == 12 && offsetof(SkinVertex, JointRows) == 16 && offsetof(SkinVertex, Normal) == 24 && offsetof(SkinVertex, UV) == 28);
}
