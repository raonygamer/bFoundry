#pragma once
#include <blackout/ScenePass.hpp>
#include <cstdint>

namespace blackout
{
    // The opaque level geometry of a view Runtime draws itself from the disc, already on the GPU in a state that
    // includes D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, so it can be built into an acceleration structure or
    // read by shaders as it is. Nothing in Buffer changes while Revision stays the same.
    struct PreviewGeometry
    {
        ID3D12Resource* Buffer;            // holds both arrays
        std::uint64_t Positions;           // GPU address of the first vertex: three floats in world space
        std::uint32_t PositionStride;      // bytes from one vertex to the next
        std::uint32_t VertexCount;
        std::uint64_t Indices;             // GPU address of a triangle list of 32-bit indices
        std::uint32_t IndexCount;
        std::uint64_t Revision;            // another value for other geometry; never 0
    };

    // A view of a level the menus show beside their options, drawn by Runtime itself rather than the game: the title
    // menu's, and those after the game's own world in the pause menu. Scene is as a scene pass finds it, after the
    // level's surfaces, its sky and its blended surfaces are drawn: the colour is RGBA8, the depth R24G8_TYPELESS,
    // possibly multisampled, cleared to MaxDepth where the sky shows. Frame counts the frames this window was drawn
    // and skips a number where the view changes, so history kept across frames knows to start again.
    struct PreviewFrame
    {
        SceneFrame Scene;
        PreviewGeometry Geometry;
    };

    // Runs on the render thread, in the order of the service names, once for each frame the window shows a level.
    // Return both images to the states a scene pass leaves them in. Needs Runtime 2.30.0.
    struct PreviewPass
    {
        void (*Record)(const PreviewFrame&);

        void record(const PreviewFrame& frame) const
        {
            Record(frame);
        }
    };

    inline constexpr char PreviewPassPrefix[] = "render.preview.1.";
}
