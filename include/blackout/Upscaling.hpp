#pragma once
#include <blackout/ScenePass.hpp>
#include <cstdint>

namespace blackout
{
    struct UpscaleSizes
    {
        std::uint32_t RenderWidth, RenderHeight, OutputWidth, OutputHeight;
    };

    // What the upscaler asks of a frame before it is drawn.
    struct UpscalePlan
    {
        // The offset of the world's geometry from the pixel grid, in render pixels, +y down.
        float JitterX, JitterY;
        // Added to the mip level bias of the world's textures.
        float MipBias;
    };

    // Borrowed on the render thread once the world, the weapon and the effects over them are drawn,
    // before the interface.
    struct UpscaleFrame
    {
        ID3D12Device* Device;
        ID3D12GraphicsCommandList* Commands;
        // Render size, one sample, readable by pixel and compute shaders. Depth is R32_FLOAT as the game
        // wrote it. Motion is R16G16_FLOAT: the step in render pixels from a pixel to where its surface
        // was in the last frame, without the jitter. The first-person weapon reports none.
        ID3D12Resource *Colour, *Depth, *Motion;
        // Output size, D3D12_RESOURCE_STATE_UNORDERED_ACCESS.
        ID3D12Resource* Output;
        std::uint32_t ColourFormat, OutputFormat; // DXGI_FORMAT
        UpscaleSizes Sizes;
        UpscalePlan Plan;   // as given for this frame
        SceneCamera Camera; // without the jitter
        float MinDepth, MaxDepth;
        float Milliseconds; // since the last upscaled frame
        bool Reset;         // nothing of earlier frames applies
        std::uint64_t Frame;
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

    // RenderRatio is the render size per output size the upscaler wants on each axis, or 0 to leave the
    // player's RENDER RESOLUTION; asked on the render thread between frames. Plan is asked before a frame that follows one with a world, while the render size is not larger
    // than the output; false leaves that frame alone. Record fills the output, or returns false to have
    // the picture stretched as without an upscaler. Return the images in the states above. Descriptor
    // heaps, root signatures, pipelines and bindings may be left changed. Do not close, execute or reset
    // the command list.
    struct Upscaler
    {
        float (*RenderRatio)();
        bool (*Plan)(const UpscaleSizes&, std::uint64_t frame, UpscalePlan&);
        bool (*Record)(const UpscaleFrame&);

        float renderRatio() const
        {
            return RenderRatio();
        }

        bool plan(const UpscaleSizes& sizes, std::uint64_t frame, UpscalePlan& out) const
        {
            return Plan(sizes, frame, out);
        }

        bool record(const UpscaleFrame& frame) const
        {
            return Record(frame);
        }
    };

    inline constexpr char UpscalerService[] = "render.upscale.1";
}
