#pragma once

#include <foundry/Export.hpp>
#include <foundry/host/render/DrawTypes.hpp>

namespace foundry::graphics
{
    /// Offline scene materials available to every producer.
    enum class Shading : std::uint8_t
    {
        VertexColor, ///< Tinted diffuse image, using ColorVertex.
        Lightmap,    ///< Subtractive RGB and intensity alpha in the second image, using LightmapVertex.
        Diffuse,     ///< Quadratic world lighting, using LitVertex.
        Skinned      ///< Skin-local lighting, using SkinVertex.
    };

    /// Vertex tint in BGRA byte order.
    struct ColorVertex
    {
        std::array<float, 3> Position; ///< Object position.
        std::uint32_t Tint;            ///< Normalized BGRA. The shader uses half-intensity RGB.
        std::array<float, 2> UV;       ///< Diffuse coordinates.
    };

    /// Rigid vertex with two texture coordinate sets.
    struct LightmapVertex
    {
        std::array<float, 3> Position; ///< Object position.
        std::array<float, 2> UV;       ///< Diffuse coordinates.
        std::array<float, 2> LightUV;  ///< Lighting coordinates.
    };

    /// Rigid vertex with a packed surface normal.
    struct LitVertex
    {
        std::array<float, 3> Position; ///< Object position.
        std::uint32_t Normal;          ///< Signed normalized 11/11/10 XYZ.
        std::array<float, 2> UV;       ///< Diffuse coordinates.
    };

    /// Four-influence animated vertex.
    struct SkinVertex
    {
        std::array<float, 3> Position;         ///< Bind position.
        std::array<std::uint8_t, 4> Weights;   ///< Normalized weights.
        std::array<std::int16_t, 4> JointRows; ///< First palette row for each joint, three times its index.
        std::uint32_t Normal;                  ///< Signed normalized 11/11/10 XYZ.
        std::array<float, 2> UV;               ///< Diffuse coordinates.
    };

    /// Quadratic irradiance in world space for rigid surfaces or skin space for animated surfaces.
    struct Irradiance
    {
        std::array<float, 4> Tint = {};   ///< RGB gain and alpha cutoff, negative disables rejection.
        std::array<float, 4> Linear = {}; ///< XYZ and constant.
        std::array<float, 4> Square = {}; ///< Squared X, Y and Z.
        std::array<float, 4> Cross = {};  ///< XY, YZ and ZX.
    };

    /// Scene blending with source alpha as the weight.
    enum class MeshBlend : std::uint8_t
    {
        Opaque,  ///< Overwrite the target.
        Alpha,   ///< Interpolate between destination and source.
        Add,     ///< Add the weighted source.
        Subtract ///< Subtract the weighted source.
    };

    /// Surface state independent of any title material flags.
    struct MeshState
    {
        MeshBlend Blend = MeshBlend::Opaque; ///< Colour and alpha composition.
        bool DepthWrite = true;              ///< Update depth after a successful test.
        bool TwoSided = false;               ///< Disable back face rejection.

        /// @param draw Destination for depth, cull and blend settings.
        FOUNDRY_API void Apply(host::render::DrawCall& draw) const noexcept;
    };

    /// Geometry already resident on the shared device.
    struct MeshBuffers
    {
        host::render::VertexBufferRange Vertices;                            ///< Interleaved stream matching the shading mode.
        host::render::BufferHandle Indices;                                  ///< Persistent index buffer.
        host::render::Topology Topology = host::render::Topology::Triangles; ///< Ordered primitive assembly.
        bool WideIndices = false;                                            ///< Use 32-bit indices instead of 16-bit.
    };

    /// Material inputs for Provider::DrawMesh. Camera, fog, transforms and motion come from the view.
    struct MeshMaterial
    {
        Shading Mode = Shading::Diffuse;                           ///< Selects vertex layout and packaged programs.
        host::render::TextureBinding Base = {};                    ///< Diffuse map.
        host::render::TextureBinding Light = {};                   ///< Required by Lightmap.
        MeshState State;                                           ///< Raster and composition choices.
        Irradiance Lighting = { { 1, 1, 1, -1 }, { 0, 0, 0, 1 } }; ///< Diffuse and skinned illumination. VertexColor uses only the cutoff.
        float Scroll = 0;                                          ///< Offset on both diffuse axes for Lightmap.
    };

    /// Runtime templates borrowed by every view. Configure once before recording and serialize access.
    struct MeshPrograms
    {
        host::render::DrawCall Color;     ///< Vertex-colour program.
        host::render::DrawCall World;     ///< Lightmap program.
        host::render::DrawCall Surface;   ///< Rigid diffuse program.
        host::render::DrawCall Character; ///< Skinned diffuse program.
    };
}
