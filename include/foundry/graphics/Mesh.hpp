#pragma once

#include <foundry/graphics/SceneTypes.hpp>

#include <foundry/Export.hpp>
#include <foundry/host/render/DrawTypes.hpp>

namespace foundry::graphics
{
    /// Quadratic irradiance in world space for rigid surfaces or skin space for animated surfaces.
    struct Irradiance
    {
        std::array<float, 4> Tint = {};   ///< RGB gain and alpha cutoff, negative disables rejection.
        std::array<float, 4> Linear = {}; ///< XYZ and constant.
        std::array<float, 4> Square = {}; ///< Squared X, Y and Z.
        std::array<float, 4> Cross = {};  ///< XY, YZ and ZX.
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
