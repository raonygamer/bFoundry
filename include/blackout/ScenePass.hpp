#pragma once
#include <blackout/OutputPass.hpp>
#include <cstdint>

namespace blackout
{
    // The camera the world was drawn with. Matrices are row-major and multiply row vectors.
    struct SceneCamera
    {
        float View[16];       // world to view, left-handed: +z is forward
        float Projection[16]; // view to Direct3D clip space
    };

    // Borrowed on the render thread once the world is drawn and before the first-person weapon,
    // effects drawn over them and the interface. In play the game draws the weapon right after the
    // opaque world, so its blended geometry follows the pass. Once per presented frame at most.
    struct SceneFrame
    {
        ID3D12Device* Device;
        ID3D12GraphicsCommandList* Commands;
        ID3D12Resource* Colour;     // D3D12_RESOURCE_STATE_RENDER_TARGET, bound as the render target
        ID3D12Resource* Depth;      // D3D12_RESOURCE_STATE_DEPTH_WRITE, R24G8_TYPELESS, not bound
        std::uint64_t ColourView;   // the render target view's D3D12_CPU_DESCRIPTOR_HANDLE
        std::uint32_t ColourFormat; // DXGI_FORMAT
        std::uint32_t Width, Height, Samples;
        // The camera's area of both images in physical pixels, and the depth range written into it.
        float ViewLeft, ViewTop, ViewWidth, ViewHeight, MinDepth, MaxDepth;
        std::uint64_t Frame; // counts presented frames
        SceneCamera Camera;
        void* Context;
        bool (*Allocate)(void*, std::uint64_t, std::uint32_t, FrameUpload&);
        void (*Retain)(void*, IUnknown*);

        // Upload memory valid for this command list.
        bool allocate(std::uint64_t bytes, std::uint32_t alignment, FrameUpload& allocation) const
        {
            return Allocate(Context, bytes, alignment, allocation);
        }

        // Hold a GPU dependency through completion of this command list.
        void retain(IUnknown* object) const
        {
            Retain(Context, object);
        }
    };

    // Return both images to the states above. Descriptor heaps, root signatures, pipelines and
    // bindings may be left changed. Do not close, execute or reset the command list.
    struct ScenePass
    {
        void (*Record)(const SceneFrame&);

        void record(const SceneFrame& frame) const
        {
            Record(frame);
        }
    };

    // Passes run in the order of their service names.
    inline constexpr char ScenePassPrefix[] = "render.scene.1.";
}
